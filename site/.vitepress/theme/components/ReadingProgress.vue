<script setup lang="ts">
import { computed, ref, onMounted, onBeforeUnmount } from 'vue'
import { subscribeAfterRouteChange } from '../router-hooks'
import { useThemeComponentConfig, useThemeComponentOverride } from '../theme-runtime'
import type { ReadingProgressVariant } from '../theme-schema'

// 具名主题组件：reading-progress。
// 顶部阅读进度条：滚动时按 scrollTop / (scrollHeight - clientHeight) 算百分比。
// 支持主题通过 theme.json 切换变体（line / segments）或通过 main.js 整组件替换。
const SEGMENT_COUNT = 20

const progress = ref(0)
let raf: number | null = null

const overrideComp = useThemeComponentOverride('reading-progress')
const config = useThemeComponentConfig('reading-progress')
const variant = computed<ReadingProgressVariant>(() => config.value?.variant ?? 'line')
const filledSegments = computed(() => Math.round((progress.value / 100) * SEGMENT_COUNT))

function update() {
  raf = null
  const el = document.documentElement
  const scrollTop = el.scrollTop || document.body.scrollTop
  const scrollHeight = el.scrollHeight - el.clientHeight
  progress.value = scrollHeight > 0 ? Math.min(100, (scrollTop / scrollHeight) * 100) : 0
}

function scheduleUpdate() {
  if (raf !== null) return
  raf = requestAnimationFrame(update)
}

onMounted(() => {
  update()
  window.addEventListener('scroll', scheduleUpdate, { passive: true })
  window.addEventListener('resize', scheduleUpdate, { passive: true })
})

subscribeAfterRouteChange(() => {
  // 路由切换：新页 DOM 立即可测 + 300ms 后（图片/mermaid 撑高）再补一次，防短页/异步内容归零失败
  requestAnimationFrame(update)
  setTimeout(update, 300)
})

onBeforeUnmount(() => {
  if (raf !== null) cancelAnimationFrame(raf)
  window.removeEventListener('scroll', scheduleUpdate)
  window.removeEventListener('resize', scheduleUpdate)
})
</script>

<template>
  <component
    :is="overrideComp"
    v-if="overrideComp"
    class="tp-reading-progress reading-progress"
    :progress="progress"
    :variant="variant"
  />
  <div
    v-else
    class="tp-reading-progress reading-progress"
    :class="`tp-reading-progress--${variant}`"
    aria-hidden="true"
  >
    <div v-if="variant === 'segments'" class="reading-progress__segments">
      <span
        v-for="idx in SEGMENT_COUNT"
        :key="idx"
        class="reading-progress__seg"
        :class="{ 'is-filled': idx <= filledSegments }"
      />
    </div>
    <div v-else class="reading-progress__bar" :style="{ width: progress + '%' }" />
  </div>
</template>

<style scoped>
.reading-progress {
  position: fixed;
  top: 0;
  left: 0;
  right: 0;
  height: 3px;
  z-index: 100;
  pointer-events: none;
  background: transparent;
}

.reading-progress__bar {
  height: 100%;
  background: linear-gradient(90deg, var(--vp-c-brand-1), var(--vp-c-brand-3));
  box-shadow: 0 0 8px var(--tp-reading-progress-glow, rgba(37, 99, 235, 0.35));
  transition: width 0.12s ease-out;
}

.reading-progress__segments {
  display: grid;
  grid-template-columns: repeat(20, 1fr);
  gap: 3px;
  height: 100%;
}

.reading-progress__seg {
  height: 100%;
  background: transparent;
  transition: background-color 0.12s ease-out;
}

.reading-progress__seg.is-filled {
  background: var(--vp-c-brand-1);
}

@media print {
  .reading-progress { display: none; }
}
</style>
