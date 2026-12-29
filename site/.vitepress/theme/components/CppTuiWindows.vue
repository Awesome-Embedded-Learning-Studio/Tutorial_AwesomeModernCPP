<script setup lang="ts">
import { computed, ref, shallowRef } from 'vue'
import { useLabText } from './useLabText'

const { t, en } = useLabText()
const props = defineProps<{ scene?: 'modal' | 'drag' }>()
type Layer = 'confirm' | 'history' | 'none'
type Action = 'move' | 'resize'
type Box = { x: number, y: number, w: number, h: number }
type Drag = {
  action: Action
  before: Box
  pointer: { id: number, x: number, y: number } | null
}

const initial: Box = { x: 18, y: 5, w: 36, h: 8 }
const chips = ['F103C8', 'F103RB', 'F407VE']
const arrows = [
  { key: 'ArrowLeft', label: t('向左', 'Left'), text: '←', dx: -1, dy: 0 },
  { key: 'ArrowRight', label: t('向右', 'Right'), text: '→', dx: 1, dy: 0 },
  { key: 'ArrowUp', label: t('向上', 'Up'), text: '↑', dx: 0, dy: -1 },
  { key: 'ArrowDown', label: t('向下', 'Down'), text: '↓', dx: 0, dy: 1 },
]
const screen = ref<HTMLElement>()
const escButton = ref<HTMLButtonElement>()
const layer = ref<Layer>(props.scene === 'drag' ? 'history' : 'confirm')
const canDrag = computed(() => props.scene === 'drag' && layer.value === 'history')
const modal = ref(true)
const selected = ref(chips[0])
const pending = ref(chips[0])
const box = ref({ ...initial })
const drag = shallowRef<Drag | null>(null)
const historyLabel = computed(() => t('记录窗', 'History'))
const confirmLabel = computed(() => t('确认框', 'Confirmation dialog'))
const route = ref(props.scene === 'drag' ? historyLabel.value : confirmLabel.value)
const note = ref(props.scene === 'drag'
  ? t('拖动标题栏或右下角的 +，试试中途按 Esc。', 'Drag the title bar or the + at the bottom right. Try pressing Esc mid-drag.')
  : t('点左边的 F407VE，看看谁收到了这次点击。', 'Click F407VE on the left and see who gets the click.'))
const style = computed(() => ({
  left: `${box.value.x / 68 * 100}%`, top: `${box.value.y / 24 * 100}%`,
  width: `${box.value.w / 68 * 100}%`, height: `${box.value.h / 24 * 100}%`,
}))

function report(path: string, detail: string) {
  route.value = path
  note.value = detail
}

function finishDrag(undo: boolean) {
  const d = drag.value
  if (!d) return
  drag.value = null
  if (undo) box.value = d.before
  // Esc 撤销模拟拖动，指针捕获由浏览器在松手时释放。
  if (!d.pointer) escButton.value?.focus({ preventScroll: true })
  report(t('记录窗 → 拖动', 'History → Drag'), undo
    ? t('恢复按下前的矩形。再按 Esc 才关窗。', 'Restored the rectangle from before the press. Press Esc again to close the window.')
    : t('已松手，保留新的矩形。现在按 Esc 会关窗。', 'Released. The new rectangle stays in place. Esc now closes the window.'))
}

function open(next: Exclude<Layer, 'none'>, source = t('演示切换', 'Switch demo')) {
  if (drag.value) finishDrag(true)
  layer.value = next
  if (next === 'confirm') {
    pending.value = selected.value
    report(`${source} → ${confirmLabel.value}`, t(`预览记下了 ${pending.value}，试试点窗外的型号。`, `Preview saved ${pending.value}. Try clicking a model outside the dialog.`))
  } else {
    report(`${source} → ${historyLabel.value}`, t('试试分别点窗内的空白和窗外的型号。', 'Try clicking a blank area inside the window and a model outside it.'))
  }
}

