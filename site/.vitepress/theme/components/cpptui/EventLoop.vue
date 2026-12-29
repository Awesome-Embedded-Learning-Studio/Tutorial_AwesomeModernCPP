<script setup lang="ts">
import { computed, ref } from 'vue'
import Lab from './Lab.vue'

const initial = () => ({ cols: 52, keys: 0, ticks: 0 })
const model = ref(initial())
const frame = ref(initial())
const paused = ref(true)
const cols = ref(52)
const keys = ref(0)
const due = ref(false)
const dirty = ref(false)
const note = ref('试试先送两个键，再改变尺寸，让时钟到期。')
const waiting = computed(() => [
  cols.value !== model.value.cols && 'resize',
  keys.value && `key × ${keys.value}`,
  due.value && 'tick',
].filter(Boolean).join(' → '))
function advance() {
  if (dirty.value) {
    frame.value = { ...model.value }
    dirty.value = false
    note.value = '下一轮开头才取 frame。现在画面跟上了，再去等输入。'
    return
  }
  if (!waiting.value) return
  const events = waiting.value
  model.value = { cols: cols.value, keys: model.value.keys + keys.value, ticks: model.value.ticks + Number(due.value) }
  keys.value = 0
  due.value = false
  dirty.value = true
  note.value = `${events}。这一轮的 update 已结束，画面还是上一张。`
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
  note.value = '已回到第一帧。'
}
</script>

<template>
  <Lab title="画面比状态晚了多久？" detail="一次唤醒的简化模拟">
    <div class="controls">
      <button type="button" @click="keys++; flush()">送一个键</button>
      <button type="button" @click="cols = cols === 52 ? 30 : 52; flush()">调到 {{ cols === 52 ? 30 : 52 }} 列</button>
      <button type="button" :disabled="due" @click="due = true; flush()">时钟到期</button>
    </div>
    <div class="screen">屏幕上　{{ frame.cols }} 列 · {{ frame.keys }} 个键 · {{ frame.ticks }} 次滴答</div>
    <div class="note" aria-live="polite">
      程序里　{{ model.cols }} 列 · {{ model.keys }} 个键 · {{ model.ticks }} 次滴答<br />
      待处理　{{ waiting || '无' }}　{{ dirty ? '需要重画' : '无需重画' }}
    </div>
    <div class="controls">
      <label><input v-model="paused" type="checkbox" @change="flush" />暂停，分步看</label>
      <button type="button" class="primary" :disabled="!paused || !(waiting || dirty)" @click="advance">{{ dirty ? '画下一帧' : '分派事件' }}</button>
      <button type="button" @click="reset">重置</button>
    </div>
    <div>{{ note }}</div>
    <small>这里假定应用请求了定时提醒，按键已经解码。窗口只查当前尺寸，时钟由您手动推进，不模拟 poll 的实际耗时。</small>
  </Lab>
</template>
