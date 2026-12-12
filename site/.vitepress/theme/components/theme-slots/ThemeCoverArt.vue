<script setup lang="ts">
import { computed } from 'vue'
import { useThemeComponentConfig, useThemeComponentOverride, useThemeRuntime } from '../../theme-runtime'

// 具名主题组件：cover-art。
// 默认呈现网格电路插画（色值全走 --weekly-art-* 变量）；
// 外部主题可通过 theme.json 的 components['cover-art'].image 替换亮暗底图，
// 或通过 main.js 的 ctx.override('cover-art', Component) 整个替换实现。
// 期号与标题等站点文案留在调用方插槽中叠加，与插画解耦。
const props = withDefaults(defineProps<{
  issue?: string
  title?: string
}>(), {
  issue: '',
  title: '',
})

const { isDark } = useThemeRuntime()
const overrideComp = useThemeComponentOverride('cover-art')
const config = useThemeComponentConfig('cover-art')
const customImage = computed(() => config.value?.image ?? '')
</script>

<template>
  <component
    :is="overrideComp"
    v-if="overrideComp"
    class="tp-cover-art weekly-art"
    :issue="props.issue"
    :title="props.title"
    :is-dark="isDark"
  >
    <slot name="caption" />
    <slot name="overlay" />
    <slot name="footer" />
  </component>

  <div
    v-else
    class="tp-cover-art weekly-art"
    :class="{ 'tp-cover-art--image': !!customImage }"
    aria-hidden="true"
  >
    <img
      v-if="customImage"
      class="tp-cover-art__image"
      :src="customImage"
      alt=""
    />

    <slot name="caption" />
    <slot name="overlay" />

    <svg v-if="!customImage" class="weekly-art__diagram" viewBox="0 0 420 260" fill="none">
      <g class="weekly-art__paths" stroke="currentColor" stroke-width="1.5">
        <path d="M210 45V85M210 85H108V139M210 85H312V139M108 139V174H52V218M108 174H164V218M312 139V174H256V218M312 174H368V218" />
        <path d="M52 237H368" stroke-dasharray="3 7" opacity=".4" />
      </g>
      <g
        fill="var(--weekly-art-node-fill, #14243a)"
        stroke="var(--weekly-art-node-stroke, #7894b5)"
        stroke-width="1.5"
      >
        <rect x="176" y="18" width="68" height="40" rx="8" />
        <rect x="81" y="115" width="54" height="40" rx="8" />
        <rect x="285" y="115" width="54" height="40" rx="8" />
        <circle cx="52" cy="224" r="7" /><circle cx="164" cy="224" r="7" />
        <circle cx="256" cy="224" r="7" /><circle cx="368" cy="224" r="7" />
      </g>
      <g
        stroke="var(--weekly-art-icon-stroke, #b6c9df)"
        stroke-width="1.8"
        stroke-linecap="round"
        stroke-linejoin="round"
      >
        <path d="m198 32-6 6 6 6m24-12 6 6-6 6m-10-16-5 20" />
        <path d="m101 129-6 6 6 6m14-12 6 6-6 6m190-12-6 6 6 6m14-12 6 6-6 6" />
      </g>
      <circle
        class="weekly-art__spark"
        cx="164"
        cy="224"
        r="7"
        fill="var(--weekly-art-accent, #f4b75d)"
        stroke="var(--weekly-art-accent, #f4b75d)"
      />
    </svg>

    <slot name="footer" />
  </div>
</template>

<style scoped>
.tp-cover-art--image {
  background-image: none;
}

.tp-cover-art__image {
  position: absolute;
  inset: 0;
  width: 100%;
  height: 100%;
  object-fit: cover;
  z-index: 0;
  pointer-events: none;
}
</style>