function reset() {
  if (drag.value) finishDrag(true)
  modal.value = true
  box.value = { ...initial }
  selected.value = chips[0]
  open(props.scene === 'drag' ? 'history' : 'confirm', t('重置', 'Reset'))
}

function targetLabel(target: string) {
  if (target === '预览') return t('预览', 'Preview')
  if (target === '记录') return t('记录', 'History')
  return target || t('窗外空白', 'The blank area outside')
}

// 只模拟一次按下的分发。外面的演示开关不属于 TinyBoard。
function outside(target = '') {
  if (drag.value) return
  if (layer.value === 'confirm' && modal.value) {
    report(t('确认框 → 停止', 'Confirmation dialog → Stop'),
      t(`${targetLabel(target)} 没收到按下事件，表单仍选 ${selected.value}。`, `${targetLabel(target)} did not receive the press. The form still has ${selected.value} selected.`))
    return
  }
  const source = layer.value === 'history' ? t('记录窗关闭', 'History closed')
    : layer.value === 'confirm' ? t('跳过模态检查', 'Skip modal check') : t('表单', 'Form')
  if (layer.value === 'history') layer.value = 'none'
  if (target === '预览' || target === '记录') {
    open(target === '预览' ? 'confirm' : 'history', `${source} → ${targetLabel(target)}`)
  } else if (target) {
    selected.value = target
    report(`${source} → ${t('芯片列表', 'Chip list')}`, layer.value === 'confirm'
      ? t(`表单选了 ${target}，确认框仍显示 ${pending.value}。`, `The form has ${target} selected. The dialog still shows ${pending.value}.`)
      : t(`这次按下选中了 ${target}。`, `This press selected ${target}.`))
  } else {
    report(`${source} → ${t('空白处', 'Blank area')}`, t('没有命中表单上的按钮或型号。', 'The press missed all the buttons and chip models on the form.'))
  }
}

// 拖动中按 Esc 后，标题会移回原处。松手时浏览器可能把 click 发给共同祖先
// screen。只有真的在空白处按下才算点了窗外，不用这次合成的 click 关窗。
function pressBackground(event: PointerEvent) {
  if (!event.isPrimary || event.button !== 0) return
  if (event.target instanceof Element && !event.target.closest('button, .panel')) outside()
}

function inside() {
  if (drag.value) return
  if (layer.value === 'confirm' && !modal.value) {
    report(t('跳过模态检查 → 表单', 'Skip modal check → Form'), t('确认框没有拦截，演示省略了下方的其他控件。', 'The dialog let the press through. This demo omits the other widgets underneath.'))
  } else {
    report(layer.value === 'history' ? t('记录窗 → 停止', 'History → Stop') : t('确认框 → 停止', 'Confirmation dialog → Stop'),
      t('点在窗里，底下的表单没有收到这次按下。', 'You clicked inside the window. The form underneath did not receive the press.'))
  }
}

function escape() {
  if (drag.value) return finishDrag(true)
  const name = layer.value === 'history' ? historyLabel.value : confirmLabel.value
  layer.value = 'none'
  report(`Esc → ${name}`, t('已关窗。点底下的预览或记录再打开。', 'Window closed. Click Preview or History below to reopen it.'))
}

function confirm() {
  layer.value = 'none'
  report(`Enter → ${confirmLabel.value}`, t(`接受预览中的 ${pending.value}。这里只演示确认，不会写入记录。`, `Accepted ${pending.value} from Preview. This demo only confirms the choice. It does not save it to History.`))
}

const clamp = (v: number, lo: number, hi: number) => Math.max(lo, Math.min(v, hi))
function change(b: Box, dx: number, dy: number) {
  box.value = drag.value?.action === 'resize'
    ? { ...b, w: clamp(b.w + dx, 24, 68 - b.x), h: clamp(b.h + dy, 6, 24 - b.y) }
    : { ...b, x: clamp(b.x + dx, 0, 68 - b.w), y: clamp(b.y + dy, 0, 24 - b.h) }
}

