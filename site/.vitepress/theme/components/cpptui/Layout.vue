<script setup lang="ts">
import { computed, ref } from 'vue'
import Lab from './Lab.vue'

const labels = ['加一', '加十', '清零']
const columns = ref(53)
const middle = ref(2)
const usable = computed(() => columns.value - 4)
const rows = computed(() => {
  const parts = [1, middle.value, 1]
  const total = middle.value + 2
  const floor = (weight: number) => Math.floor(usable.value * weight / total)
  const borders = [0, floor(1), floor(1 + middle.value), usable.value]
  return [parts.map(floor), parts.map((_, i) => borders[i + 1] - borders[i])]
})
function remaining(widths: number[]) {
  return usable.value - widths.reduce((sum, n) => sum + n, 0)
}
function reset() {
  columns.value = 53
  middle.value = 2
}
</script>

<template>
  <Lab title="多出来的一列去哪了？" detail="TinyCounter · 按格分栏">
    <label>窗口 {{ columns }} 列 <input v-model.number="columns" type="range" min="24" max="80" /></label>
    <label>权重 1 : {{ middle }} : 1 <input v-model.number="middle" type="range" min="1" max="5" /></label>
    <div class="controls">
      <button v-for="n in [51, 52, 53, 54]" :key="n" type="button" :aria-pressed="columns === n" @click="columns = n">{{ n }} 列</button>
      <button type="button" @click="reset">重置</button>
    </div>
    <div class="screen" aria-live="polite">
      <div v-for="(widths, i) in rows" :key="i" class="example">
        <div>{{ i ? '先求分界，再相减' : '各算各的' }} · 剩下 {{ remaining(widths) }} 列</div>
        <div class="strip" :style="{ gridTemplateColumns: `repeat(${columns}, 1fr)` }">
          <template v-for="(width, j) in widths" :key="j"><i /><b :style="{ gridColumn: `span ${width}` }" /></template>
          <mark v-if="remaining(widths)" :style="{ gridColumn: `span ${remaining(widths)}` }" />
          <i />
        </div>
        <div>{{ widths.map((w, j) => `${labels[j]} ${w}`).join('　') }}</div>
      </div>
    </div>
    <small>灰色是左右边距和两个间隔，橙色是未分配的列。条带只标出按钮占地，文字能不能放下另算。正文用 1 : 2 : 1。</small>
  </Lab>
</template>

<style scoped>
label input { flex: 1; }
.screen { font-size: 13px; }
.example + .example { margin-top: 16px; }
.strip { display: grid; height: 32px; margin: 6px 0; }
.strip i { background: #526275; }
.strip b { background: #7ccfc2; }
.strip b:nth-of-type(2) { background: #99bbfd; }
.strip mark { background: #ffb768; }
</style>
