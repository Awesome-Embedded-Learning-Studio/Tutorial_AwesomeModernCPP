<script setup lang="ts">
import { computed, onUnmounted, ref, watch } from 'vue'
import { buildList, traces } from './structure-traces'
import LinkedListBoard from './LinkedListBoard.vue'
import TraceBoard from './TraceBoard.vue'

const props = defineProps<{ kind: 'hash' | 'avl' | 'rb' | keyof typeof traces }>()
// Parents are indexed by key - 1. Zero marks the root. Key order fixes
// horizontal position, so a rotation preserves the visible in-order sequence.
function tree(note: string, parents: number[], red: number[] = []) {
  const nodes = parents.map((parent, i) => {
    let depth = 0
    for (let p = parent; p; p = parents[p - 1]) depth++
    return { key: i + 1, parent, depth, red: red.includes(i + 1),
      x: 210 + (i - (parents.length - 1) / 2) * Math.min(92, 350 / parents.length),
      y: 32 + depth * 55 }
  })
  // Keep the same endpoints through a parent/child reversal during rotation.
  const edges = nodes.filter(n => n.parent).map(n => {
    const p = nodes[n.parent - 1]
    return p.key < n.key ? { from: p, to: n } : { from: n, to: p }
  })
  function preorder(parent: number): number[] {
    return nodes.filter(n => n.parent === parent).flatMap(n => [n.key, ...preorder(n.key)])
  }
  return { note, nodes, edges, order: preorder(0).join(' ') }
}
const straight = [2, 3, 0]
const balanced = [2, 0, 2]
const scenes = {
  avl: [
    tree('依次插入 3、1、2。节点 2 在 1 的右边，先转这棵左子树。', [3, 1, 0]),
    tree('对 1 左旋。2 接替 1 成为 3 的左孩子，现在三个节点都往左排。', straight),
    tree('对 3 右旋。2 成了根，左右子树各有一个节点。', balanced),
  ],
  rb: [
    tree('插入 1。根节点涂黑。', [0]),
    tree('插入 2。父节点 1 是黑色，不用修复。', [0, 1], [2]),
    tree('插入 3。2 和 3 都是红色，叔叔是黑色空节点。', [0, 1, 2], [2, 3]),
    tree('对 1 左旋，2 涂黑，1 涂红。', balanced, [1, 3]),
    tree('插入 4。父节点 3 和叔叔 1 都是红色。', [2, 0, 2, 3], [1, 3, 4]),
    tree('1 和 3 涂黑，2 先涂红，再因它是根而涂黑。', [2, 0, 2, 3], [4]),
    tree('插入 5。4 和 5 都是红色，叔叔是黑色空节点。', [2, 0, 2, 3, 4], [4, 5]),
    tree('对 3 左旋，4 涂黑，3 涂红。', [2, 0, 4, 2, 4], [3, 5]),
    tree('插入 6。父节点 5 和叔叔 3 都是红色。', [2, 0, 4, 2, 4, 5], [3, 5, 6]),
    tree('3 和 5 涂黑，4 涂红。4 的父节点 2 是黑色，修复结束。', [2, 0, 4, 2, 4, 5], [4, 6]),
    tree('插入 7。6 和 7 都是红色，叔叔是黑色空节点。', [2, 0, 4, 2, 4, 5, 6], [4, 6, 7]),
    tree('对 5 左旋，6 涂黑，5 涂红。现在从根到每个空节点都经过三个黑节点（含空节点）。', [2, 0, 4, 2, 6, 4, 6], [4, 5, 7]),
  ],
  hash: [
    '查找 15。15 % 7 = 1，两种查法先看到的都是 1。',
    '沿着链走到下一个节点，或往右探测一格。两处读到的都是 8。',
    '第三次都找到了 15。它在桶 1 的链上，在另一张表里占下标 3。',
    '在线性探测表里插入 9。9 % 7 = 2，下标 2 已经存了 8。',
    '下标 3 存了 15，继续往右。',
    '下标 4 存了 2，还得再看一格。',
    '下标 5 为空，放入 9。这次插入一共探测了四格。',
  ].map(note => tree(note, [])),
}
const titles = { hash: '查找 15，再插入 9', avl: '左右型双旋', rb: '红黑树依次插入 1 到 7' }
const building = ref(false)
const board = computed(() => {
  if (props.kind === 'next' && building.value) return buildList
  return props.kind in traces ? traces[props.kind as keyof typeof traces] : null
})
const title = computed(() => board.value?.title ?? titles[props.kind as keyof typeof titles])
const step = ref(0)
const frames = computed(() => scenes[props.kind as keyof typeof scenes])
const frame = computed(() => frames.value[step.value])
const count = computed(() => board.value?.steps.length ?? frames.value.length)
const last = computed(() => step.value === count.value - 1)
const slot = computed(() => step.value < 3 ? step.value + 1 : step.value - 1)
const probes = computed(() => [1, 2, 3, 2, 3, 4, 5].slice(step.value < 3 ? 0 : 3, step.value + 1))
const levels = computed(() => {
  const rows: string[][] = []
  for (const n of frame.value.nodes) (rows[n.depth] ??= []).push(`${n.key}${n.red ? 'r' : 'b'}`)
  return rows.map(row => row.join(' ')).join(' | ')
})
const playing = ref(false)
let timer: ReturnType<typeof setInterval>
function stop() {
  clearInterval(timer)
  playing.value = false
}
function jump(index: number) {
  stop()
  step.value = index
}
function toggle() {
  if (playing.value) return stop()
  if (last.value) step.value = 0
  playing.value = true
  timer = setInterval(() => {
    step.value++
    if (last.value) stop()
  }, 2600)
}
function selectListMode(build: boolean) {
  jump(0)
  building.value = build
}
watch(() => props.kind, () => selectListMode(false))
onUnmounted(stop)
</script>

