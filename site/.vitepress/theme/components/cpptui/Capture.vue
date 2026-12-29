<script setup lang="ts">
import { computed, ref } from 'vue'
import Lab from './Lab.vue'

const props = defineProps<{ inspect?: boolean }>()
const buttons = ['加一', '清零'] as const
type Target = typeof buttons[number]
const initial = ref(0)
const focus = ref<Target>('加一')
const action = ref('等待操作')
const owner = ref<Target>()
const under = ref<Target>()
const active = ref<number>()
const last = ref<{ start: Target, end?: Target }>()
const cancelled = ref(false)
const choices = computed(() => {
  const pair = last.value
  const end = pair?.end
  return [end, pair && pair.start === end ? pair.start : undefined]
})
function result(action?: Target) {
  return action === '加一' ? initial.value + 1 : action === '清零' ? 0 : initial.value
}
function trigger(key: Target) {
  focus.value = key
  initial.value = result(key)
  action.value = `执行了${key}`
}
function activate(key: Target) {
  if (props.inspect) trigger(key)
  else finish(key, key)
}
function finish(start: Target, end?: Target) {
  active.value = owner.value = under.value = undefined
  cancelled.value = false
  last.value = { start, end }
  if (props.inspect) {
    focus.value = start
    if (start === end) trigger(start)
    else action.value = '松手时在原按钮外，未触发'
  }
}
function start(event: PointerEvent, key: Target) {
  if (event.button !== 0 || active.value !== undefined) return
  const target = event.currentTarget as HTMLButtonElement
  target.focus({ preventScroll: true })
  target.setPointerCapture(event.pointerId)
  active.value = event.pointerId
  focus.value = key
  action.value = '按住，等待松手'
  under.value = owner.value = key
  last.value = undefined
  cancelled.value = false
}
function move(event: PointerEvent) {
  if (event.pointerId !== active.value) return
  // Captured events target the original button. Hit testing needs the live coordinates.
  const target = event.currentTarget as HTMLButtonElement
  const hit = document.elementFromPoint(event.clientX, event.clientY)
  under.value = buttons.find(key => target.parentElement?.contains(hit) && hit?.getAttribute('data-key') === key)
}
function release(event: PointerEvent) {
  if (active.value !== event.pointerId || !owner.value) return
  move(event)
  finish(owner.value, under.value)
}
function cancel() {
  if (active.value === undefined) return
  active.value = owner.value = under.value = undefined
  cancelled.value = true
  action.value = '已取消'
}
</script>

<template>
  <Lab :title="inspect ? '看看两个按钮里记着什么' : '这一下算谁的？'" detail="TinyCounter · 网页模拟">
    <div v-if="!inspect" class="controls">
      每次从 <strong>{{ initial }}</strong> 开始
      <button type="button" :disabled="!!owner" @click="initial = 7 - initial">换成 {{ 7 - initial }} 再试</button>
    </div>
    <div class="screen" @keydown.esc="cancel">
      <div v-if="inspect" aria-live="polite">计数 {{ initial }} · {{ action }}</div>
      <div class="targets">
        <button v-for="key in buttons" :key="key" :data-key="key" type="button"
          :class="{ hit: under === key, pressed: owner === key && under === key }"
          @pointerdown="start($event, key)" @pointermove="move" @pointerup="release"
          @lostpointercapture="cancel" @pointercancel="cancel" @click="e => { if (e.detail === 0) activate(key) }">
          {{ inspect && focus === key ? '▼' : '' }}[ {{ key }} ]
        </button>
      </div>
      <div v-if="inspect" class="tree">
        Row · 捕获：{{ owner ?? '无' }}
        <div v-for="(key, i) in buttons" :key="key">
          {{ i ? '└' : '├' }} Button {{ key }} · pressed={{ owner === key && under === key }}
          <b v-if="focus === key"> ← 焦点</b>
        </div>
      </div>
      <div v-else aria-live="polite">
        <template v-if="owner">指针下方：{{ under ?? '空白处' }}　捕获：{{ owner }}</template>
        <template v-else-if="last">松手处：{{ last.end ?? '空白处' }}　收到松手：{{ last.start }}</template>
        <template v-else>{{ cancelled ? '已取消，两个按钮都不执行。' : '按住「加一」，拖到「清零」上松手。' }}</template>
      </div>
    </div>
    <div v-if="!inspect" class="pair" aria-live="polite">
      <div v-for="(item, i) in choices" :key="i" class="note">
        {{ i ? 'TinyCounter 的判断' : '只看松手的位置' }}
        <div class="number">{{ initial }} → {{ last || cancelled ? result(item) : '?' }}</div>
        {{ last ? item ? `执行了${item}` : '都没触发' : cancelled ? '已取消' : '等您松手' }}
      </div>
    </div>
    <div class="controls">
      <button type="button" :disabled="!!owner" @click="finish('加一', '清零')">代我拖到清零</button>
      <template v-if="inspect">
        <button type="button" :disabled="!!owner" @click="focus = focus === '加一' ? '清零' : '加一'; action = '焦点移到了' + focus">模拟 Tab</button>
        <button type="button" :disabled="!!owner" @click="trigger(focus)">模拟回车</button>
      </template>
      <button v-else type="button" :disabled="!!owner" @click="finish('加一', '加一')">在加一上松手</button>
    </div>
    <small v-if="inspect">▼ 指向模拟终端里的焦点。下面的按键只发给计数器，键盘上的 Tab 仍然用来浏览网页。</small>
    <small v-else>换初值会重算上一次操作。可以用 Tab 和回车选择按钮，或在拖动中按 Esc 取消。</small>
  </Lab>
</template>

<style scoped>
.screen { font-size: 13px; }
.targets { display: flex; gap: 16px; margin: 8px 0 12px; }
.tree b { color: #78ddcb; }
.screen .targets button, .screen .targets button:hover:enabled {
  flex: 1; background: #213650; min-height: 52px; border: 2px solid #456283;
  padding: 6px; color: white; touch-action: none; user-select: none; font: 600 16px var(--vp-font-family-mono);
}
.screen .targets button.hit, .screen .targets button.hit:hover { border-color: #ffc978; }
.screen .targets button.pressed, .screen .targets button.pressed:hover { background: #78ddcb; color: #112238; }
.number { font: 600 23px/1.6 var(--vp-font-family-mono); color: var(--vp-c-brand-1); }
</style>
