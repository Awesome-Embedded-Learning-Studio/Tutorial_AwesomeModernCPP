<script setup lang="ts">
import { computed, nextTick, onBeforeUnmount, onMounted, ref } from 'vue'

/**
 * 终端回放卡片。脚本约定(与 terminal-plugin.ts 一致):
 *   以 `$ ` 开头的行是命令,其后到下一条命令之前的非空行都是这条命令的输出。
 * 空行只是分隔,不进脚本。
 */
type Step = { cmd: string; out: string[] }

// 注意:本组件由 terminal-client.ts 用独立的 createApp 挂载,不在 VitePress 的应用树里,
// 不能用 useData()(会抛 "vitepress data not properly injected"),语言由挂载方传进来。
const props = withDefaults(defineProps<{
  script: string
  title?: string
  en?: boolean
}>(), { title: '', en: false })

const isEn = computed(() => props.en)

const TYPE_MS = 38
const OUT_LINE_MS = 70
const STEP_GAP_MS = 450
const LONG_SCRIPT_LINES = 60

const steps = computed<Step[]>(() => {
  const list: Step[] = []
  let cur: Step | null = null
  let continuing = false // 上一行命令以反斜杠结尾,当前行是它的续行
  for (const raw of props.script.split('\n')) {
    const line = raw.replace(/\s+$/, '')
    if (!line.trim()) continue
    if (/^\$\s?/.test(line)) {
      const cmd = line.replace(/^\$\s?/, '')
      continuing = /\\$/.test(cmd)
      cur = { cmd, out: [] }
      list.push(cur)
    } else if (continuing && cur) {
      cur.cmd += ` \n  ${line.trim()}`
      continuing = /\\$/.test(line)
    } else {
      if (!cur) {
        cur = { cmd: '', out: [] }
        list.push(cur)
      }
      cur.out.push(line)
    }
  }
  return list
})

// 真实物理行数(反斜杠续行按换行符折算;原实现误用了 st.cmd.length 字符数,
// 导致任意一条超过 60 字符的命令都会被误判为超长脚本而跳过动画/重播失效)
const totalLineCount = computed(() =>
  steps.value.reduce((n, st) => n + (st.cmd ? st.cmd.split('\n').length : 0) + st.out.length, 0),
)

const commandsOnly = computed(() => steps.value.map((s) => s.cmd).filter(Boolean).join('\n'))

// 当前已经显示到第几步、这一步的命令敲了几个字、输出显示了几行
const shown = ref<Step[]>([])
const typingCmd = ref('')
const typingOut = ref<string[]>([])

const playing = ref(false)
const done = ref(false)
const copied = ref(false)
const bodyRef = ref<HTMLElement | null>(null)
const liveRef = ref<HTMLElement | null>(null)

let runId = 0
let timers: number[] = []

function clearTimers() {
  timers.forEach((id) => window.clearTimeout(id))
  timers = []
}

function disconnectObserver() {
  if (io) {
    io.disconnect()
    io = null
  }
}

const sleep = (ms: number) => new Promise<void>((resolve) => {
  const id = window.setTimeout(() => {
    timers = timers.filter((t) => t !== id)
    resolve()
  }, ms)
  timers.push(id)
})

const prefersReducedMotion = () =>
  typeof window !== 'undefined' && window.matchMedia('(prefers-reduced-motion: reduce)').matches

function scrollToLiveEnd() {
  nextTick(() => {
    const body = bodyRef.value
    const live = liveRef.value
    if (!body || !live) return
    // 卡片本体已通过隐藏占位层固定到最终高度,滚动跟随应以当前可见输出底边为准,
    // 避免长脚本刚播第一行就直接滚到最底部空白区。
    const contentBottom = live.offsetTop + live.offsetHeight + 12
    const targetTop = Math.max(0, contentBottom - body.clientHeight)
    body.scrollTop = targetTop
  })
}

