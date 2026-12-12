<script setup lang="ts">
import { computed } from 'vue'
import { useThemeComponentConfig, useThemeComponentOverride } from '../../theme-runtime'
import type { ProgressSegmentsVariant } from '../../theme-schema'

export interface ProgressSegmentItem {
  key?: string
  status: 'todo' | 'done' | 'skipped'
}

// 具名主题组件：progress-segments。
// 首页周练卡默认使用 segments（细线段），周练封面页默认使用 bar（连续填充条）；
// 当主题在 theme.json 里声明 components['progress-segments'].variant 时，
// 该变体（segments / bar / slots）统一作用于全站所有使用处。
const props = withDefaults(defineProps<{
  items: ProgressSegmentItem[]
  defaultVariant?: 'segments' | 'bar'
}>(), {
  defaultVariant: 'segments',
})

const overrideComp = useThemeComponentOverride('progress-segments')
const config = useThemeComponentConfig('progress-segments')

const variant = computed<ProgressSegmentsVariant>(() => config.value?.variant ?? props.defaultVariant)
const doneCount = computed(() => props.items.filter(item => item.status === 'done').length)
const percent = computed(() => (props.items.length ? (doneCount.value / props.items.length) * 100 : 0))
</script>

<template>
  <component
    :is="overrideComp"
    v-if="overrideComp"
    class="tp-progress-segments"
    :class="`tp-progress-segments--${variant}`"
    :items="props.items"
    :variant="variant"
    :percent="percent"
  />

  <span
    v-else-if="variant === 'bar'"
    class="tp-progress-segments tp-progress-segments--bar weekly-progress-track"
    aria-hidden="true"
  >
    <i :style="{ width: `${percent}%` }" />
  </span>

  <span
    v-else-if="variant === 'slots'"
    class="tp-progress-segments tp-progress-segments--slots"
    aria-hidden="true"
  >
    <i
      v-for="(item, idx) in props.items"
      :key="item.key ?? idx"
      :class="{ 'is-done': item.status === 'done', 'is-skipped': item.status === 'skipped' }"
    />
  </span>

  <span
    v-else
    class="tp-progress-segments tp-progress-segments--segments weekly-widget__segments"
    aria-hidden="true"
  >
    <i
      v-for="(item, idx) in props.items"
      :key="item.key ?? idx"
      :class="{ 'is-done': item.status === 'done', 'is-skipped': item.status === 'skipped' }"
    />
  </span>
</template>

<style scoped>
.tp-progress-segments--slots {
  display: inline-flex;
  align-items: center;
  gap: 3px;
}

.tp-progress-segments--slots i {
  display: inline-block;
  width: 12px;
  height: 12px;
  border: var(--tp-border-width, 1px) solid var(--vp-c-border);
  border-radius: 2px;
  background: var(--vp-c-bg-soft);
}

.tp-progress-segments--slots i.is-done {
  background: var(--tp-success, var(--weekly-success));
  border-color: var(--tp-success, var(--weekly-success));
}

.tp-progress-segments--slots i.is-skipped {
  background: var(--vp-c-text-3);
  border-color: var(--vp-c-text-3);
}
</style>