function start(action: Action, event?: PointerEvent) {
  if (!canDrag.value || drag.value?.pointer || (event && (!event.isPrimary || event.button !== 0))) return
  if (drag.value) finishDrag(false)
  let pointer: Drag['pointer'] = null
  if (event) {
    const target = event.currentTarget as HTMLElement
    target.focus({ preventScroll: true })
    target.setPointerCapture(event.pointerId)
    pointer = { id: event.pointerId, x: event.clientX, y: event.clientY }
  }
  drag.value = { action, before: { ...box.value }, pointer }
  report(`${historyLabel.value} → ${action === 'move' ? t('移动', 'Move') : t('缩放', 'Resize')}`, pointer
    ? t('松手保留，Esc 撤销。', 'Release to keep the change, or press Esc to undo.')
    : t('用方向键或下面的箭头调整，点「松手」保留，Esc 撤销。', 'Use the arrow keys or the arrows below. Click Release to keep the change, or press Esc to undo.'))
}

function reportModal() {
  report(t('实验开关', 'Demo switch'), modal.value
    ? t('已恢复模态检查。', 'The modal check is back on.')
    : t('模拟跳过确认框的分发分支，点一个新型号试试。', 'The demo now skips the confirmation dialog when dispatching input. Try clicking another model.'))
}

function follow(e: PointerEvent) {
  const d = drag.value
  if (!d?.pointer || e.pointerId !== d.pointer.id || !screen.value) return
  const rect = screen.value.getBoundingClientRect()
  const dx = Math.round((e.clientX - d.pointer.x) * 68 / rect.width)
  const dy = Math.round((e.clientY - d.pointer.y) * 24 / rect.height)
  change(d.before, dx, dy)
  if (e.type === 'pointerup') finishDrag(false)
}

function cancel(e: PointerEvent) {
  if (drag.value?.pointer?.id === e.pointerId) finishDrag(true)
}

function onKey(e: KeyboardEvent) {
  if (e.defaultPrevented || e.altKey || e.ctrlKey || e.metaKey || e.shiftKey || e.isComposing) return
  if (e.key === 'Escape' && layer.value !== 'none') {
    e.preventDefault()
    e.stopPropagation()
    if (!e.repeat) escape()
  } else if (drag.value && !drag.value.pointer) {
    const arrow = arrows.find(a => a.key === e.key)
    if (!arrow) return
    e.preventDefault()
    change(box.value, arrow.dx, arrow.dy)
  }
}
</script>

