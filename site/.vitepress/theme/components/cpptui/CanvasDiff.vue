<script setup lang="ts">
import { computed, ref } from 'vue'
import { useLabText } from '../useLabText'
import Lab from './Lab.vue'
import { changes, clock, put } from './grid'

const { t } = useLabText()
const presets = computed(() => [
  { label: t('不变', 'Unchanged'), text: '时', ink: 36 },
  { label: t('换字', 'Change character'), text: '闹', ink: 36 },
  { label: t('仅换色', 'Change color only'), text: '时', ink: 31 },
  { label: t('换窄字', 'Use a narrow character'), text: 'A', ink: 0 },
])
const edit = ref('闹')
const x = ref(0)
const ink = ref(36)
const textOnly = ref(false)
const next = computed(() => put(clock, x.value, edit.value, ink.value))
const result = computed(() => changes(next.value, textOnly.value))
const rows = computed(() => [clock, next.value, result.value.screen])
const names = computed(() => [t('上一帧', 'Previous'), t('想画的', 'Target'), t('实际发出后', 'Result')])
const summary = computed(() => {
  const { bytes, writes } = result.value
  const columns = writes.length === 1 ? 'column' : 'columns'
  return t(
    `生成 ${bytes} 字节 · ${writes.length ? `写第 ${writes.join('、')} 列` : '没有输出'}`,
    `Generated ${bytes} bytes · ${writes.length ? `Write to ${columns} ${writes.join(', ')}` : 'No output'}`,
  )
})
</script>

<template>
  <Lab :title="t('给四格画布改一笔', 'Make one edit on a four-cell canvas')" :detail="t('模拟 Renderer · 列号从 0 开始', 'Renderer simulation · Columns start at 0')">
    <div class="controls">
      <button v-for="preset in presets" :key="preset.label" type="button" :aria-pressed="x === 0 && edit === preset.text && ink === preset.ink"
        @click="x = 0; edit = preset.text; ink = preset.ink">{{ preset.label }}</button>
    </div>
    <div class="controls">
      <label>{{ t('从第', 'Write at column') }} <select v-model.number="x"><option v-for="n in 4" :key="n">{{ n - 1 }}</option></select> {{ t('列写入', '') }}</label>
      <input v-model="edit" maxlength="12" :aria-label="t('写入的文字', 'Text to write')" />
      <label>{{ t('颜色', 'Color') }} <select v-model.number="ink"><option value="0">0 {{ t('默认', 'Default') }}</option><option value="36">36 {{ t('青', 'Cyan') }}</option><option value="31">31 {{ t('红', 'Red') }}</option></select></label>
    </div>
    <div class="screen">
      <div v-for="(row, i) in rows" :key="i" class="frame">
        <span>{{ names[i] }}</span>
        <div v-for="(cell, j) in row" :key="j" :class="{ written: i === 1 && result.writes.includes(j), red: cell.ink === 31, plain: cell.ink === 0 }">
          {{ cell.width === 0 ? '↤' : cell.text === ' ' ? '␣' : cell.text }}
          <small>{{ cell.ink }}</small>
        </div>
      </div>
    </div>
    <small>{{ t('↤ 是前一格宽字的后半，␣ 是空格，数字是颜色。黄框里的格子会生成输出。放不下的宽字不写入。', '↤ marks the second half of a wide character, ␣ marks a space, and the numbers are color codes. Cells outlined in yellow generate output. Wide characters that don’t fit are skipped.') }}</small>
    <label><input v-model="textOnly" type="checkbox" />{{ t('故意只比较文字，忽略颜色和宽度', 'Compare text only, ignoring color and width') }}</label>
    <div class="note" aria-live="polite">
      {{ summary }}
      <div v-if="result.output"><samp>{{ result.output.replaceAll('\x1b', 'ESC').replaceAll(' ', '␣') }}</samp></div>
    </div>
    <small>{{ t('每次从青色的「时钟」重新试。下排按本画布的擦除规则模拟写入，不同终端处理半个宽字的做法可能不同。', 'Each trial starts with 时钟 in cyan. The bottom row simulates the write using this canvas’s erase rules. Terminals may handle overwriting half a wide character differently.') }}</small>
  </Lab>
</template>

<style scoped>
select, input:not([type]) { padding: 4px 8px; border: 1px solid var(--vp-c-divider); border-radius: 6px; background: var(--vp-c-bg); color: inherit; }
input:not([type]) { width: 6em; }
.frame { display: grid; grid-template-columns: 5.5em repeat(4, minmax(0, 1fr)); gap: 4px; align-items: center; font-size: 13px; }
.frame + .frame { margin-top: 8px; }
.frame div { text-align: center; font-size: 19px; color: #76e3d8; border: 2px solid transparent; border-radius: 6px; background: #233951; }
.frame .written { border-color: #ffd77c; }
.frame .plain { color: #eef3fa; }
.frame .red { color: #ff9d99; }
.frame div small { display: block; font-size: 12px; color: #bfcede; }
</style>
