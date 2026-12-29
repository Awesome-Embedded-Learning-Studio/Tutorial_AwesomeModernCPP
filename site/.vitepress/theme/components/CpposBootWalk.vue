<script setup lang="ts">
import { computed, ref, watch } from 'vue'
import { useLabText } from './useLabText'

const { t } = useLabText()
const props = defineProps<{ scene: 'stack' | 'bss' | 'console' }>()
const step = ref(0)
const hasWord = ref(true)
const skipStore = ref(false)
const capital = ref(false)
watch([() => props.scene, hasWord, skipStore, capital], () => { step.value = 0 })

// 每一帧显示指令执行之后的状态。地址取自各篇的小内核。
type Frame = { insn: string, note: string, cells: [string, string][] }

function stack(): Frame[] {
  const lines = [
    ['call KernelMain', t('刚进函数。返回地址在 ra 里。', 'We’ve just entered the function. The return address is in ra.')],
    ['addi sp, sp, -16', t('栈指针减了 16，函数有了自己的栈空间。', 'Subtracting 16 from the stack pointer gives the function its own stack space.')],
    ['li a0, 42', t('42 暂时还在寄存器里。', 'For now, 42 is still in a register.')],
    ['sw a0, 12(sp)', t('从 sp 往高地址数 12 字节，把 42 写进最后四个字节。', 'Count 12 bytes up from sp and store 42 in the last four bytes.')],
    ['lw zero, 12(sp)', t('读了 answer，读到的值没有保留下来。', 'We read answer but didn’t keep the value.')],
    ['addi sp, sp, 16', t('栈指针回到原位。释放栈空间不需要把内容逐字节抹掉。', 'The stack pointer is back where it started. Freeing stack space doesn’t require erasing every byte.')],
    ['ret', t('回到 ra 指向的 wfi，处理器接下来执行等待中断的指令。', 'We return to the wfi that ra points to. The processor will execute the wait-for-interrupt instruction next.')],
  ]
  return lines.map(([insn, note], i) => ({ insn, note, cells: [
    [t('sp · 栈指针', 'sp · Stack pointer'), i === 0 || i >= 5 ? '0x80410000' : '0x8040fff0'],
    [t('ra · 返回地址', 'ra · Return address'), '0x80200018'],
    ['a0', i < 2 ? t('尚未装入 42', '42 not loaded yet') : '42'],
    ['0x8040fffc', i === 0 || i >= 5 ? t('不在当前栈帧内', 'Outside this stack frame') : i < 3 ? t('尚未写入', 'Not written yet') : '42'],
  ] }))
}

function bss(): Frame[] {
  const end = hasWord.value ? 16 : 0
  const frames: Frame[] = []
  const addr = (offset: number) => `0x${(0x80400000 + offset).toString(16)}`
  let value = '0x1122334455667788'
  let pad = t('初始值为 0', 'Initially 0')
  const add = (offset: number, insn: string, note: string) => {
    frames.push({ insn, note, cells: [
      [t('t0 · 当前地址', 't0 · Current address'), addr(offset)], [t('t1 · 结束地址', 't1 · End address'), addr(end)],
      ['witness', hasWord.value ? value : t('没有变量', 'No variable')],
      [t('填充区', 'Padding'), hasWord.value ? pad : t('无需填充', 'No padding needed')],
      [t('栈的低地址端', 'Low end of the stack'), addr(end)], ['stack_top', addr(end + 0x10000)],
    ] })
  }
  add(0, 'la t1, bss_end', t('t0 已经指向 bss_begin。注意两端的地址。', 't0 already points to bss_begin. Compare the addresses at both ends.'))
  for (let n = 0; n < end; n += 8) {
    add(n, 'bgeu t0, t1, 2f', t('还没到结束地址，继续往下执行。', 'We haven’t reached the end address, so execution continues with the next instruction.'))
    if (!skipStore.value) {
      if (n === 0) value = '0x0000000000000000'
      else pad = t('写入了 0', 'Wrote 0')
    }
    add(n, skipStore.value ? 'nop' : 'sd zero, 0(t0)', skipStore.value
      ? t('用空操作代替写入，内存保持原样。', 'A no-op replaces the store, leaving memory unchanged.')
      : t(`往${n === 0 ? '变量' : '填充区'}写入 8 字节的零。`, `Write 8 zero bytes to the ${n === 0 ? 'variable' : 'padding'}.`))
    add(n + 8, 'addi t0, t0, 8', t('当前地址增加 8 个字节。', 'Advance the current address by 8 bytes.'))
    add(n + 8, 'j 1b', t('跳回循环开头，再比较两个地址。', 'Jump back to the start of the loop and compare the two addresses again.'))
  }
  add(end, 'bgeu t0, t1, 2f', t('两个地址相等，直接跳到 call KernelMain。没有往栈里写。', 'The addresses match, so we jump straight to call KernelMain. We haven’t written to the stack.'))
  return frames
}

