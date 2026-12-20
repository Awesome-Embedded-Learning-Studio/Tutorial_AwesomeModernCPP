<script setup lang="ts">
import { computed } from 'vue'
import { capacity, type Policy, type advance, type emptyQueue } from './logging-model'

const props = defineProps<{
  queue: ReturnType<typeof emptyQueue>
  batch: ReturnType<typeof advance>
  policy: Policy
}>()

// One coordinate per slot. Move the old batch out, then slide in the new one.
const blocks = computed(() => {
  const { before, taken, dropped } = props.batch
  const pending = props.queue.pending
  const afterRead = before.length - taken.length
  const displaced = props.policy === 'overrun_oldest' ? dropped.length : 0
  const shift = (n: number) => `translateX(${100 * n}%)`
  return [...new Set([...before, ...pending])].map(id => {
    const old = before.indexOf(id)
    const end = pending.indexOf(id)
    const written = taken.includes(id)
    const lost = end < 0 && !written
    // New arrivals start just outside the right edge, one slot apart.
    const mid = old < 0 ? capacity + end + displaced - afterRead : old - taken.length
    return {
      id, written, lost, fresh: old < 0,
      style: {
        '--start': shift(old < 0 ? mid : old), '--mid': shift(mid),
        '--end': shift(end < 0 ? mid - displaced : end),
      },
    }
  })
})
</script>

<template>
  <div class="queue-view">
    <div class="lane">
      <div class="ends"><span>← 后台写出</span><span>队列 {{ queue.pending.length }} / {{ capacity }}</span><span>生产入队 ←</span></div>
      <div class="track" :style="{ '--size': capacity }">
        <div v-for="i in capacity" :key="i" class="cell" aria-hidden="true"><span /></div>
        <div :key="queue.tick" class="motion" :class="{ immediate: !batch.taken.length }" aria-hidden="true">
          <div v-for="block in blocks" :key="block.id" class="block" :style="block.style"
            :class="{ written: block.written, lost: block.lost, fresh: block.fresh }">
            <span>{{ block.id }}</span>
          </div>
        </div>
      </div>
      <div class="events" aria-live="polite">
        <span class="sr-only">队列中的消息：{{ queue.pending.join('、') || '无' }}。</span>
        <span v-if="!queue.tick">每个方块代表一条消息，数字是消息序号。</span>
        <template v-else>
          <span class="outcome">本轮写出 <b v-for="n in batch.taken" :key="n">{{ n }}</b><span v-if="!batch.taken.length">0 条</span></span>
          <span v-if="queue.waiting" class="outcome blocked">队外等空位 <b>{{ queue.waiting }}</b></span>
          <span v-if="batch.dropped.length" class="outcome rejected" :key="queue.tick">
            {{ policy === 'discard_new' ? '丢弃新消息' : '覆盖旧消息' }}
            <b v-for="n in batch.dropped" :key="n">{{ n }}</b>
          </span>
        </template>
      </div>
    </div>
    <div class="summary">第 {{ queue.tick }} 轮 · 已写 {{ queue.written }} · 丢弃 {{ queue.lost }}</div>
  </div>
</template>

<style scoped>
.queue-view { margin: 6px 0 16px; font-variant-numeric: tabular-nums }
.lane { max-width: 480px; margin: auto }
.ends, .events, .outcome { display: flex; align-items: center; justify-content: space-between; gap: 4px }
.ends, .events { color: var(--vp-c-text-2); font-size: 13px }
.ends { padding: 0 3px; font-weight: 600 }
.track { display: flex; position: relative; overflow: hidden; margin: 10px 0; border-radius: 10px }
.motion { position: absolute; inset: 0; --drain: 470ms }
.immediate { --drain: 0ms }
.cell, .block { width: calc(100% / var(--size)); aspect-ratio: 1; padding: 0.55%; box-sizing: border-box }
.cell span, .block span { display: grid; place-items: center; height: 100%; border-radius: 18% }
.cell span { background: var(--vp-c-bg-soft); border: 1px dashed var(--vp-c-divider) }
.block { position: absolute; top: 0; left: 0; font: 650 clamp(15px, 3vw, 20px) var(--vp-font-family-mono);
  transform: var(--end); animation: drain var(--drain) ease-in-out, enqueue 670ms cubic-bezier(.25,.65,.24,1) var(--drain) forwards }
.block span { color: white; background: var(--teal); box-shadow: inset 0 -3px #0002 }
.written span { background: #3066ad }
.lost span { animation: discard 250ms var(--drain) forwards }
.fresh span { animation: arrive 700ms var(--drain) backwards }
.events { flex-wrap: wrap; min-height: 32px; gap: 7px; padding: 0 3px }
.outcome { flex-wrap: wrap }
.outcome b { display: grid; place-items: center; min-width: 25px; height: 25px; padding: 0 3px; border-radius: 6px; background: #3066ad; color: white; font: 600 13px var(--vp-font-family-mono) }
.blocked b { background: #955600 }
.rejected b { background: #b43d43; animation: rejected 400ms ease-out }
.summary { text-align: center; margin-top: 12px; background: var(--vp-c-bg-soft); border-radius: 8px; padding: 8px 4px }
.sr-only { position: absolute; width: 1px; height: 1px; overflow: hidden; clip-path: inset(50%) }
@keyframes drain { from { transform: var(--start) } to { transform: var(--mid) } }
@keyframes enqueue { from { transform: var(--mid) } to { transform: var(--end) } }
@keyframes discard { to { background: #b43d43; transform: scale(.8) } }
@keyframes arrive { from { background: #387e66 } }
@keyframes rejected { from { opacity: 0; transform: translateY(-10px) } }
@media (max-width: 540px) { .events { min-height: 58px; align-content: center } }
@media (prefers-reduced-motion: reduce) { .queue-view * { animation: none } }
</style>
