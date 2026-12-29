<script setup lang="ts">
import { computed, onUnmounted, ref, watch } from 'vue'
import { enTraces, zhTraces } from './structure-traces'
import { useLabText } from './useLabText'
import LinkedListBoard from './LinkedListBoard.vue'
import TraceBoard from './TraceBoard.vue'

const props = defineProps<{ kind: 'hash' | 'avl' | 'rb' | keyof typeof zhTraces.traces }>()
const { t, en } = useLabText()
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
const scenes = computed(() => ({
  avl: [
    tree(t('依次插入 3、1、2。节点 2 在 1 的右边，先转这棵左子树。', 'Insert 3, 1, 2. Node 2 is to the right of 1. Rotate the left subtree first.'), [3, 1, 0]),
    tree(t('对 1 左旋。2 接替 1 成为 3 的左孩子，现在三个节点都往左排。', 'Rotate left at 1. Node 2 replaces 1 as the left child of 3. All three now lean left.'), straight),
    tree(t('对 3 右旋。2 成了根，左右子树各有一个节点。', 'Rotate right at 3. Node 2 becomes the root, with one node on each side.'), balanced),
  ],
  rb: [
    tree(t('插入 1。根节点涂黑。', 'Insert 1. Color the root black.'), [0]),
    tree(t('插入 2。父节点 1 是黑色，不用修复。', 'Insert 2. Its parent 1 is black, so no fix is needed.'), [0, 1], [2]),
    tree(t('插入 3。2 和 3 都是红色，叔叔是黑色空节点。', 'Insert 3. Both 2 and 3 are red. The uncle is a black null node.'), [0, 1, 2], [2, 3]),
    tree(t('对 1 左旋，2 涂黑，1 涂红。', 'Rotate left at 1. Color 2 black and 1 red.'), balanced, [1, 3]),
    tree(t('插入 4。父节点 3 和叔叔 1 都是红色。', 'Insert 4. Its parent 3 and uncle 1 are both red.'), [2, 0, 2, 3], [1, 3, 4]),
    tree(t('1 和 3 涂黑，2 先涂红，再因它是根而涂黑。', 'Color 1 and 3 black. Color 2 red, then black again because it is the root.'), [2, 0, 2, 3], [4]),
    tree(t('插入 5。4 和 5 都是红色，叔叔是黑色空节点。', 'Insert 5. Both 4 and 5 are red. The uncle is a black null node.'), [2, 0, 2, 3, 4], [4, 5]),
    tree(t('对 3 左旋，4 涂黑，3 涂红。', 'Rotate left at 3. Color 4 black and 3 red.'), [2, 0, 4, 2, 4], [3, 5]),
    tree(t('插入 6。父节点 5 和叔叔 3 都是红色。', 'Insert 6. Its parent 5 and uncle 3 are both red.'), [2, 0, 4, 2, 4, 5], [3, 5, 6]),
    tree(t('3 和 5 涂黑，4 涂红。4 的父节点 2 是黑色，修复结束。', 'Color 3 and 5 black and 4 red. Its parent 2 is black, so we’re done.'), [2, 0, 4, 2, 4, 5], [4, 6]),
    tree(t('插入 7。6 和 7 都是红色，叔叔是黑色空节点。', 'Insert 7. Both 6 and 7 are red. The uncle is a black null node.'), [2, 0, 4, 2, 4, 5, 6], [4, 6, 7]),
    tree(t('对 5 左旋，6 涂黑，5 涂红。现在从根到每个空节点都经过三个黑节点（含空节点）。', 'Rotate left at 5. Color 6 black and 5 red. Every path from the root to a null node now has three black nodes, including the null node.'), [2, 0, 4, 2, 6, 4, 6], [4, 5, 7]),
  ],
  hash: [
    t('查找 15。15 % 7 = 1，两种查法先看到的都是 1。', 'Find 15. Since 15 % 7 = 1, both searches see 1 first.'),
    t('沿着链走到下一个节点，或往右探测一格。两处读到的都是 8。', 'Follow the link or probe one slot to the right. Both give us 8.'),
    t('第三次都找到了 15。它在桶 1 的链上，在另一张表里占下标 3。', 'Both find 15 on the third comparison: in the chain at bucket 1, or at index 3 in the other table.'),
    t('在线性探测表里插入 9。9 % 7 = 2，下标 2 已经存了 8。', 'Insert 9 using linear probing. 9 % 7 = 2, but index 2 already holds 8.'),
    t('下标 3 存了 15，继续往右。', 'Index 3 holds 15. Keep moving right.'),
    t('下标 4 存了 2，还得再看一格。', 'Index 4 holds 2. Try one more slot.'),
    t('下标 5 为空，放入 9。这次插入一共探测了四格。', 'Index 5 is empty. Put 9 here. This insertion took four probes.'),
  ].map(note => tree(note, [])),
}))
const titles = computed(() => ({
  hash: t('查找 15，再插入 9', 'Find 15, then insert 9'),
  avl: t('左右型双旋', 'Left-right double rotation'),
  rb: t('红黑树依次插入 1 到 7', 'Insert 1 through 7 into a red-black tree'),
}))
const building = ref(false)
const board = computed(() => {
  const { buildList, traces } = en.value ? enTraces : zhTraces
  if (props.kind === 'next' && building.value) return buildList
  return props.kind in traces ? traces[props.kind as keyof typeof traces] : null
})
const title = computed(() => board.value?.title ?? titles.value[props.kind as keyof typeof titles.value])
const step = ref(0)
const frames = computed(() => scenes.value[props.kind as keyof typeof scenes.value])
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
      <div v-if="kind === 'next'" class="modes" role="group" :aria-label="t('链表演示', 'Linked list demo')">
        <button type="button" :aria-pressed="!building" @click="selectListMode(false)">{{ t('沿 next 遍历', 'Follow next') }}</button>
        <button type="button" :aria-pressed="building" @click="selectListMode(true)">{{ t('从尾部建链', 'Build from tail') }}</button>
      </div>
      <strong v-else>{{ title }}</strong>
      <span>{{ step + 1 }} / {{ count }}</span>
    </div>
    <LinkedListBoard v-if="kind === 'next'" :building="building" :step="step" />
    <TraceBoard v-else-if="board" :scene="board" :step="step" />
    <svg v-else-if="kind === 'hash'" viewBox="0 0 420 224" role="img" :aria-label="frame.note">
      <text x="14" y="30">{{ t('链地址 · 桶 1', 'Chaining · Bucket 1') }}</text>
      <path d="M159 68H335" />
      <g v-for="(value, i) in [1, 8, 15]" :key="value" :transform="`translate(${159 + 88*i} 68)`">
        <circle r="22" :class="{ active: i === step }" />
        <text class="key" :class="{ lit: i === step }">{{ value }}</text>
        <path v-if="i < 2" d="M55 -5L62 0L55 5" />
      </g>
      <text x="14" y="127">{{ t('线性探测', 'Linear probing') }} · {{ step < 3 ? t('查找 15', 'Find 15') : t('插入 9', 'Insert 9') }}</text>
      <g v-for="(value, i) in ['·', 1, 8, 15, 2, last ? 9 : '·', '·']" :key="i" :transform="`translate(${39 + i*57} 166)`">
        <rect x="-24" y="-22" width="48" height="44" rx="9" :class="{ active: slot === i }" />
        <text class="key" :class="{ lit: slot === i }">{{ value }}</text>
        <text text-anchor="middle" y="45">{{ i }}</text>
      </g>
    </svg>
    <svg v-else :viewBox="kind === 'avl' ? '0 0 420 176' : '0 0 420 284'" role="img" :aria-label="frame.note">
      <path v-for="{ from, to } in frame.edges" :key="`${from.key}-${to.key}`" class="edge" :d="`M${from.x} ${from.y} L${to.x} ${to.y}`" />
      <g v-if="kind === 'rb'" transform="translate(22 214)">
        <circle class="red" r="7" /><text x="14" y="6">r {{ t('红节点', 'Red') }}</text>
        <circle class="black" cy="32" r="7" /><text x="14" y="38">b {{ t('黑节点', 'Black') }}</text>
      </g>
      <g v-for="n in frame.nodes" :key="n.key" class="node" :style="{ transform: `translate(${n.x}px, ${n.y}px)` }">
        <circle r="22" :class="kind === 'avl' ? 'active' : n.red ? 'red' : 'black'" />
        <text class="key lit">{{ n.key }}</text>
      </g>
    </svg>
    <div class="readout">
      <template v-if="board">{{ board.steps[step].action }}</template>
      <template v-else-if="kind === 'rb'">{{ levels }}</template>
      <template v-else-if="kind === 'avl'">{{ t('前序', 'Preorder') }} {{ frame.order }}　·　{{ t('中序', 'Inorder') }} 1 → 2 → 3</template>
      <template v-else>{{ t('探测下标', 'Probed indices') }}　{{ probes.join(' → ') }}</template>
    </div>
    <div class="note" aria-live="polite">{{ board?.steps[step].note ?? frame.note }}</div>
    <input type="range" :aria-label="t('演示步骤', 'Step')" min="0" :max="count - 1" :value="step" @input="jump(($event.target as HTMLInputElement).valueAsNumber)">
    <div class="controls">
      <button type="button" :disabled="!step" @click="jump(step - 1)">{{ t('上一步', 'Previous') }}</button>
      <button type="button" class="play" @click="toggle">{{ playing ? t('暂停', 'Pause') : last ? t('重播', 'Replay') : t('播放', 'Play') }}</button>
      <button type="button" :disabled="last" @click="jump(step + 1)">{{ t('下一步', 'Next') }}</button>
    </div>
    <details v-if="$slots.default" @toggle="stop"><summary>{{ t('对照终端截图', 'Compare with the terminal screenshot') }}</summary><slot /></details>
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
.modes { display: flex; flex-wrap: wrap; padding: 3px; border-radius: 11px; background: var(--vp-c-bg-soft) }
.modes button { flex: auto; font-size: 14px; padding: 0 8px; min-height: 34px; color: var(--vp-c-text-2); white-space: nowrap }
.modes + span { font-size: 13px }
.modes [aria-pressed=true] { background: var(--vp-c-bg); color: var(--ink); box-shadow: 0 1px 4px #132e4326 }
details { padding: 10px 18px; border-top: 1px solid var(--vp-c-divider) }
summary { cursor: pointer; color: var(--vp-c-text-2); font-size: 14px }
@media (prefers-reduced-motion: reduce) { .node, path, circle, rect { transition: none; animation: none } }
</style>