async function play(manual = false) {
  disconnectObserver()
  clearTimers()
  const myRun = ++runId

  playing.value = true
  done.value = false
  shown.value = []
  typingCmd.value = ''
  typingOut.value = []
  if (bodyRef.value) bodyRef.value.scrollTop = 0

  // 自动播放时尊重减弱动效并对超过 60 行的长会话(如整段构建日志)直接整段显示;
  // 读者主动点击「重播」按钮时始终执行回放(长会话自动加速),确保按钮一定有响应。
  const isLong = totalLineCount.value > LONG_SCRIPT_LINES
  if (!manual && (prefersReducedMotion() || isLong)) {
    shown.value = steps.value.slice()
    playing.value = false
    done.value = true
    return
  }

  const charMs = isLong ? Math.min(12, TYPE_MS) : TYPE_MS
  const outLineMs = isLong ? Math.min(20, OUT_LINE_MS) : OUT_LINE_MS
  const stepGapMs = isLong ? Math.min(160, STEP_GAP_MS) : STEP_GAP_MS

  for (let i = 0; i < steps.value.length; i++) {
    if (runId !== myRun) return
    const step = steps.value[i]
    for (let c = 1; c <= step.cmd.length; c++) {
      if (runId !== myRun) return
      typingCmd.value = step.cmd.slice(0, c)
      scrollToLiveEnd()
      await sleep(charMs)
    }
    if (runId !== myRun) return
    if (step.cmd) await sleep(isLong ? 50 : 120)
    for (let l = 1; l <= step.out.length; l++) {
      if (runId !== myRun) return
      typingOut.value = step.out.slice(0, l)
      scrollToLiveEnd()
      await sleep(outLineMs)
    }
    if (runId !== myRun) return
    shown.value = [...shown.value, { cmd: step.cmd, out: step.out.slice() }]
    typingCmd.value = ''
    typingOut.value = []
    scrollToLiveEnd()
    if (i < steps.value.length - 1) await sleep(stepGapMs)
  }
  if (runId !== myRun) return
  playing.value = false
  done.value = true
  scrollToLiveEnd()
}

function skip() {
  disconnectObserver()
  clearTimers()
  runId++
  shown.value = steps.value.slice()
  typingCmd.value = ''
  typingOut.value = []
  playing.value = false
  done.value = true
  scrollToLiveEnd()
}

async function copyCommands() {
  try {
    await navigator.clipboard.writeText(commandsOnly.value)
    copied.value = true
    window.setTimeout(() => { copied.value = false }, 1500)
  } catch { /* 剪贴板不可用时静默 */ }
}

let io: IntersectionObserver | null = null
onMounted(() => {
  // 卡片未进入视口前仍保持占位高度;进入视口时自动播放一次。
  io = new IntersectionObserver((entries) => {
    if (entries.some((e) => e.isIntersecting)) {
      disconnectObserver()
      void play(false)
    }
  }, { threshold: 0.35 })
  if (bodyRef.value?.parentElement) io.observe(bodyRef.value.parentElement)
})
onBeforeUnmount(() => {
  runId++
  disconnectObserver()
  clearTimers()
})
</script>

<template>
  <div class="term" :class="{ 'term--playing': playing }">
    <div class="term-bar">
      <span class="term-dots" aria-hidden="true"><i /><i /><i /></span>
      <span class="term-title">{{ title || (isEn ? 'bash' : '终端') }}</span>
      <span class="term-actions">
        <button
          v-if="playing"
          type="button"
          class="term-btn"
          :title="isEn ? 'Skip animation' : '跳过动画'"
          @click="skip"
        >
          {{ isEn ? 'Skip' : '跳过' }}
        </button>
        <button
          v-else
          type="button"
          class="term-btn"
          :title="isEn ? 'Replay' : '重播'"
          @click="play(true)"
        >
          ↻ {{ isEn ? 'Replay' : '重播' }}
        </button>
        <button
          type="button"
          class="term-btn"
          :title="isEn ? 'Copy commands' : '复制命令'"
          @click="copyCommands"
        >
          {{ copied ? (isEn ? 'Copied' : '已复制') : (isEn ? 'Copy' : '复制命令') }}
        </button>
      </span>
    </div>
    <div ref="bodyRef" class="term-body" :aria-busy="playing">
      <div class="term-stage">
        <!-- 隐形最终态占位层:挂载首帧即锁定卡片最终高度(封顶 max-height: 420px),
             避免动画逐行追加时不断向下撑高并推挤下方正文。 -->
        <div class="term-sizer" aria-hidden="true">
          <template v-for="(step, i) in steps" :key="`s-${i}`">
            <div v-if="step.cmd" class="term-line">
              <span class="term-prompt">$</span><span class="term-cmd">{{ step.cmd }}</span>
            </div>
            <div v-for="(line, j) in step.out" :key="`s-${i}-${j}`" class="term-line term-out">{{ line }}</div>
          </template>
          <div class="term-line"><span class="term-prompt">$</span></div>
        </div>

        <div ref="liveRef" class="term-live">
          <template v-for="(step, i) in shown" :key="i">
            <div v-if="step.cmd" class="term-line">
              <span class="term-prompt">$</span><span class="term-cmd">{{ step.cmd }}</span>
            </div>
            <div v-for="(line, j) in step.out" :key="`${i}-${j}`" class="term-line term-out">{{ line }}</div>
          </template>
          <div v-if="typingCmd" class="term-line">
            <span class="term-prompt">$</span><span class="term-cmd">{{ typingCmd }}</span><span class="term-caret" />
          </div>
          <div v-for="(line, j) in typingOut" :key="`t-${j}`" class="term-line term-out">{{ line }}</div>
          <div v-if="!playing" class="term-line">
            <span class="term-prompt">$</span><span class="term-caret" />
          </div>
        </div>
      </div>
    </div>
  </div>
