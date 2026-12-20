<script setup lang="ts">
import { computed } from 'vue'
import type { Scene } from './structure-traces'

const props = defineProps<{ scene: Scene, step: number }>()
const rows = computed(() => props.scene.steps[props.step].rows)
// Use one transition group across rows so a value can move between containers.
const tiles = computed(() => rows.value.flatMap((row, r) => row.cells.map((cell, i) => ({
  ...cell, r, i, columns: row.cells.length,
}))))
</script>

<template>
  <div class="board" :style="{ height: `${rows.length * 92 + 12}px` }">
    <div v-for="(row, r) in rows" :key="r" class="lane">
      <div class="label">{{ row.label }}</div>
      <div v-if="row.meter != null" class="meter"><div :style="{ width: row.meter + '%' }" /></div>
      <div v-else-if="row.indexed" class="indices">
        <small v-for="(_, i) in row.cells" :key="i">{{ i }}</small>
      </div>
    </div>
    <TransitionGroup name="tile">
      <div v-for="cell in tiles" :key="cell.id" class="tile" :class="{ focus: cell.focus, empty: !cell.text }"
        :style="{ top: `${cell.r * 92 + 35}px`, left: `${100 * cell.i / cell.columns}%`, width: `${100 / cell.columns}%` }">
        <div>{{ cell.text || '·' }}</div>
      </div>
    </TransitionGroup>
  </div>
</template>

<style scoped>
.board { position: relative; margin: 0 14px; font-size: 14px; line-height: 1.45 }
.lane { height: 92px; position: relative }
.indices { position: absolute; top: 74px; width: 100%; display: flex; text-align: center }
.indices small { flex: 1 }
.label { color: var(--vp-c-text-2); padding: 6px 2px 0; font-weight: 550 }
.tile { position: absolute; text-align: center; padding: 0 2px; box-sizing: border-box }
.tile div { display: grid; place-items: center; height: 36px; font: 600 16px var(--vp-font-family-mono); border-radius: 8px; background: var(--vp-c-bg-soft); border: 1px solid var(--vp-c-divider); transition: background .28s, color .28s }
.tile.focus div { color: white; background: var(--accent); border-color: transparent }
.tile.empty:not(.focus) div { border-style: dashed; background: transparent; color: var(--vp-c-text-2) }
small { color: var(--vp-c-text-2); font: 12px var(--vp-font-family-mono) }
.tile-move { transition: transform .45s ease-in-out }
.tile-leave-active { display: none }
.tile-enter-active { transition: opacity .3s, transform .3s }
.tile-enter-from { opacity: 0; transform: translateY(-8px) }
.meter { margin-top: 12px; height: 24px; background: var(--vp-c-bg-soft); border-radius: 6px; overflow: hidden }
.meter div { height: 100%; background: var(--accent); transition: width .48s }
.lane:nth-child(2) .meter div { background: #5675c1 }
@media (prefers-reduced-motion: reduce) { .board * { transition: none } }
</style>
