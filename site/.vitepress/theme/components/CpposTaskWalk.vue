<script setup lang="ts">
import { computed, ref, watch } from 'vue'
import { useLabText } from './useLabText'

const { t, en } = useLabText()
const props = defineProps<{ scene: 'yield' | 'wait' | 'timer' }>()
const step = ref(0)
const alternate = ref(false)
watch([() => props.scene, alternate], () => { step.value = 0 })

const stateNames = computed(() => en.value
  ? { ready: 'Ready to run', running: 'On the CPU', waiting: 'Waiting for a child', zombie: 'Awaiting reaping', free: 'Slot available' }
  : { ready: '就绪', running: '运行', waiting: '等待', zombie: '待回收', free: '空闲' })
type State = keyof typeof stateNames.value
type Event = [action: string, first: State, second: State, note: string, line?: string]
type Trace = { names: [string, string], events: Event[] }

// 只列本次观察的两个进程。每一步展示操作完成后的状态，不按真实时间比例绘制。
const cooperative = computed<Trace>(() => ({
  names: ['worker A', 'worker B'],
  events: [
    ['spawn × 2', 'ready', 'ready', t('内核用同一份程序创建两个进程，传进去的参数分别是 A 和 B。', 'The kernel starts two processes from the same program, passing A to one and B to the other.')],
    [t('运行 A', 'Run A'), 'running', 'ready', t('调度器选中了 A，下一回从 B 所在的位置开始找。', 'The scheduler picks A. Next time it will start looking at B’s slot.'), 'A: running'],
    [t('A 调用 Yield', 'A calls Yield'), 'ready', 'ready', t('A 把处理器让了出来，它的下次执行位置已经保存在上下文里。', 'A yields the CPU. Its context already holds the address where it will resume.')],
    [t('运行 B', 'Run B'), 'ready', 'running', t('B 也从自己的程序入口开始执行。', 'B also starts at its own program entry point.'), 'B: running'],
    [t('B 调用 Yield', 'B calls Yield'), 'ready', 'ready', t('两个进程都能运行，调度器继续往后查，绕回了 A。', 'Both processes are ready. The scheduler keeps looking and wraps around to A.')],
    [t('恢复 A', 'Resume A'), 'running', 'ready', t('A 从系统调用后面继续，核对进程号后打印下一行。', 'A resumes after the system call, checks its process ID, and prints the next line.'), 'A: resumed'],
    [t('A 退出', 'A exits'), 'free', 'ready', t('第七站还没有父进程等待退出码，A 的位置可以重新使用。', 'At Station 7 no parent waits for the exit code yet, so we can reuse A’s slot.')],
    [t('恢复 B', 'Resume B'), 'free', 'running', t('B 也从自己让出处理器的位置继续。', 'B also picks up where it yielded the CPU.'), 'B: resumed'],
    [t('B 退出', 'B exits'), 'free', 'free', t('进程表里找不到就绪的进程了。', 'There are no ready processes left in the process table.')],
  ],
}))
const waitFirst = computed<Trace>(() => ({
  names: ['parent', 'worker'],
  events: [
    ['Spawn', 'running', 'ready', t('父进程创建了 worker，手里拿到的是子进程编号。', 'The parent creates worker and gets the child’s process ID.')],
    ['Wait', 'waiting', 'ready', t('子进程还没结束。父进程记录要等的编号，暂时不参与轮转。', 'The child hasn’t exited. The parent records the ID to wait for and sits out the rotation for now.')],
    [t('运行 worker', 'Run worker'), 'waiting', 'running', t('worker 中间还会主动让出一次，只有它就绪，所以又轮到它。', 'worker yields once along the way. It’s the only ready process, so it gets another turn.')],
    [t('worker 退出', 'worker exits'), 'ready', 'free', t('内核把 37 写进父进程保存的 a0。父进程恢复就绪，还没开始执行。', 'The kernel writes 37 to the parent’s saved a0. The parent is ready again but hasn’t resumed yet.')],
    [t('恢复 parent', 'Resume parent'), 'running', 'free', t('Wait 返回 37。同一个编号再等一次，返回值为 -1。', 'Wait returns 37. Waiting for the same ID again returns -1.')],
  ],
}))
const exitFirst = computed<Trace>(() => ({
  names: ['parent', 'hello'],
  events: [
    ['Spawn', 'running', 'ready', t('父进程刚刚启动 hello，这次还不调用 Wait。', 'The parent has just started hello. This time it hasn’t called Wait yet.')],
    ['Yield', 'ready', 'ready', t('父进程主动让出处理器，它仍然是就绪的。', 'The parent voluntarily yields the CPU and stays ready.')],
    [t('运行 hello', 'Run hello'), 'ready', 'running', t('子进程向控制台写了一行字。', 'The child writes a line to the console.'), 'hello from user'],
    [t('hello 退出', 'hello exits'), 'ready', 'zombie', t('地址空间已经释放。父进程还没等它，进程表里要留下编号和退出码 0。', 'The address space is free. The parent hasn’t waited yet, so the process table keeps the ID and exit code 0.')],
    [t('恢复 parent', 'Resume parent'), 'running', 'zombie', t('父进程从 Yield 返回，接下来才会调用 Wait。', 'The parent returns from Yield. Only now will it call Wait.')],
    ['Wait', 'running', 'free', t('父进程直接拿到 0。子进程占用的位置可以复用，再等一次返回 -1。', 'The parent gets 0 immediately. We can reuse the child’s slot. Waiting again returns -1.')],
  ],
}))
function timer(preempt: boolean): Trace {
  const events: Event[] = [
    [t('运行 busy', 'Run busy'), 'running', 'ready', t('父进程已经在等 busy。这里只看它和 mark 这两个子进程。', 'The parent is already waiting for busy. We’re watching just its two children, busy and mark.'), 'busy: begin'],
  ]
  if (preempt) events.push(
    [t('时间片用完', 'Time slice expires'), 'ready', 'ready', t('内核保存 busy 的现场，把它改回就绪。循环还没算完。', 'The kernel saves the context of busy and makes it ready again. The loop hasn’t finished yet.')],
    [t('运行 mark', 'Run mark'), 'ready', 'running', t('这次轮到 mark 了。', 'This time it’s mark’s turn.'), 'mark: running'],
    [t('mark 退出', 'mark exits'), 'ready', 'zombie', t('父进程正在等另一个子进程，mark 的退出码要留下来。', 'The parent is waiting for a different child, so we need to keep the exit code of mark.')],
    [t('恢复 busy', 'Resume busy'), 'running', 'zombie', t('busy 继续做剩下的计算。这里省略重复的时间片。', 'busy resumes its calculation. We’ve skipped the repeated time slices here.')],
  )
  events.push([t('循环结束', 'Loop ends'), 'running', preempt ? 'zombie' : 'ready',
    preempt ? t('两次打印之间，mark 得到过处理器。', 'mark got the CPU between the two printouts.')
      : t('关掉抢占后，循环中没有 Yield，mark 还在等。', 'With preemption off and no Yield in the loop, mark is still waiting.'), 'busy: end'])
  if (!preempt) events.push([t('busy 退出后', 'After busy exits'), 'free', 'running', t('父进程收到 busy 的退出码，轮到 mark 运行。', 'The parent gets the exit code of busy, and mark gets its turn to run.'), 'mark: running'])
  return { names: ['busy', 'mark'], events }
}
const trace = computed(() => props.scene === 'yield' ? cooperative.value
  : props.scene === 'wait' ? (alternate.value ? exitFirst.value : waitFirst.value) : timer(!alternate.value))