</template>

<style scoped>
.term {
  margin: 16px 0;
  border: 1px solid var(--vp-c-divider);
  border-radius: 10px;
  background: var(--term-demo-bg, #1b1f27);
  color: var(--term-demo-text, #e6e6e6);
  overflow: hidden;
  font-family: var(--vp-font-family-mono);
  font-size: 0.875rem;
  line-height: 1.6;
}
.term-bar {
  display: flex;
  align-items: center;
  gap: 10px;
  padding: 6px 10px 6px 12px;
  background: var(--term-demo-bar-bg, #262b35);
  border-bottom: 1px solid var(--term-demo-bar-border, rgba(255, 255, 255, 0.06));
  user-select: none;
}
.term-dots { display: inline-flex; gap: 6px; }
.term-dots i {
  width: 11px; height: 11px; border-radius: 50%;
  background: var(--term-demo-dot-red, #ff5f57);
}
.term-dots i:nth-child(2) { background: var(--term-demo-dot-yellow, #febc2e); }
.term-dots i:nth-child(3) { background: var(--term-demo-dot-green, #28c840); }
.term-title {
  flex: 1;
  font-size: 0.75rem;
  color: var(--term-demo-title, #aab2c0);
  white-space: nowrap;
  overflow: hidden;
  text-overflow: ellipsis;
}
.term-actions { display: inline-flex; gap: 6px; }
.term-btn {
  font: inherit;
  font-size: 0.72rem;
  line-height: 1;
  padding: 5px 8px;
  border-radius: 6px;
  border: 1px solid var(--term-demo-btn-border, rgba(255, 255, 255, 0.12));
  background: var(--term-demo-btn-bg, rgba(255, 255, 255, 0.04));
  color: var(--term-demo-btn-text, #cdd3de);
  cursor: pointer;
}
.term-btn:hover { background: var(--term-demo-btn-hover-bg, rgba(255, 255, 255, 0.1)); color: #fff; }
.term-body {
  position: relative;
  padding: 12px 14px;
  max-height: 420px;
  overflow: auto;
  white-space: pre;
  tab-size: 4;
}
.term-stage {
  display: grid;
}
.term-sizer,
.term-live {
  grid-area: 1 / 1;
  min-width: 0;
}
.term-sizer {
  visibility: hidden;
  pointer-events: none;
  user-select: none;
}
.term-live {
  align-self: start;
}
.term-line { min-height: 1.6em; }
.term-prompt { color: var(--term-demo-prompt, #7ee787); margin-right: 0.5em; user-select: none; }
.term-cmd { color: var(--term-demo-text, #e6e6e6); }
.term-out { color: var(--term-demo-out, #c9d1d9); }
.term-caret {
  display: inline-block;
  width: 0.55em;
  height: 1.1em;
  margin-left: 1px;
  vertical-align: text-bottom;
  background: var(--term-demo-text, #e6e6e6);
  animation: term-blink 1s steps(1) infinite;
}
.term--playing .term-caret { animation: none; }
@keyframes term-blink { 50% { opacity: 0; } }
@media (prefers-reduced-motion: reduce) {
  .term-caret { animation: none; }
}
</style>
