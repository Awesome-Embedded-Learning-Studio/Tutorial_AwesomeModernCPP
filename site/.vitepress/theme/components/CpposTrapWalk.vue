<script setup lang="ts">
import { computed, ref } from 'vue'
import { useLabText } from './useLabText'

const { t, en } = useLabText()
const modeNames = computed(() => en.value
  ? { U: 'User mode (U)', S: 'Supervisor mode (S)' }
  : { U: '用户态 U', S: '主管态 S' })

// 取自第四站的两次 GDB 会话。每个画面只列出当时检查的寄存器。
type Stop = {
  at: string
  mode: 'S' | 'U'
  sp: string
  a0: string
  detail: [string, string][]
  why: string
}
const kernelSp = '0x80510ee0'
const userSp = '0x800000'
const start = computed<Stop>(() => ({
  at: t('进入 RunUser', 'Entering RunUser'), mode: 'S', sp: kernelSp, a0: '0x80510ef0',
  detail: [['satp', '0'], ['ra', '0x8020059c']],
  why: t('调用者把 Context 的地址放在 a0 里。把现在的栈指针记下来，返回前还会用到它。',
    'The caller puts the address of Context in a0. Note the current stack pointer. We’ll need it again before we return.'),
}))
const before = computed<Stop>(() => ({
  at: t('停在 sret 上', 'Stopped at sret'), mode: 'S', sp: userSp, a0: '0',
  detail: [['sepc', '0x10000'], ['sscratch', '0x80510ef0']],
  why: t('处理器还在主管态。汇编已经装好了用户的寄存器，连 sp 都换了。',
    'The CPU is still in Supervisor mode. The assembly code has already loaded the user registers, even sp.'),
}))
const normal = computed<Stop[]>(() => [start.value, before.value, {
  at: t('停在 li a0, 42 上', 'Stopped at li a0, 42'), mode: 'U', sp: userSp, a0: '0',
  detail: [['pc', '0x10000']],
  why: t('sret 让处理器从用户入口取指令。和上一个断点相比，权限变了，栈指针没变。',
    'sret makes the CPU fetch instructions at the user entry point. The privilege level has changed since the last breakpoint, but the stack pointer hasn’t.'),
}, {
  at: t('停在 ecall 上', 'Stopped at ecall'), mode: 'U', sp: userSp, a0: '42',
  detail: [['pc', '0x10004']],
  why: t('用户程序已经把 42 放进了 a0。下一条要执行的指令正是 ecall。',
    'The user program has put 42 in a0. The very next instruction to execute is ecall.'),
}, {
  at: t('刚到 from_user', 'Entering from_user'), mode: 'S', sp: userSp, a0: '42',
  detail: [['scause', '8'], ['sepc', '0x10004'], ['stval', '0']],
  why: t('处理器回到主管态，sp 仍指向用户栈。sepc 记录了 ecall 自己的地址。',
    'The CPU is back in Supervisor mode, but sp still points to the user stack. sepc holds the address of ecall itself.'),
}, {
  at: t('停在 ret 上', 'Stopped at ret'), mode: 'S', sp: kernelSp, a0: '8',
  detail: [['satp', '0'], ['Context + 80', '42'], ['Context + 256', '0x10004']],
  why: t('汇编恢复了内核栈。a0 现在带回陷入原因 8，用户写的 42 已经存进 Context。',
    'The assembly code has restored the kernel stack. a0 now returns trap cause 8. The 42 the user program wrote is safe in Context.'),
}])
const fault = computed<Stop[]>(() => [start.value, {
  ...before.value, detail: [['sepc', '0x11000'], ['sscratch', '0x80510ef0']],
  why: t('在调试器里把 sepc 改到下一页。这个地址没有映射，其他准备工作都照旧。',
    'We changed sepc in the debugger to point to the next page. That address is unmapped. Everything else is set up as before.'),
}, {
  at: t('刚到 from_user', 'Entering from_user'), mode: 'S', sp: userSp, a0: '0',
  detail: [['scause', '12'], ['sepc', '0x11000'], ['stval', '0x11000']],
  why: t('用户入口处取指缺页，连给 a0 写入 42 的指令也没执行。这里的 12 和正常请求的 8 不同。',
    'An instruction page fault at the user entry point stopped even the instruction that puts 42 in a0 from running. The cause is 12 here, not 8 as in the normal request.'),
}])
const missing = ref(false)
const index = ref(0)
const stops = computed(() => missing.value ? fault.value : normal.value)
const current = computed(() => stops.value[index.value])
const cells = computed(() => [
  ['sp', current.value.sp], ['a0', current.value.a0], ...current.value.detail,
])
function select(bad: boolean) {
  index.value = 0
  missing.value = bad
}
</script>