const event = computed(() => trace.value.events[step.value])
const states = computed(() => [event.value[1], event.value[2]])
const output = computed(() => trace.value.events.slice(0, step.value + 1).flatMap(e => e[4] ? [e[4]] : []))
const title = computed(() => ({
  yield: t('谁从 Yield 返回？', 'Who returns from Yield?'),
  wait: t('父进程什么时候拿到退出码？', 'When does the parent get the exit code?'),
  timer: t('mark 什么时候能运行？', 'When does mark get to run?'),
}))
</script>

<template>
  <section class="task-walk" :aria-label="title[scene]">
    <header><strong>{{ title[scene] }}</strong><small>{{ t('单核调度示意', 'Single-core scheduling') }}</small></header>
    <label v-if="scene !== 'yield'">
      <input v-model="alternate" type="checkbox">
      {{ scene === 'wait' ? t('改看 hello 比 Wait 更早退出', 'Show hello exiting before Wait instead')
        : t('对照实验：不启用定时抢占', 'Control experiment: disable timer preemption') }}
    </label>
    <div role="status" aria-live="polite" aria-atomic="true">
      <div class="cards">
        <div v-for="(name, i) in trace.names" :key="name" class="task" :class="states[i]">
          <samp>{{ name }}</samp>
          <strong>{{ stateNames[states[i]] }}</strong>
          <small>{{ states[i] }}</small>
        </div>
      </div>
      <div class="marker"><b>{{ event[0] }}</b><small>{{ step + 1 }} / {{ trace.events.length }}</small></div>
      <div class="detail">{{ event[3] }}</div>
      <div v-if="scene !== 'wait'" class="output"><small>{{ t('串口片段', 'Serial output') }}</small><samp>{{ output.join('\n') || t('尚未输出', 'No output yet') }}</samp></div>
    </div>
    <footer>
      <button type="button" :disabled="!step" @click="step = 0">{{ t('重来', 'Reset') }}</button>
      <button type="button" :disabled="!step" @click="step--">{{ t('上一步', 'Previous') }}</button>
      <button type="button" :disabled="step + 1 === trace.events.length" @click="step++">{{ t('下一步', 'Next') }}</button>
    </footer>
  </section>
