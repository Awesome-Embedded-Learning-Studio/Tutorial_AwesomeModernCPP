<script setup lang="ts">
import { computed, ref } from 'vue'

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
const start: Stop = {
  at: '进入 RunUser', mode: 'S', sp: kernelSp, a0: '0x80510ef0',
  detail: [['satp', '0'], ['ra', '0x8020059c']],
  why: '调用者把 Context 的地址放在 a0 里。把现在的栈指针记下来，返回前还会用到它。',
}
const before: Stop = {
  at: '停在 sret 上', mode: 'S', sp: userSp, a0: '0',
  detail: [['sepc', '0x10000'], ['sscratch', '0x80510ef0']],
  why: '处理器还在主管态。汇编已经装好了用户的寄存器，连 sp 都换了。',
}
const normal: Stop[] = [start, before, {
  at: '停在 li a0, 42 上', mode: 'U', sp: userSp, a0: '0',
  detail: [['pc', '0x10000']],
  why: 'sret 让处理器从用户入口取指令。和上一个断点相比，权限变了，栈指针没变。',
}, {
  at: '停在 ecall 上', mode: 'U', sp: userSp, a0: '42',
  detail: [['pc', '0x10004']],
  why: '用户程序已经把 42 放进了 a0。下一条要执行的指令正是 ecall。',
}, {
  at: '刚到 from_user', mode: 'S', sp: userSp, a0: '42',
  detail: [['scause', '8'], ['sepc', '0x10004'], ['stval', '0']],
  why: '处理器回到主管态，sp 仍指向用户栈。sepc 记录了 ecall 自己的地址。',
}, {
  at: '停在 ret 上', mode: 'S', sp: kernelSp, a0: '8',
  detail: [['satp', '0'], ['Context + 80', '42'], ['Context + 256', '0x10004']],
  why: '汇编恢复了内核栈。a0 现在带回陷入原因 8，用户写的 42 已经存进 Context。',
}]
const fault: Stop[] = [start, {
  ...before, detail: [['sepc', '0x11000'], ['sscratch', '0x80510ef0']],
  why: '在调试器里把 sepc 改到下一页。这个地址没有映射，其他准备工作都照旧。',
}, {
  at: '刚到 from_user', mode: 'S', sp: userSp, a0: '0',
  detail: [['scause', '12'], ['sepc', '0x11000'], ['stval', '0x11000']],
  why: '用户入口处取指缺页，连给 a0 写入 42 的指令也没执行。这里的 12 和正常请求的 8 不同。',
}]
const missing = ref(false)
const index = ref(0)
const stops = computed(() => missing.value ? fault : normal)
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
  <section class="trap-walk" aria-label="用户态往返的寄存器记录">
    <strong>从用户程序回到内核，42 去哪儿了？</strong>
    <div class="options" role="group" aria-label="选择用户入口地址">
      <button type="button" :aria-pressed="!missing" @click="select(false)">正常入口 0x10000</button>
      <button type="button" :aria-pressed="missing" @click="select(true)">未映射 0x11000</button>
    </div>
    <div role="status" aria-live="polite" aria-atomic="true">
      <div class="checkpoint"><b>{{ current.at }}</b><span :class="{ user: current.mode === 'U' }">{{ current.mode === 'U' ? '用户态 U' : '主管态 S' }}</span></div>
      <dl>
        <div v-for="[label, value] in cells" :key="label">
          <dt>{{ label }}</dt><dd>{{ value }}</dd>
        </div>
      </dl>
      <div>{{ current.why }}</div>
    </div>
    <footer>
      <span>断点 {{ index + 1 }} / {{ stops.length }}</span>
      <button type="button" :disabled="!index" @click="index--">上一个</button>
      <button type="button" :disabled="index + 1 === stops.length" @click="index++">下一个</button>
    </footer>
    <small>按本次 GDB 实验的停靠位置回放，两个断点之间可能执行多条指令。内核地址会随构建变化。</small>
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