<template>
  <section class="trap-walk" :aria-label="t('用户态往返的寄存器记录', 'Register trace into user mode and back')">
    <strong>{{ t('从用户程序回到内核，42 去哪儿了？', 'Back in the kernel, where did the user program’s 42 go?') }}</strong>
    <div class="options" role="group" :aria-label="t('选择用户入口地址', 'Choose the user entry address')">
      <button type="button" :aria-pressed="!missing" @click="select(false)">{{ t('正常入口 0x10000', 'Normal entry 0x10000') }}</button>
      <button type="button" :aria-pressed="missing" @click="select(true)">{{ t('未映射 0x11000', 'Unmapped 0x11000') }}</button>
    </div>
    <div role="status" aria-live="polite" aria-atomic="true">
      <div class="checkpoint"><b>{{ current.at }}</b><span :class="{ user: current.mode === 'U' }">{{ modeNames[current.mode] }}</span></div>
      <dl>
        <div v-for="[label, value] in cells" :key="label">
          <dt>{{ label }}</dt><dd>{{ value }}</dd>
        </div>
      </dl>
      <div>{{ current.why }}</div>
    </div>
    <footer>
      <span>{{ t('断点', 'Breakpoint') }} {{ index + 1 }} / {{ stops.length }}</span>
      <button type="button" :disabled="!index" @click="index--">{{ t('上一个', 'Previous') }}</button>
      <button type="button" :disabled="index + 1 === stops.length" @click="index++">{{ t('下一个', 'Next') }}</button>
    </footer>
    <small>{{ t('按本次 GDB 实验的停靠位置回放，两个断点之间可能执行多条指令。内核地址会随构建变化。',
      'This replay follows the stops in our GDB experiment. Several instructions may run between breakpoints. Kernel addresses vary from build to build.') }}</small>
  </section>
</template>

<style scoped>
.trap-walk { margin: 1.5rem 0; padding: clamp(12px, 3vw, 20px); border: 1px solid var(--vp-c-divider); border-radius: 14px; font-size: 15px; line-height: 1.6; }
.options, .checkpoint, footer { display: flex; flex-wrap: wrap; gap: 8px; align-items: center; margin: 12px 0; }
.checkpoint { justify-content: space-between; }
.checkpoint span { padding: 2px 8px; background: var(--vp-c-brand-soft); color: var(--vp-c-brand-1); border-radius: 6px; }
.checkpoint span.user { color: var(--vp-c-warning-1); background: var(--vp-c-warning-soft); }
dl { display: grid; grid-template-columns: repeat(auto-fit, minmax(min(100%, 142px), 1fr)); gap: 6px; margin: 12px 0; }
dl div { padding: 8px 10px; background: var(--vp-c-bg-soft); border-radius: 8px; font-family: var(--vp-font-family-mono); }
dt, footer span, small { font-size: 13px; color: var(--vp-c-text-2); }
dd { margin: 0; overflow-wrap: anywhere; }
footer span { margin-right: auto; }
button { border-radius: 8px; padding: 8px 12px; min-height: 40px; font: inherit; background: var(--vp-c-default-soft); }
button[aria-pressed=true], footer button:last-child { background: var(--vp-c-brand-soft); color: var(--vp-c-brand-1); }
button[aria-pressed=true] { box-shadow: inset 0 0 0 1px var(--vp-c-brand-1); }
button:disabled { opacity: .5; cursor: default; }
button:focus-visible { outline: 2px solid var(--vp-c-brand-1); outline-offset: 2px; }
</style>
