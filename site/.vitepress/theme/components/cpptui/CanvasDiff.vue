<script setup lang="ts">
import { computed, ref } from 'vue'
import Lab from './Lab.vue'
import { changes, clock, put } from './grid'

const presets = [
  { label: '不变', text: '时', ink: 36 },
  { label: '换字', text: '闹', ink: 36 },
  { label: '仅换色', text: '时', ink: 31 },
  { label: '换窄字', text: 'A', ink: 0 },
]
const edit = ref('闹')
const x = ref(0)
const ink = ref(36)
const textOnly = ref(false)
const next = computed(() => put(clock, x.value, edit.value, ink.value))
const result = computed(() => changes(next.value, textOnly.value))
const rows = computed(() => [clock, next.value, result.value.screen])
const names = ['上一帧', '想画的', '实际发出后']
</script>

<template>
  <Lab title="给四格画布改一笔" detail="模拟 Renderer · 列号从 0 开始">
    <div class="controls">
      <button v-for="preset in presets" :key="preset.label" type="button" :aria-pressed="x === 0 && edit === preset.text && ink === preset.ink"
        @click="x = 0; edit = preset.text; ink = preset.ink">{{ preset.label }}</button>
    </div>
    <div class="controls">
      <label>从第 <select v-model.number="x"><option v-for="n in 4" :key="n">{{ n - 1 }}</option></select> 列写入</label>
      <input v-model="edit" maxlength="12" aria-label="写入的文字" />
      <label>颜色 <select v-model.number="ink"><option value="0">0 默认</option><option value="36">36 青</option><option value="31">31 红</option></select></label>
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
    <small>↤ 是前一格宽字的后半，␣ 是空格，数字是颜色。黄框里的格子会生成输出。放不下的宽字不写入。</small>
    <label><input v-model="textOnly" type="checkbox" />故意只比较文字，忽略颜色和宽度</label>
    <div class="note" aria-live="polite">
      生成 {{ result.bytes }} 字节 · {{ result.writes.length ? `写第 ${result.writes.join('、')} 列` : '没有输出' }}
      <div v-if="result.output"><samp>{{ result.output.replaceAll('\x1b', 'ESC').replaceAll(' ', '␣') }}</samp></div>
    </div>
    <small>每次从青色的「时钟」重新试。下排按本画布的擦除规则模拟写入，不同终端处理半个宽字的做法可能不同。</small>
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