<template>
  <section class="trace" :aria-label="title">
    <div class="heading">
      <div v-if="kind === 'next'" class="modes" role="group" aria-label="链表演示">
        <button type="button" :aria-pressed="!building" @click="selectListMode(false)">沿 next 遍历</button>
        <button type="button" :aria-pressed="building" @click="selectListMode(true)">从尾部建链</button>
      </div>
      <strong v-else>{{ title }}</strong>
      <span>{{ step + 1 }} / {{ count }}</span>
    </div>
    <LinkedListBoard v-if="kind === 'next'" :building="building" :step="step" />
    <TraceBoard v-else-if="board" :scene="board" :step="step" />
    <svg v-else-if="kind === 'hash'" viewBox="0 0 420 224" role="img" :aria-label="frame.note">
      <text x="14" y="30">链地址 · 桶 1</text>
      <path d="M159 68H335" />
      <g v-for="(value, i) in [1, 8, 15]" :key="value" :transform="`translate(${159 + 88*i} 68)`">
        <circle r="22" :class="{ active: i === step }" />
        <text class="key" :class="{ lit: i === step }">{{ value }}</text>
        <path v-if="i < 2" d="M55 -5L62 0L55 5" />
      </g>
      <text x="14" y="127">线性探测 · {{ step < 3 ? '查找 15' : '插入 9' }}</text>
      <g v-for="(value, i) in ['·', 1, 8, 15, 2, last ? 9 : '·', '·']" :key="i" :transform="`translate(${39 + i*57} 166)`">
        <rect x="-24" y="-22" width="48" height="44" rx="9" :class="{ active: slot === i }" />
        <text class="key" :class="{ lit: slot === i }">{{ value }}</text>
        <text text-anchor="middle" y="45">{{ i }}</text>
      </g>
    </svg>
    <svg v-else :viewBox="kind === 'avl' ? '0 0 420 176' : '0 0 420 284'" role="img" :aria-label="frame.note">
      <path v-for="{ from, to } in frame.edges" :key="`${from.key}-${to.key}`" class="edge" :d="`M${from.x} ${from.y} L${to.x} ${to.y}`" />
      <g v-if="kind === 'rb'" transform="translate(22 214)">
        <circle class="red" r="7" /><text x="14" y="6">r 红节点</text>
        <circle class="black" cy="32" r="7" /><text x="14" y="38">b 黑节点</text>
      </g>
      <g v-for="n in frame.nodes" :key="n.key" class="node" :style="{ transform: `translate(${n.x}px, ${n.y}px)` }">
        <circle r="22" :class="kind === 'avl' ? 'active' : n.red ? 'red' : 'black'" />
        <text class="key lit">{{ n.key }}</text>
      </g>
    </svg>
    <div class="readout">
      <template v-if="board">{{ board.steps[step].action }}</template>
      <template v-else-if="kind === 'rb'">{{ levels }}</template>
      <template v-else-if="kind === 'avl'">前序 {{ frame.order }}　·　中序 1 → 2 → 3</template>
      <template v-else>探测下标　{{ probes.join(' → ') }}</template>
    </div>
    <div class="note" aria-live="polite">{{ board?.steps[step].note ?? frame.note }}</div>
    <input type="range" aria-label="演示步骤" min="0" :max="count - 1" :value="step" @input="jump(($event.target as HTMLInputElement).valueAsNumber)">
    <div class="controls">
      <button type="button" :disabled="!step" @click="jump(step - 1)">上一步</button>
      <button type="button" class="play" @click="toggle">{{ playing ? '暂停' : last ? '重播' : '播放' }}</button>
      <button type="button" :disabled="last" @click="jump(step + 1)">下一步</button>
    </div>
    <details v-if="$slots.default" @toggle="stop"><summary>对照终端截图</summary><slot /></details>
  </section>