function consoleCall(): Frame[] {
  const lines = [
    ['EnvironmentCall', t('普通函数的第四个参数在 a3 里。', 'An ordinary function gets its fourth argument in a3.')],
    ['mv a7, a3', t('固件要从 a7 取服务编号。', 'The firmware expects the service number in a7.')],
    ['li a6, 0', t('把 a6 清零。传统的字符输出服务会忽略它。', 'Clear a6 to zero. The legacy character output service ignores it.')],
    ...(capital.value ? [['set $a0 = 0x43', t('调试器改了 a0，内存里的字符串没变。', 'The debugger changed a0. The string in memory is unchanged.')]] : []),
    ['ecall', t('固件收到了一个字符。这里只演示串口输出的第一个字节。', 'The firmware received one character. We’re showing just the first byte of serial output.')],
  ]
  return lines.map(([insn, note], i) => ({ insn, note, cells: [
    [t('a0 · 调用前的字符', 'a0 · Character before the call'), capital.value && i >= 3 ? '0x43 · C' : '0x63 · c'],
    [t('a3 · 第四个参数', 'a3 · Fourth argument'), '1'], [t('a7 · 服务编号', 'a7 · Service number'), i ? '1' : t('尚未复制', 'Not copied yet')],
    [t('串口', 'Serial port'), insn === 'ecall' ? (capital.value ? 'C' : 'c') : t('尚未输出', 'No output yet')],
  ] }))
}

const titles = computed(() => ({
  stack: t('局部变量放在哪儿？', 'Where does the local variable go?'),
  bss: t('清零循环会写到哪里？', 'Where does the zeroing loop write?'),
  console: t('第一个字符怎么送出去？', 'How do we send the first character?'),
}))
const frames = computed(() => ({ stack, bss, console: consoleCall })[props.scene]())
const frame = computed(() => frames.value[step.value])
</script>

<template>
  <section class="walk" :aria-label="titles[scene]">
    <header><strong>{{ titles[scene] }}</strong><span>{{ t('单步演示', 'Step-by-step demo') }}</span></header>
    <div v-if="scene === 'bss'" class="options">
      <label><input type="checkbox" v-model="hasWord">{{ t('加入 witness', 'Include witness') }}</label>
      <label><input type="checkbox" v-model="skipStore" :disabled="!hasWord">{{ t('跳过写入', 'Skip the store') }}</label>
    </div>
    <label v-if="scene === 'console'"><input type="checkbox" v-model="capital">{{ t('在 ecall 前把 c 改成 C', 'Change c to C before ecall') }}</label>
    <div role="status" aria-live="polite" aria-atomic="true">
      <div class="insn"><samp>{{ frame.insn }}</samp><span>{{ step + 1 }} / {{ frames.length }}</span></div>
      <dl>
        <div v-for="([name, value], i) in frame.cells" :key="name"
          :class="{ changed: step > 0 && frames[step - 1].cells[i][1] !== value }">
          <dt>{{ name }}</dt><dd>{{ value }}</dd>
        </div>
      </dl>
      <div class="note">{{ frame.note }}</div>
    </div>
    <footer>
      <button type="button" @click="step = 0" :disabled="!step">{{ t('重来', 'Reset') }}</button>
      <button type="button" @click="step--" :disabled="!step">{{ t('上一步', 'Previous') }}</button>
      <button type="button" @click="step++" :disabled="step + 1 === frames.length">{{ t('下一步', 'Next') }}</button>
    </footer>
  </section>
</template>

<style scoped>
.walk { margin: 1.5rem 0; padding: clamp(12px, 3vw, 20px); border: 1px solid var(--vp-c-divider); border-radius: 14px; font-size: 15px; line-height: 1.6; }
header, .insn, footer, .options, label { display: flex; align-items: center; flex-wrap: wrap; gap: 8px; }
header, .insn { justify-content: space-between; margin-bottom: 12px; }
header span, .insn span, dt { color: var(--vp-c-text-2); font-size: 14px; }
.options { gap: 0 20px; }
label { cursor: pointer; min-height: 40px; }
input { width: 17px; height: 17px; accent-color: var(--vp-c-brand-1); }
.insn { background: var(--vp-c-bg-soft); border-radius: 8px; padding: 12px; margin-top: 10px; }
samp, dd { font-family: var(--vp-font-family-mono); }
dl { display: grid; grid-template-columns: repeat(auto-fit, minmax(min(100%, 184px), 1fr)); gap: 6px; margin: 0; }
dl div { padding: 6px 10px; border-left: 3px solid var(--vp-c-divider); }
.changed { background: var(--vp-c-brand-soft); border-color: var(--vp-c-brand-1); }
dd { margin: 0; overflow-wrap: anywhere; }
.note { margin: 14px 0; min-height: 3.2em; }
footer { justify-content: flex-end; }
button { padding: 8px 12px; min-height: 40px; border-radius: 8px; font-weight: 600; background: var(--vp-c-default-soft); }
button:last-child { background: var(--vp-c-brand-soft); color: var(--vp-c-text-1); box-shadow: inset 0 0 0 1px var(--vp-c-brand-1); }
button:first-child { margin-right: auto; }
button:disabled { opacity: .5; cursor: default; }
button:focus-visible, input:focus-visible { outline: 2px solid var(--vp-c-brand-1); outline-offset: 2px; }
</style>