<template>
  <section class="windows" :class="{ en }" :aria-label="t('TinyBoard 浮窗事件分发模拟', 'TinyBoard floating window event dispatch demo')" @keydown="onKey">
    <header><strong>TinyBoard · {{ t('浮窗实验', 'Floating windows') }}</strong><small>{{ t('68 × 24 简化模拟', 'Simplified 68 × 24 simulation') }}</small></header>
    <div class="tools">
      <button type="button" :aria-pressed="layer === 'confirm'" @click="open('confirm')">{{ confirmLabel }}</button>
      <button type="button" :aria-pressed="layer === 'history'" @click="open('history')">{{ historyLabel }}</button>
      <button type="button" class="reset" @click="reset">{{ t('重置', 'Reset') }}</button>
    </div>
    <label v-if="layer === 'confirm'" class="switch">
      <input v-model="modal" type="checkbox" @change="reportModal">
      {{ t('限制底层输入', 'Limit input to the dialog') }}
    </label>
    <div ref="screen" class="screen" @pointerdown="pressBackground" @pointermove="follow" @pointerup="follow" @pointercancel="cancel" @lostpointercapture="cancel">
      <div class="project">{{ t('工程名　温度记录仪', 'Project: Temperature Logger') }}</div>
      <div class="devices">
        <small>{{ t('目标芯片', 'Target chip') }}</small>
        <button v-for="chip in chips" :key="chip" type="button" :aria-pressed="selected === chip" @click.stop="outside(chip)">
          {{ selected === chip ? '>' : ' ' }} {{ chip }}
        </button>
      </div>
      <div class="pins" aria-hidden="true">[x] USART<br>[ ] SPI<br><br>{{ t('采样频率', 'Sampling rate') }} 21 Hz<br>-----#---------</div>
      <div class="chosen">{{ t('已选', 'Selected') }} {{ selected }}</div>
      <div class="actions">
        <button type="button" @click.stop="outside('预览')">[ {{ targetLabel('预览') }} ]</button>
        <button type="button" @click.stop="outside('记录')">[ {{ targetLabel('记录') }} ]</button>
      </div>
      <div v-if="layer !== 'none'" class="panel" :class="{ active: drag, alert: layer === 'confirm' && !modal }" :style="style" @click.stop="inside">
        <button v-if="canDrag" type="button" class="handle title" :aria-label="t('拖动记录窗，或按回车开始用方向键移动', 'Drag History or press Enter to start moving it with the arrow keys')" @pointerdown="start('move', $event)" @click.stop="!$event.detail && start('move')">{{ t('查看记录', 'View history') }}</button>
        <strong v-else class="title">{{ layer === 'confirm' ? t('确认配置', 'Confirm configuration') : t('查看记录', 'View history') }}</strong>
        <div class="content">{{ layer === 'confirm' ? pending + ' · 21 Hz' : t('暂无记录', 'No history yet') }}</div>
        <small>{{ layer === 'confirm' ? t('Enter 应用　Esc 取消', 'Enter: Apply · Esc: Cancel') : t('Esc 关闭', 'Esc: Close') }}</small>
        <button v-if="canDrag" type="button" class="handle corner" :aria-label="t('拖动右下角，或按回车开始用方向键缩放', 'Drag the bottom-right corner or press Enter to start resizing with the arrow keys')" @pointerdown="start('resize', $event)" @click.stop="!$event.detail && start('resize')">+</button>
        <span v-else class="corner">+</span>
      </div>
    </div>
    <div class="tools">
      <button ref="escButton" type="button" :disabled="layer === 'none'" @click="escape">Esc</button>
      <button v-if="layer === 'confirm'" type="button" :disabled="!modal" @click="confirm">{{ t('Enter 应用', 'Enter: Apply') }}</button>
      <template v-if="canDrag">
        <button type="button" :aria-pressed="drag?.action === 'move'" @click="start('move')">{{ t('移动', 'Move') }}</button>
        <button type="button" :aria-pressed="drag?.action === 'resize'" @click="start('resize')">{{ t('缩放', 'Resize') }}</button>
        <button type="button" :disabled="!drag" @click="finishDrag(false)">{{ t('松手', 'Release') }}</button>
      </template>
    </div>
    <div v-if="canDrag" class="tools">
      <button v-for="a in arrows" :key="a.key" type="button" :aria-label="a.label" :disabled="!drag || !!drag.pointer" @click="change(box, a.dx, a.dy)">{{ a.text }}</button>
      <samp>({{ box.x }}, {{ box.y }}) · {{ box.w }} × {{ box.h }}</samp>
    </div>
    <div class="report" role="status" aria-atomic="true">
      <strong>{{ route }}</strong><span>{{ note }}</span>
    </div>
    <small>{{ t('上方切换实验场景。表单只模拟型号和两个按钮，面板按格计算，文字和点按区域为触屏做了放大。Tab 照常浏览网页。', 'Switch scenes above. The form simulates only the chip models and two buttons. The panel uses terminal cells, with larger text and tap targets for touchscreens. Tab still navigates the page.') }}</small>
  </section>
</template>

