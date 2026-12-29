<script setup lang="ts">
import { computed, ref } from 'vue'
import Lab from './Lab.vue'
import { useLabText } from '../useLabText'

const { t, en } = useLabText()
const props = defineProps<{ inspect?: boolean }>()
const buttons = ['加一', '清零'] as const
type Target = typeof buttons[number]
function label(key: Target) {
  return key === '加一' ? t('加一', 'Add one') : t('清零', 'Reset')
}
function executed(key: Target) {
  return t(`执行了${key}`, `Ran ${label(key)}`)
}
const initial = ref(0)
const focus = ref<Target>('加一')
const action = ref(t('等待操作', 'Waiting for input'))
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
  action.value = executed(key)
}
function simulateTab() {
  focus.value = focus.value === '加一' ? '清零' : '加一'
  action.value = t(`焦点移到了${focus.value}`, `Focus moved to ${label(focus.value)}`)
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
    else action.value = t('松手时在原按钮外，未触发', 'Released outside the original button. Neither action ran.')
  }
}
function start(event: PointerEvent, key: Target) {
  if (event.button !== 0 || active.value !== undefined) return
  const target = event.currentTarget as HTMLButtonElement
  target.focus({ preventScroll: true })
  target.setPointerCapture(event.pointerId)
  active.value = event.pointerId
  focus.value = key
  action.value = t('按住，等待松手', 'Pressed, waiting for release')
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
  action.value = t('已取消', 'Canceled')
}
</script>

<template>
  <Lab :title="inspect ? t('看看两个按钮里记着什么', 'What do the two buttons remember?') : t('这一下算谁的？', 'Which button gets the click?')" :detail="t('TinyCounter · 网页模拟', 'TinyCounter · Web demo')">
    <div v-if="!inspect" class="controls">
      {{ t('每次从', 'Each attempt starts at') }} <strong>{{ initial }}</strong> {{ t('开始', '') }}
      <button type="button" :disabled="!!owner" @click="initial = 7 - initial">{{ t(`换成 ${7 - initial} 再试`, `Try again with ${7 - initial}`) }}</button>
    </div>
    <div class="screen" :class="{ en }" @keydown.esc="cancel">
      <div v-if="inspect" aria-live="polite">{{ t('计数', 'Count') }} {{ initial }} · {{ action }}</div>
      <div class="targets">
        <button v-for="key in buttons" :key="key" :data-key="key" type="button"
          :class="{ hit: under === key, pressed: owner === key && under === key }"
          @pointerdown="start($event, key)" @pointermove="move" @pointerup="release"
          @lostpointercapture="cancel" @pointercancel="cancel" @click="e => { if (e.detail === 0) activate(key) }">
          {{ inspect && focus === key ? '▼' : '' }}[ {{ label(key) }} ]
        </button>
      </div>
      <div v-if="inspect" class="tree">
        Row · {{ t('捕获：', 'Capture: ') }}{{ owner ? label(owner) : t('无', 'none') }}
        <div v-for="(key, i) in buttons" :key="key">
          {{ i ? '└' : '├' }} Button {{ label(key) }} · pressed={{ owner === key && under === key }}
          <b v-if="focus === key"> ← {{ t('焦点', 'focus') }}</b>
        </div>
      </div>
      <div v-else aria-live="polite">
        <template v-if="owner">{{ t('指针下方：', 'Under pointer: ') }}{{ under ? label(under) : t('空白处', 'blank space') }}{{ t('　捕获：', ' · Capture: ') }}{{ label(owner) }}</template>
        <template v-else-if="last">{{ t('松手处：', 'Released over: ') }}{{ last.end ? label(last.end) : t('空白处', 'blank space') }}{{ t('　收到松手：', ' · Release sent to: ') }}{{ label(last.start) }}</template>
        <template v-else>{{ cancelled ? t('已取消，两个按钮都不执行。', 'Canceled. Neither action ran.') : t('按住「加一」，拖到「清零」上松手。', 'Press Add one, drag over to Reset, and release.') }}</template>
      </div>
    </div>
    <div v-if="!inspect" class="pair" aria-live="polite">
      <div v-for="(item, i) in choices" :key="i" class="note">
        {{ i ? t('TinyCounter 的判断', 'TinyCounter’s decision') : t('只看松手的位置', 'Release position only') }}
        <div class="number">{{ initial }} → {{ last || cancelled ? result(item) : '?' }}</div>
        {{ last ? item ? executed(item) : t('都没触发', 'Neither action ran') : cancelled ? t('已取消', 'Canceled') : t('等您松手', 'Waiting for release') }}
      </div>
    </div>
    <div class="controls">
      <button type="button" :disabled="!!owner" @click="finish('加一', '清零')">{{ t('代我拖到清零', 'Replay drag to Reset') }}</button>
      <template v-if="inspect">
        <button type="button" :disabled="!!owner" @click="simulateTab">{{ t('模拟 Tab', 'Simulate Tab') }}</button>
        <button type="button" :disabled="!!owner" @click="trigger(focus)">{{ t('模拟回车', 'Simulate Enter') }}</button>
      </template>
      <button v-else type="button" :disabled="!!owner" @click="finish('加一', '加一')">{{ t('在加一上松手', 'Release over Add one') }}</button>
    </div>
    <small v-if="inspect">{{ t('▼ 指向模拟终端里的焦点。下面的按键只发给计数器，键盘上的 Tab 仍然用来浏览网页。', '▼ marks focus in the simulated terminal. The simulated keys go only to the counter. Tab on your keyboard still navigates the page.') }}</small>
    <small v-else>{{ t('换初值会重算上一次操作。可以用 Tab 和回车选择按钮，或在拖动中按 Esc 取消。', 'Changing the initial value recalculates the last gesture. Use Tab and Enter to choose a button, or press Esc during a drag to cancel.') }}</small>
  </Lab>
</template>

<style scoped>
.screen { font-size: 13px; }
.screen.en { container-type: inline-size; }
.targets { display: flex; gap: 16px; margin: 8px 0 12px; }
.tree b { color: #78ddcb; }
.screen .targets button, .screen .targets button:hover:enabled {
  flex: 1; background: #213650; min-height: 52px; border: 2px solid #456283;
  padding: 6px; color: white; touch-action: none; user-select: none; font: 600 16px var(--vp-font-family-mono);
}
.screen.en .targets button, .screen.en .targets button:hover:enabled { font-size: clamp(11px, 5cqw, 16px); }
.screen .targets button.hit, .screen .targets button.hit:hover { border-color: #ffc978; }
.screen .targets button.pressed, .screen .targets button.pressed:hover { background: #78ddcb; color: #112238; }
.number { font: 600 23px/1.6 var(--vp-font-family-mono); color: var(--vp-c-brand-1); }
</style>