</template>

<style scoped>
.task-walk { margin: 1.5rem 0; padding: clamp(12px, 3vw, 20px); border: 1px solid var(--vp-c-divider); border-radius: 14px; font-size: 15px; line-height: 1.55; }
header, label, footer, .marker { display: flex; gap: 8px; align-items: center; flex-wrap: wrap; }
header, .marker { justify-content: space-between; }
.cards { display: grid; grid-template-columns: repeat(2, minmax(0, 1fr)); gap: 8px; margin: 12px 0; }
.task { display: grid; padding: 10px; background: var(--vp-c-bg-soft); border: 1px solid transparent; border-radius: 10px; overflow-wrap: anywhere; }
.task strong { font-size: 19px; }
.running { border-color: var(--vp-c-brand-1); background: var(--vp-c-brand-soft); }
.running strong { color: var(--vp-c-brand-1); }
.waiting strong, .zombie strong { color: var(--vp-c-warning-1); }
small { color: var(--vp-c-text-2); font-size: 13px; }
samp { font-family: var(--vp-font-family-mono); white-space: pre-wrap; }
.detail { margin: 6px 0; min-height: 3.2em; }
.output { display: grid; padding: 10px; border-radius: 8px; background: var(--vp-c-bg-soft); }
label { margin-top: 10px; cursor: pointer; }
input { width: 17px; height: 17px; accent-color: var(--vp-c-brand-1); }
footer { margin-top: 12px; justify-content: end; }
button { padding: 8px 12px; min-height: 40px; border-radius: 8px; font-weight: 600; background: var(--vp-c-default-soft); }
button:last-child { color: var(--vp-c-brand-1); background: var(--vp-c-brand-soft); }
button:first-child { margin-right: auto; }
button:disabled { opacity: .5; cursor: default; }
:is(button, input):focus-visible { outline: 2px solid var(--vp-c-brand-1); outline-offset: 2px; }
</style>
