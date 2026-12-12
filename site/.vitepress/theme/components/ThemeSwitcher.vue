<script setup lang="ts">
import { useThemeRuntime } from '../theme-runtime'

// 主题切换器：多个布局插槽实例共享 theme-runtime 的模块级响应式状态。
// 当前仅内置 TAMCPP 默认主题（长度 <= 1）时不渲染，避免在顶栏占无意义的单一选项位；
// 后续接入浏览器导入或多主题注册后自动显示。
const { themes, activeThemeId, setActiveTheme } = useThemeRuntime()

function onSelect(event: Event) {
  const id = (event.target as HTMLSelectElement).value
  setActiveTheme(id)
}
</script>

<template>
  <div v-if="themes.length > 1" class="theme-switcher" role="group" aria-label="站点主题">
    <select
      class="theme-switcher__select"
      :value="activeThemeId"
      aria-label="切换站点主题"
      @change="onSelect"
    >
      <option v-for="pack in themes" :key="pack.manifest.id" :value="pack.manifest.id">
        {{ pack.manifest.name }}
      </option>
    </select>
  </div>
</template>

<style scoped>
.theme-switcher {
  display: inline-flex;
  align-items: center;
  margin: 0 6px;
}

.theme-switcher__select {
  height: 28px;
  padding: 0 10px;
  border: var(--tp-border-width, 1px) solid var(--vp-c-divider);
  border-radius: 14px;
  background: var(--vp-c-bg-soft);
  color: var(--vp-c-text-2);
  font-size: 12px;
  font-weight: 600;
  cursor: pointer;
  transition: border-color 0.2s ease, color 0.2s ease;
}

.theme-switcher__select:hover,
.theme-switcher__select:focus-visible {
  border-color: var(--vp-c-brand-1);
  color: var(--vp-c-brand-1);
  outline: none;
}
</style>