</template>

<style scoped>
.trace { --ink: var(--vp-c-text-1); --accent: #087c73; margin: 24px 0; border: 1px solid var(--vp-c-divider); border-radius: 16px; overflow: hidden; background: var(--vp-c-bg); color: var(--ink); font-size: 15px }
.heading, .controls { display: flex; align-items: center; justify-content: space-between; padding: 14px 18px; gap: 6px }
.heading span { white-space: nowrap; font: 14px var(--vp-font-family-mono); color: var(--vp-c-text-2) }
svg { width: 100%; max-width: 540px; display: block; margin: auto; background: radial-gradient(var(--vp-c-divider) .85px, transparent 1px) center / 16px 16px }
text { fill: var(--ink); font-size: 17px }
.key { text-anchor: middle; dominant-baseline: central; font: bold 20px var(--vp-font-family-mono) }
.lit { fill: white }
path { fill: none; stroke: #8495a8; stroke-width: 2.5; transition: d .48s ease-in-out }
.edge { animation: connect .16s .32s backwards }
@keyframes connect { from { opacity: 0 } to { opacity: 1 } }
rect, circle { fill: var(--vp-c-bg-soft); stroke: #91a4b6; transition: fill .35s }
.node { transition: transform .48s ease-in-out }
.active { fill: var(--accent); stroke: #39bdaa }
.red { fill: #c33649; stroke: #ff939a }
.black { fill: #172334; stroke: #94a3b8 }
.readout { text-align: center; padding: 8px; background: var(--vp-c-bg-soft); font: 14px/1.6 var(--vp-font-family-mono) }
.note { margin: 12px 18px; min-height: 3.4em; line-height: 1.7 }
input { display: block; width: calc(100% - 36px); margin: 0 18px; accent-color: var(--accent); cursor: pointer }
.controls { justify-content: center }
button { flex: 1; max-width: 116px; border-radius: 9px; background: var(--vp-c-bg-soft); min-height: 40px; font-weight: 600 }
button:disabled { opacity: .45 }
button:enabled:hover { filter: brightness(.9) }
.play { background: var(--accent); color: white }
.modes { display: flex; padding: 3px; border-radius: 11px; background: var(--vp-c-bg-soft) }
.modes button { flex: auto; font-size: 14px; padding: 0 8px; min-height: 34px; color: var(--vp-c-text-2); white-space: nowrap }
.modes + span { font-size: 13px }
.modes [aria-pressed=true] { background: var(--vp-c-bg); color: var(--ink); box-shadow: 0 1px 4px #132e4326 }
details { padding: 10px 18px; border-top: 1px solid var(--vp-c-divider) }
summary { cursor: pointer; color: var(--vp-c-text-2); font-size: 14px }
@media (prefers-reduced-motion: reduce) { .node, path, circle, rect { transition: none; animation: none } }
</style>
