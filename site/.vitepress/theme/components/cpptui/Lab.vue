<script setup lang="ts">
defineProps<{ title: string, detail: string }>()
</script>

<template>
  <section class="tui-lab" :aria-label="title">
    <header><strong>{{ title }}</strong><small>{{ detail }}</small></header>
    <slot />
  </section>
</template>

<style scoped>
.tui-lab {
  margin: 1.5rem 0;
  padding: clamp(12px, 3vw, 20px);
  display: grid;
  grid-template-columns: minmax(0, 1fr);
  gap: 12px;
  border: 1px solid var(--vp-c-divider);
  border-radius: 14px;
  background: var(--vp-c-bg);
  color: var(--vp-c-text-1);
  font: 15px/1.6 var(--vp-font-family-base);
  overflow-wrap: anywhere;
}
header, .tui-lab :deep(.controls) { display: flex; align-items: center; flex-wrap: wrap; gap: 8px; }
header { justify-content: space-between; }
.tui-lab :deep(small) { color: var(--vp-c-text-2); font-size: 13px; }
.tui-lab :deep(.screen) {
  background: #111c2b;
  color: #ecf3fb;
  padding: 12px;
  font-family: var(--vp-font-family-mono);
  font-variant-numeric: tabular-nums;
  border-radius: 9px;
}
.tui-lab :deep(button) {
  border: 1px solid var(--vp-c-divider);
  background: var(--vp-c-bg-soft);
  color: inherit;
  border-radius: 7px;
  padding: 6px 12px;
  min-height: 38px;
  line-height: 1.4;
  font-size: 14px;
  cursor: pointer;
}
.tui-lab :deep(button:disabled) { opacity: .5; cursor: default; }
.tui-lab :deep(button:is(:hover:enabled,[aria-pressed=true],.primary)) {
  background: var(--vp-c-brand-soft);
  color: var(--vp-c-brand-1);
  border-color: currentColor;
}
.tui-lab :deep(:focus-visible) { outline: 2px solid var(--vp-c-brand-1); outline-offset: 3px; }
.tui-lab :deep(.screen :focus-visible), .tui-lab :deep(.screen:focus-visible) { outline-color: #85dfcb; }
.tui-lab :deep(input) { min-width: 0; max-width: 100%; accent-color: var(--vp-c-brand-1); }
.tui-lab :deep(label) { display: flex; gap: 7px; align-items: center; flex-wrap: wrap; }
.tui-lab :deep(.note) { background: var(--vp-c-bg-soft); border-radius: 7px; padding: 8px 12px; font-size: 14px; }
.tui-lab :deep(.pair) { display: grid; grid-template-columns: repeat(auto-fit, minmax(min(100%, 150px), 1fr)); gap: 8px; }
</style>
