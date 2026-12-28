<script setup lang="ts">
import { computed, ref, watch } from 'vue'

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
    ['call KernelMain', '刚进函数。返回地址在 ra 里。'],
    ['addi sp, sp, -16', '栈指针减了 16，函数有了自己的栈空间。'],
    ['li a0, 42', '42 暂时还在寄存器里。'],
    ['sw a0, 12(sp)', '从 sp 往高地址数 12 字节，把 42 写进最后四个字节。'],
    ['lw zero, 12(sp)', '读了 answer，读到的值没有保留下来。'],
    ['addi sp, sp, 16', '栈指针回到原位。释放栈空间不需要把内容逐字节抹掉。'],
    ['ret', '回到 ra 指向的 wfi，处理器接下来执行等待中断的指令。'],
  ]
  return lines.map(([insn, note], i) => ({ insn, note, cells: [
    ['sp · 栈指针', i === 0 || i >= 5 ? '0x80410000' : '0x8040fff0'],
    ['ra · 返回地址', '0x80200018'],
    ['a0', i < 2 ? '尚未装入 42' : '42'],
    ['0x8040fffc', i === 0 || i >= 5 ? '不在当前栈帧内' : i < 3 ? '尚未写入' : '42'],
  ] }))
}

function bss(): Frame[] {
  const end = hasWord.value ? 16 : 0
  const frames: Frame[] = []
  const addr = (offset: number) => `0x${(0x80400000 + offset).toString(16)}`
  let value = '0x1122334455667788'
  let pad = '初始值为 0'
  const add = (offset: number, insn: string, note: string) => {
    frames.push({ insn, note, cells: [
      ['t0 · 当前地址', addr(offset)], ['t1 · 结束地址', addr(end)],
      ['witness', hasWord.value ? value : '没有变量'],
      ['填充区', hasWord.value ? pad : '无需填充'],
      ['栈的低地址端', addr(end)], ['stack_top', addr(end + 0x10000)],
    ] })
  }
  add(0, 'la t1, bss_end', 't0 已经指向 bss_begin。注意两端的地址。')
  for (let n = 0; n < end; n += 8) {
    add(n, 'bgeu t0, t1, 2f', '还没到结束地址，继续往下执行。')
    if (!skipStore.value) {
      if (n === 0) value = '0x0000000000000000'
      else pad = '写入了 0'
    }
    add(n, skipStore.value ? 'nop' : 'sd zero, 0(t0)', skipStore.value
      ? '用空操作代替写入，内存保持原样。' : `往${n === 0 ? '变量' : '填充区'}写入 8 字节的零。`)
    add(n + 8, 'addi t0, t0, 8', '当前地址增加 8 个字节。')
    add(n + 8, 'j 1b', '跳回循环开头，再比较两个地址。')
  }
  add(end, 'bgeu t0, t1, 2f', '两个地址相等，直接跳到 call KernelMain。没有往栈里写。')
  return frames
}

function consoleCall(): Frame[] {
  const lines = [
    ['EnvironmentCall', '普通函数的第四个参数在 a3 里。'],
    ['mv a7, a3', '固件要从 a7 取服务编号。'],
    ['li a6, 0', '把 a6 清零。传统的字符输出服务会忽略它。'],
    ...(capital.value ? [['set $a0 = 0x43', '调试器改了 a0，内存里的字符串没变。']] : []),
    ['ecall', '固件收到了一个字符。这里只演示串口输出的第一个字节。'],
  ]
  return lines.map(([insn, note], i) => ({ insn, note, cells: [
    ['a0 · 调用前的字符', capital.value && i >= 3 ? '0x43 · C' : '0x63 · c'],
    ['a3 · 第四个参数', '1'], ['a7 · 服务编号', i ? '1' : '尚未复制'],
    ['串口', insn === 'ecall' ? (capital.value ? 'C' : 'c') : '尚未输出'],
  ] }))
}

const titles = { stack: '局部变量放在哪儿？', bss: '清零循环会写到哪里？', console: '第一个字符怎么送出去？' }
const frames = computed(() => ({ stack, bss, console: consoleCall })[props.scene]())
const frame = computed(() => frames.value[step.value])
</script>

<template>
  <section class="walk" :aria-label="titles[scene]">
    <header><strong>{{ titles[scene] }}</strong><span>单步演示</span></header>
    <div v-if="scene === 'bss'" class="options">
      <label><input type="checkbox" v-model="hasWord">加入 witness</label>
      <label><input type="checkbox" v-model="skipStore" :disabled="!hasWord">跳过写入</label>
    </div>
    <label v-if="scene === 'console'"><input type="checkbox" v-model="capital">在 ecall 前把 c 改成 C</label>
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
      <button type="button" @click="step = 0" :disabled="!step">重来</button>
      <button type="button" @click="step--" :disabled="!step">上一步</button>
      <button type="button" @click="step++" :disabled="step + 1 === frames.length">下一步</button>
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