<style scoped>
.windows { --accent: var(--vp-c-brand-1); display: grid; gap: 10px; margin: 1.6rem 0; padding: clamp(10px, 2.5vw, 18px); border: 1px solid var(--vp-c-divider); border-radius: 16px; font: 14px/1.5 var(--vp-font-family-base); color: var(--vp-c-text-1); }
header, .tools, .switch, .actions { display: flex; flex-wrap: wrap; align-items: center; gap: 6px; }
header { justify-content: space-between; }
small { color: var(--vp-c-text-2); font-size: 12px; }
button { padding: 6px 10px; min-height: 36px; color: inherit; background: var(--vp-c-default-soft); border: 1px solid transparent; border-radius: 7px; font: inherit; cursor: pointer; }
button[aria-pressed="true"], button:hover:enabled { border-color: var(--accent); color: var(--accent); background: var(--vp-c-brand-soft); }
button:disabled { opacity: .5; cursor: default; }
button:focus-visible, input:focus-visible { outline: 2px solid var(--accent); outline-offset: 1px; }
.reset { margin-left: auto; }
.switch { cursor: pointer; min-height: 32px; }
.switch input { width: 17px; height: 17px; accent-color: var(--accent); }
.screen { position: relative; isolation: isolate; height: 384px; overflow: hidden; border-radius: 10px; font: 14px/1.45 var(--vp-font-family-mono); background-color: var(--vp-c-bg-soft); background-image: radial-gradient(var(--vp-c-divider) .85px, transparent .9px); background-size: calc(100% / 34) 16px; user-select: none; container-type: inline-size; }
.project, .devices, .chosen, .actions, .pins { position: absolute; left: 2%; }
.project { top: 7%; font-weight: 600; }
.devices { top: 24%; width: 23%; display: grid; gap: 2px; }
.devices button { padding: 3px 0; background-color: var(--vp-c-bg); font-size: clamp(11px, 3.9cqw, 14px); white-space: nowrap; }
.devices button:focus-visible, .actions button:focus-visible { position: relative; z-index: 2; }
.pins { top: 31%; left: 54%; color: var(--vp-c-text-2); line-height: 1.9; }
.chosen { top: 61%; color: var(--accent); font-weight: 600; }
.actions { top: 71%; }
.actions button { background: var(--vp-c-bg); }
.panel { position: absolute; z-index: 1; display: flex; flex-direction: column; box-sizing: border-box; overflow: hidden; border: 1px solid var(--accent); border-radius: 8px; background: var(--vp-c-bg); box-shadow: 0 6px 18px #0002; }
.panel.alert { --accent: var(--vp-c-warning-1); border-style: dashed; }
.panel.active { box-shadow: 0 0 0 3px var(--vp-c-brand-soft), 0 6px 18px #0002; }
.panel .title { display: block; text-align: left; min-height: 32px; padding: 6px 8px; color: var(--accent); font: bold 13px/18px var(--vp-font-family-base); background: var(--vp-c-brand-soft); border-radius: 0; white-space: nowrap; }
.content, .panel small { padding: 4px 8px; overflow: hidden; text-overflow: ellipsis; white-space: nowrap; }
.content { font-size: clamp(11px, 3.5cqw, 14px); }
.panel small { max-width: calc(100% - 24px); margin-top: auto; font-size: clamp(10px, 3cqw, 12px); }
.en .panel .title { font-size: clamp(10px, 4cqw, 13px); white-space: normal; }
.en .panel small { font-family: var(--vp-font-family-base); white-space: normal; }
.en .pins { font-size: clamp(10px, 3.7cqw, 14px); }
.en .devices small { font: 12px/1.45 var(--vp-font-family-base); }
.corner { position: absolute; right: 0; bottom: 0; padding: 3px; color: var(--accent); font: bold 20px/1 var(--vp-font-family-mono); }
.handle { touch-action: none; cursor: move; }
.handle:focus-visible { outline-offset: -3px; }
.handle.corner { width: 32px; min-height: 32px; cursor: nwse-resize; }
samp { margin-left: auto; color: var(--vp-c-text-2); font: 13px var(--vp-font-family-mono); }
.report { display: grid; gap: 4px; padding: 10px 12px; background: var(--vp-c-bg-soft); border-left: 3px solid var(--accent); border-radius: 5px; }
.report strong { color: var(--accent); }
</style>
