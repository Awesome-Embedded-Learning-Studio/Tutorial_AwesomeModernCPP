<script setup lang="ts">
import { computed, ref } from 'vue'
import { useLabText } from '../useLabText'
import Lab from './Lab.vue'

const { t } = useLabText()
const initial = () => ({ cols: 52, keys: 0, ticks: 0 })
function describe({ cols, keys, ticks }: ReturnType<typeof initial>) {
  return t(`${cols} 列 · ${keys} 个键 · ${ticks} 次滴答`,
    `${cols} columns · ${keys} ${keys === 1 ? 'key' : 'keys'} · ${ticks} ${ticks === 1 ? 'tick' : 'ticks'}`)
}
const model = ref(initial())
const frame = ref(initial())
const paused = ref(true)
const cols = ref(52)
const keys = ref(0)
const due = ref(false)
const dirty = ref(false)
const note = ref<[string, string]>(['试试先送两个键，再改变尺寸，让时钟到期。', 'Try sending two keys, resizing the window, then letting the timer expire.'])
const waiting = computed(() => [
  cols.value !== model.value.cols && 'resize',
  keys.value && `key × ${keys.value}`,
  due.value && 'tick',
].filter(Boolean).join(' → '))
function advance() {
  if (dirty.value) {
    frame.value = { ...model.value }
    dirty.value = false
    note.value = ['下一轮开头才取 frame。现在画面跟上了，再去等输入。', 'We get the frame at the start of the next iteration. The screen has caught up. Now we wait for input again.']
    return
  }
  if (!waiting.value) return
  const events = waiting.value
  model.value = { cols: cols.value, keys: model.value.keys + keys.value, ticks: model.value.ticks + Number(due.value) }
  keys.value = 0
  due.value = false
  dirty.value = true
  note.value = [`${events}。这一轮的 update 已结束，画面还是上一张。`, `${events}. The update for this iteration is done, but the screen still shows the previous frame.`]
}
function flush() {
  if (!paused.value) while (dirty.value || waiting.value) advance()
}
function reset() {
  model.value = initial()
  frame.value = initial()
  keys.value = 0
  cols.value = 52
  due.value = dirty.value = false
  paused.value = true
  note.value = ['已回到第一帧。', 'Back to the first frame.']
}
</script>

<template>
  <Lab :title="t('画面比状态晚了多久？', 'How far behind the state is the screen?')" :detail="t('一次唤醒的简化模拟', 'A simplified simulation of one wake-up')">
    <div class="controls">
      <button type="button" @click="keys++; flush()">{{ t('送一个键', 'Send a key') }}</button>
      <button type="button" @click="cols = cols === 52 ? 30 : 52; flush()">{{ t('调到', 'Resize to') }} {{ cols === 52 ? 30 : 52 }} {{ t('列', 'columns') }}</button>
      <button type="button" :disabled="due" @click="due = true; flush()">{{ t('时钟到期', 'Let the timer expire') }}</button>
    </div>
    <div class="screen">{{ t('屏幕上', 'On screen') }}　{{ describe(frame) }}</div>
    <div class="note" aria-live="polite">
      {{ t('程序里', 'In the program') }}　{{ describe(model) }}<br />
      {{ t('待处理', 'Pending') }}　{{ waiting || t('无', 'None') }}　{{ dirty ? t('需要重画', 'Redraw needed') : t('无需重画', 'No redraw needed') }}
    </div>
    <div class="controls">
      <label><input v-model="paused" type="checkbox" @change="flush" />{{ t('暂停，分步看', 'Pause and step through') }}</label>
      <button type="button" class="primary" :disabled="!paused || !(waiting || dirty)" @click="advance">{{ dirty ? t('画下一帧', 'Draw next frame') : t('分派事件', 'Dispatch events') }}</button>
      <button type="button" @click="reset">{{ t('重置', 'Reset') }}</button>
    </div>
    <div>{{ t(...note) }}</div>
    <small>{{ t('这里假定应用请求了定时提醒，按键已经解码。窗口只查当前尺寸，时钟由您手动推进，不模拟 poll 的实际耗时。', 'We assume the application requested timer events and the keys are already decoded. We check only the current window size. You advance the clock manually, without simulating the actual time spent in poll.') }}</small>
  </Lab>
</template>
