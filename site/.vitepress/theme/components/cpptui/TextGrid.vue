<script setup lang="ts">
import { computed, ref } from 'vue'
import Lab from './Lab.vue'
import { glyphs } from './grid'

const value = ref('Ae\u0301中')
const bytes = computed(() => Array.from(new TextEncoder().encode(value.value)))
const items = computed(() => glyphs(value.value))
const width = computed(() => items.value.reduce((sum, g) => sum + g.width, 0))
const hex = (n: number) => n.toString(16).toUpperCase().padStart(2, '0')
</script>

<template>
  <Lab title="这一行占几格？" detail="按 CppTUI 的简化规则排字">
    <label>输入文字 <input v-model="value" type="text" maxlength="32" spellcheck="false" /></label>
    <div class="controls">
      <button type="button" @click="value = 'Ae\u0301中'">e 加重音</button>
      <button type="button" @click="value = 'Aé中'">预先合成的 é</button>
      <button type="button" @click="value = '\u0301A中'">重音放最前</button>
    </div>
    <div class="note">UTF-8 · {{ bytes.length }} 字节<br /><samp>{{ bytes.map(hex).join(' ') || '空串' }}</samp></div>
    <div class="note">码点 · {{ Array.from(value).length }} 个<br /><samp>{{ Array.from(value, ch => `U+${hex(ch.codePointAt(0)!).padStart(4, '0')}`).join(' ') || '空串' }}</samp></div>
    <div class="screen" aria-live="polite">
      {{ items.length }} 个 Glyph · {{ width }} 列
      <div class="grid" tabindex="0" aria-label="每个小格一列，长文字可横向滚动">
        <div v-for="(g, i) in items" :key="i" class="glyph" :style="{ flexBasis: g.width * 36 + 'px' }">
          <span>{{ g.text === ' ' ? '␣' : g.text }}</span><div><i v-for="n in g.width" :key="n" /></div>
        </div>
      </div>
    </div>
    <small>下边每段短线是一列。这里不测字体，也没实现完整的 Unicode 字素分段，组合符只认 U+0300 到 U+036F。</small>
  </Lab>
</template>

<style scoped>
input { border: 1px solid var(--vp-c-divider); flex: 1; padding: 6px 10px; font: 18px var(--vp-font-family-mono); border-radius: 6px; }
.grid { display: flex; overflow-x: auto; padding: 8px 0; }
.glyph { flex: none; text-align: center; min-width: 0; }
.glyph span { display: block; white-space: nowrap; background: #233951; border-radius: 4px; font-size: 19px; margin: 1px; overflow: hidden; }
.glyph div { display: flex; }
.glyph i { flex: 1; margin: 4px 2px 0; border-bottom: 3px solid #76e3d8; }
</style>
