<script setup lang="ts">
import { computed } from 'vue'
import { useLabText } from './useLabText'

const { t } = useLabText()
const props = defineProps<{ building: boolean, step: number }>()
// List order, deliberately different from the order of the example addresses.
const nodes = [
  { name: 'a', value: 10, address: '0x120' },
  { name: 'b', value: 20, address: '0x480' },
  { name: 'c', value: 30, address: '0x250' },
]
const linked = computed(() => !props.building || props.step > nodes.length)
const first = computed(() => linked.value ? 0 : nodes.length - props.step)
const current = computed(() => props.building ? first.value : props.step)
const ended = computed(() => !props.building && props.step === nodes.length)
</script>

<template>
  <div class="list-board">
    <div class="stage">
      <div class="head" :class="{ linked }">head = {{ linked ? nodes[0].address : 'nullptr' }}</div>
      <span class="legend" :class="{ ended }">{{ t('地址仅作示意', 'Sample addresses') }}</span>
      <div class="chain">
        <div v-for="(node, i) in nodes" :key="node.name" class="slot">
          <template v-if="i >= first">
            <div class="node" :class="{ active: i === current }">
              <div class="address"><b>{{ node.name }}</b>{{ node.address }}</div>
              <div class="val"><span>val</span>{{ node.value }}</div>
              <div class="next" :class="{ read: !building && i === step - 1 }">
                <span>next</span>{{ nodes[i + 1]?.address ?? 'nullptr' }}
              </div>
            </div>
            <div v-if="i < nodes.length - 1" class="edge" :class="{ following: !building && i === step - 1 }" aria-hidden="true">
              <svg viewBox="0 0 100 32" preserveAspectRatio="none">
                <path d="M100 0 V10 Q100 15 96 15 H4 Q0 15 0 20 V26" />
              </svg>
            </div>
          </template>
          <div v-else class="placeholder">{{ t('尚未创建', 'Not created yet') }}</div>
        </div>
        <div v-if="!building" :key="String(ended)" class="cursor" :class="{ ended }" :style="{ '--index': Math.min(step, nodes.length - 1) }">
          p<span> = {{ nodes[step]?.address ?? 'nullptr' }}</span>
        </div>
      </div>
    </div>
  </div>
</template>

<style scoped>
.list-board {
  container-type: inline-size;
  --blue: #355ca8;
  --green: #06746a;
  --line: #899db4;
  --tint: color-mix(in srgb, var(--blue) 8%, var(--vp-c-bg));
  --highlight: color-mix(in srgb, var(--green) 11%, var(--vp-c-bg));
  background: radial-gradient(var(--vp-c-divider) .8px, transparent 1px) center / 16px 16px;
  font: 600 15px/1.4 var(--vp-font-family-mono);
}
.dark .list-board { --blue: #a4c4ff; --green: #69dfcc; --line: #899bb0 }
.stage { position: relative; margin: 0 4%; padding: 65px 0 72px }
.head, .cursor {
  position: absolute;
  width: 27%;
  text-align: center;
  border-radius: 8px;
  padding: 5px 0;
  white-space: nowrap;
  font-size: 14px;
}
.head { top: 10px; color: var(--blue); background: var(--tint) }
.legend { position: absolute; right: 0; top: 14px; color: var(--vp-c-text-2); font: 13px/22px var(--vp-font-family-base) }
.cursor {
  top: calc(100% + 24px);
  left: calc(var(--index) * 36.5%);
  transition: left .55s ease-in-out, top .55s ease-in-out;
  color: white;
  background: var(--accent);
}
.linked::before, .cursor:not(.ended)::before {
  content: '';
  position: absolute;
  left: calc(50% - 5px);
  top: 100%;
  width: 10px;
  height: 22px;
  background: var(--blue);
  clip-path: polygon(40% 0,60% 0,60% 65%,100% 65%,50% 100%,0 65%,40% 65%);
}
.cursor:not(.ended)::before { top: -22px; transform: rotate(180deg); background: var(--green) }
.chain { position: relative; display: flex; justify-content: space-between }
.slot { position: relative; width: 27%; height: 108px }
.node, .placeholder {
  display: grid;
  height: 100%;
  border: 1px solid var(--line);
  border-radius: 11px;
  background: var(--vp-c-bg);
  overflow: hidden;
}
.placeholder { place-items: center; border-style: dashed; font: 14px var(--vp-font-family-base); color: var(--vp-c-text-2) }
.node {
  grid-template-columns: 38% 62%;
  grid-template-rows: 36px 1fr;
  animation: appear .32s ease-out;
  transition: border-color .28s, box-shadow .28s;
}
.active { border-color: var(--green); box-shadow: 0 0 0 1px var(--green), 0 0 0 5px var(--highlight) }
.address, .val, .next { display: flex; align-items: center; justify-content: center }
.address { grid-column: 1 / -1; justify-content: space-between; padding: 0 12px; color: var(--blue); background: var(--tint) }
.address b { font-size: 18px }
.val, .next { flex-direction: column; gap: 3px }
.val { font-size: 21px }
.next { border-left: 1px solid var(--vp-c-divider); color: var(--blue) }
.node span { font: 14px/18px var(--vp-font-family-mono); color: var(--vp-c-text-2) }
.active .address, .read { color: var(--green); background: var(--highlight) }
.active .val { color: var(--green) }
/* Each gap is 9.5% of the chain, measured here relative to a 27% slot. */
.edge {
  position: absolute;
  left: 100%;
  width: calc(100% * 9.5 / 27 - 6px);
  top: calc(50% + 17px);
  height: 2px;
  color: var(--line);
  background: currentColor;
}
.edge svg { display: none }
.edge::after {
  content: '';
  position: absolute;
  right: -4px;
  top: -4px;
  border: 5px solid transparent;
  border-right: 0;
  border-left: 8px solid currentColor;
}
.following { color: var(--green) }
.following::before {
  content: '';
  position: absolute;
  top: -3px;
  width: 8px;
  height: 8px;
  background: currentColor;
  border-radius: 50%;
  animation: follow .55s ease-in-out forwards;
}
@keyframes appear { from { opacity: 0; transform: translateY(6px) } }
@keyframes follow { from { left: 0 } to { left: calc(100% - 6px); opacity: 0 } }
@container (max-width: 505px) {
  .stage { margin: 0 auto; width: 92%; max-width: 352px; padding-bottom: 18px }
  .head { width: 136px; left: 4px }
  .chain { flex-direction: column; gap: 32px; padding-left: 38px }
  .slot { width: 100%; height: 64px }
  .node { grid-template-columns: 32% 26% 42%; grid-template-rows: 100% }
  .address { grid-column: auto; flex-direction: column; justify-content: center; padding: 0; font-size: 14px }
  .cursor { left: 0; top: calc(16px + var(--index) * 96px); width: 24px }
  .cursor:not(.ended)::before { transform: rotate(-90deg); top: 9px; left: 25px; height: 13px }
  .cursor:not(.ended) span { display: none }
  .legend.ended { display: none }
  .cursor.ended { top: -55px; left: auto; right: 0; width: 104px }
  .edge { top: 100%; left: 16%; width: 63%; height: 32px; background: none }
  .edge svg { display: block; width: 100%; height: 100%; overflow: visible }
  .edge path { fill: none; stroke: currentColor; stroke-width: 2; vector-effect: non-scaling-stroke }
  .edge::after { top: 22px; right: auto; left: -4px; transform: rotate(90deg) }
  .following::before { display: none }
}
@media (prefers-reduced-motion: reduce) {
  .cursor, .node { transition: none; animation: none }
  .following::before { display: none }
}
</style>
