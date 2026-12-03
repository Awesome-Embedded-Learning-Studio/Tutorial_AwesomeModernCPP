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

const commandsOnly = computed(() => steps.value.map((s) => s.cmd).filter(Boolean).join('\n'))

// 当前已经显示到第几步、这一步的命令敲了几个字、输出显示了几行
const shown = ref<Step[]>([])
const typingCmd = ref('')
const typingOut = ref<string[]>([])

const playing = ref(false)
const done = ref(false)
const copied = ref(false)
const bodyRef = ref<HTMLElement | null>(null)

let cancelled = false
let timers: number[] = []
const sleep = (ms: number) => new Promise<void>((resolve) => {
  const id = window.setTimeout(resolve, ms)
  timers.push(id)
})
const prefersReducedMotion = () =>
  typeof window !== 'undefined' && window.matchMedia('(prefers-reduced-motion: reduce)').matches

function scrollToEnd() {
  nextTick(() => {
    const el = bodyRef.value
    if (el) el.scrollTop = el.scrollHeight
  })
}

async function play() {
  cancelled = false
  playing.value = true
  done.value = false
  shown.value = []
  typingCmd.value = ''
  typingOut.value = []
  // 输出很长的会话(编译器警告、测试报告)逐行放要十几秒,直接整段显示。
  const totalLines = steps.value.reduce((n, st) => n + st.cmd.length + st.out.length, 0)
  if (prefersReducedMotion() || totalLines > LONG_SCRIPT_LINES) {
    shown.value = steps.value.slice()
    playing.value = false
    done.value = true
    return
  }
  for (let i = 0; i < steps.value.length; i++) {
    if (cancelled) return
    const step = steps.value[i]
    for (let c = 1; c <= step.cmd.length; c++) {
      if (cancelled) return
      typingCmd.value = step.cmd.slice(0, c)
      scrollToEnd()
      await sleep(TYPE_MS)
    }
    await sleep(120)
    for (let l = 1; l <= step.out.length; l++) {
      if (cancelled) return
      typingOut.value = step.out.slice(0, l)
      scrollToEnd()
      await sleep(OUT_LINE_MS)
    }
    shown.value = [...shown.value, { cmd: step.cmd, out: step.out.slice() }]
    typingCmd.value = ''
    typingOut.value = []
    scrollToEnd()
    if (i < steps.value.length - 1) await sleep(STEP_GAP_MS)
  }
  if (cancelled) return
  playing.value = false
  done.value = true
}

function skip() {
  cancelled = true
  shown.value = steps.value.slice()
  typingCmd.value = ''
  typingOut.value = []
  playing.value = false
  done.value = true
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
  io = new IntersectionObserver((entries) => {
    if (entries.some((e) => e.isIntersecting)) {
      io?.disconnect()
      io = null
      void play()
    }
  }, { threshold: 0.35 })
  if (bodyRef.value?.parentElement) io.observe(bodyRef.value.parentElement)
})
onBeforeUnmount(() => {
  cancelled = true
  io?.disconnect()
  timers.forEach((id) => window.clearTimeout(id))
  timers = []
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
          @click="play"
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
</template>

<style scoped>
.term {
  margin: 16px 0;
  border: 1px solid var(--vp-c-divider);
  border-radius: 10px;
  background: #1b1f27;
  color: #e6e6e6;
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
  background: #262b35;
  border-bottom: 1px solid rgba(255, 255, 255, 0.06);
  user-select: none;
}
.term-dots { display: inline-flex; gap: 6px; }
.term-dots i {
  width: 11px; height: 11px; border-radius: 50%;
  background: #ff5f57;
}
.term-dots i:nth-child(2) { background: #febc2e; }
.term-dots i:nth-child(3) { background: #28c840; }
.term-title {
  flex: 1;
  font-size: 0.75rem;
  color: #aab2c0;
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
  border: 1px solid rgba(255, 255, 255, 0.12);
  background: rgba(255, 255, 255, 0.04);
  color: #cdd3de;
  cursor: pointer;
}
.term-btn:hover { background: rgba(255, 255, 255, 0.1); color: #fff; }
.term-body {
  padding: 12px 14px;
  max-height: 420px;
  overflow: auto;
  white-space: pre;
  tab-size: 4;
}
.term-line { min-height: 1.6em; }
.term-prompt { color: #7ee787; margin-right: 0.5em; user-select: none; }
.term-cmd { color: #e6e6e6; }
.term-out { color: #c9d1d9; }
.term-caret {
  display: inline-block;
  width: 0.55em;
  height: 1.1em;
  margin-left: 1px;
  vertical-align: text-bottom;
  background: #e6e6e6;
  animation: term-blink 1s steps(1) infinite;
}
.term--playing .term-caret { animation: none; }
@keyframes term-blink { 50% { opacity: 0; } }
@media (prefers-reduced-motion: reduce) {
  .term-caret { animation: none; }
}
</style>
