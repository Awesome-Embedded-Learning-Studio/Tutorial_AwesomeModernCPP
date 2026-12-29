<script setup lang="ts">
import { computed, ref } from 'vue'
import Lab from './Lab.vue'

// Use the same half periods and bytes as wave.hpp. SVG scales the trace, not the data.
const channels = ['SCK', 'MOSI', 'MISO', 'CS']
const paths = [0, 0xb2, 0x69, 0].map((byte, i) => {
  let path = `M0 ${i === 3 ? 4 : 24}`
  for (let half = 0; half < 16; ++half) {
    const high = i === 0 ? half % 2 : (byte >> (7 - Math.floor(half / 2))) & 1
    path += ` V${high ? 4 : 24} h10`
  }
  return path
})
const colors = ['#76e3d8', '#ffcb7a', '#ec9de9', '#93b9ff']
type Action = '↑' | '↓' | '空格' | number
const history = ref<Action[]>([])
const step = ref(0)
const panel = ref<HTMLElement>()
const split = ref(40)
const drag = ref<{ id: number, start: number }>()
const state = computed(() => {
  let focus = 0
  const enabled = channels.map(() => true)
  for (const key of history.value.slice(0, step.value)) {
    if (key === '↑' || key === '↓') focus = (focus + (key === '↓' ? 1 : 3)) % channels.length
    else {
      if (typeof key === 'number') focus = key
      enabled[focus] = !enabled[focus]
    }
  }
  return { focus, enabled, count: enabled.filter(Boolean).length }
})
function send(key: Action) {
  if (step.value >= 64) return
  history.value.splice(step.value, Infinity, key)
  step.value++
}
function keyboard(e: KeyboardEvent) {
  if (e.ctrlKey || e.metaKey || e.altKey || e.isComposing) return
  const key = e.key
  if (key === 'ArrowDown') send('↓')
  else if (key === 'ArrowUp') send('↑')
  else if (key === ' ') send('空格')
  else if (key === 'ArrowLeft' || key === 'ArrowRight') adjust(split.value + (key === 'ArrowLeft' ? -2 : 2))
  else if (key === 'Escape' && drag.value) cancel()
  else return
  e.preventDefault()
}
function adjust(pct: number) {
  split.value = Math.max(35, Math.min(65, Math.round(pct)))
}
function start(e: PointerEvent) {
  if (e.button !== 0 || drag.value) return
  panel.value?.focus({ preventScroll: true })
  const handle = e.currentTarget as HTMLElement
  handle.setPointerCapture(e.pointerId)
  drag.value = { id: e.pointerId, start: split.value }
}
function move(e: PointerEvent) {
  if (drag.value?.id !== e.pointerId || !panel.value) return
  const box = panel.value.getBoundingClientRect()
  adjust(100 * (e.clientX - box.left) / box.width)
}
function cancel() {
  if (drag.value) split.value = drag.value.start
  drag.value = undefined
}
function reset() {
  cancel()
  history.value = []
  step.value = 0
  split.value = 40
}
</script>

<template>
  <Lab title="TinyScope" detail="网页模拟 · 8 位信号">
    <div ref="panel" class="screen" tabindex="0" role="group" aria-label="逻辑分析仪，上下选行，空格开关，左右调宽" @keydown="keyboard">
      <div class="summary" aria-live="polite">通道 {{ state.count }}/4 <span>焦点 {{ channels[state.focus] }}</span></div>
      <div class="traces" :style="{ '--split': split + '%' }">
        <div v-for="(channel, i) in channels" :key="channel" class="signal" :style="{ color: colors[i] }">
          <button type="button" :aria-label="channel" :aria-pressed="state.enabled[i]" tabindex="-1"
            :class="{ current: i === state.focus }" @click="send(i); panel?.focus({ preventScroll: true })">
            {{ i === state.focus ? '>' : ' ' }}[{{ state.enabled[i] ? 'x' : ' ' }}] {{ channel }}
          </button>
          <svg v-if="state.enabled[i]" viewBox="0 0 160 28" preserveAspectRatio="none" aria-hidden="true">
            <path :d="paths[i]" fill="none" stroke="currentColor" stroke-width="2" vector-effect="non-scaling-stroke" />
          </svg>
          <span v-else class="off">通道已关闭</span>
        </div>
        <div class="handle" role="separator" aria-orientation="vertical" aria-label="通道栏宽度" tabindex="0"
          :aria-valuenow="split" aria-valuemin="35" aria-valuemax="65" @pointerdown="start" @pointermove="move"
          @pointerup="e => { if (drag?.id === e.pointerId) { move(e); drag = undefined } }" @lostpointercapture="cancel" />
      </div>
    </div>
    <div class="controls">
      <button v-for="key in (['↑', '↓', '空格'] as const)" :key="key" type="button" :disabled="step >= 64" @click="send(key)">{{ key }}</button>
      <button type="button" @click="reset">重置</button>
      <small>点通道名或在波形区按方向键、空格，拖竖线调宽。</small>
    </div>
    <div v-if="history.length" class="note">
      <div class="controls">
        <button type="button" @click="step = 0">回到开头</button>
        <button type="button" :disabled="!step" @click="step--">上一步</button>
        <button type="button" :disabled="step === history.length" @click="step++">回放一步</button>
        <small>通道操作 {{ step }} / {{ history.length }}</small>
      </div>
      <div class="log"><span v-for="(item, i) in history" :key="i" :class="{ pending: i >= step }">{{ typeof item === 'number' ? '点 ' + channels[item] : item }}</span></div>
      <small v-if="step === 64">已记满 64 次。重置后可以再试。</small>
      <small v-else-if="step < history.length">此时改动通道，会从这一步重新记录。</small>
    </div>
  </Lab>
</template>

<style scoped>
.summary { display: flex; justify-content: space-between; padding: 0 2px 10px; border-bottom: 1px solid #34445a; }
.summary span, .off { font-size: 13px; color: #b2bfd2; }
.traces { position: relative; margin-top: 8px; }
.signal { display: grid; grid-template-columns: max(86px, var(--split)) minmax(0, 1fr); align-items: center; min-height: 46px; }
.screen .signal button, .screen .signal button:hover:enabled, .screen .signal button[aria-pressed] {
  font: 14px var(--vp-font-family-mono); text-align: left; padding: 4px 0; color: inherit;
  background: transparent; border: 0; margin-right: 8px; white-space: nowrap;
}
.screen .signal button.current, .screen .signal button:hover:enabled { background: #ffffff19; }
.signal svg { width: calc(100% - 12px); height: 30px; margin-left: 12px; background: repeating-linear-gradient(90deg, #34445a 0 1px, transparent 1px 12.5%); }
.off { padding-left: 12px; }
.handle { position: absolute; inset: 0 auto 0 max(86px, var(--split)); width: 18px; transform: translateX(-50%); cursor: col-resize; touch-action: none; }
.handle::before { content: ''; display: block; width: 3px; margin: auto; height: 100%; border-radius: 4px; background: #7a91aa; }
.handle:hover::before, .handle:focus::before { background: white; }
.log { display: flex; gap: 0 12px; flex-wrap: wrap; margin-top: 6px; font-family: var(--vp-font-family-mono); }
.pending { color: var(--vp-c-text-3); text-decoration: underline dotted; }
</style>
