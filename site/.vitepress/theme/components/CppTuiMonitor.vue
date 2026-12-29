<script setup lang="ts">
import { computed, onBeforeUnmount, onMounted, ref } from 'vue'

const labels = ['电流 mA', '电压 mV', '功率 mW', '温度 C']
const spans = [4, 8, 12, 24]
const sizes = [[88, 26], [68, 15], [30, 8], [29, 8]]
const channel = ref(0)
const spanIndex = ref(2)
const columns = ref(88)
const rows = ref(26)
const count = ref(241)
const playing = ref(false)
const root = ref<HTMLElement | null>(null)

const seconds = computed(() => spans[spanIndex.value])
const wide = computed(() => columns.value >= 68 && rows.value >= 15)
const fits = computed(() => columns.value >= 30 && rows.value >= 8)
const width = computed(() => (columns.value - (wide.value ? 24 : 0)) * 2)
const height = computed(() => (rows.value - (wide.value ? 5 : 2)) * 4)

// 复用文章里的模拟公式。编号是已收到的笔数，第一笔调用 sin 时用的是 0。
const series = computed(() => {
  const n = seconds.value * 10 + 1
  const start = count.value - n
  return labels.map((_, i) => {
    const values = Array.from({ length: n }, (_, j) =>
      45 + Math.trunc(34 * Math.sin((start + j) * (0.11 + 0.03 * i))))
    const thin = Array.from({ length: 18 }, (_, k) => values[Math.floor(k * (n - 1) / 17)])
    return {
      values,
      bars: thin.map(value => 1 + Math.floor(value * 7 / 100)),
      thinPeak: Math.max(...thin),
    }
  })
})
const current = computed(() => series.value[channel.value])
const stats = computed(() => {
  const values = current.value.values
  return {
    latest: values[values.length - 1],
    mean: (values.reduce((sum, v) => sum + v, 0) / values.length).toFixed(1),
    peak: Math.max(...values),
  }
})

// 以 SVG 画终端里的点，避免依赖读者的盲文字体。负数的半整数也向远离零的方向取整。
function round(delta: number) {
  return Math.sign(delta) * Math.round(Math.abs(delta))
}

const plot = computed(() => {
  const values = current.value.values
  const paths: string[] = []
  function dot(x: number, y: number) {
    paths.push(`M${x} ${y}h.92v.92h-.92Z`)
  }
  let px = 0, py = 0
  values.forEach((value, i) => {
    const x = Math.floor(i * (width.value - 1) / (values.length - 1))
    const y = Math.floor((100 - value) * (height.value - 1) / 100)
    if (i) {
      const dx = x - px, dy = y - py
      const steps = Math.max(Math.abs(dx), Math.abs(dy))
      for (let k = 1; k < steps; k++) {
        dot(px + round(dx * k / steps), py + round(dy * k / steps))
      }
    }
    dot(x, y)
    px = x
    py = y
  })
  return paths.join('')
})

let timer: number | undefined
let observer: IntersectionObserver | undefined
function pause() {
  if (timer !== undefined) window.clearInterval(timer)
  timer = undefined
  playing.value = false
}
function toggle() {
  if (playing.value) return pause()
  playing.value = true
  timer = window.setInterval(() => { count.value++ }, 100)
}
function reset() {
  pause()
  count.value = 241
  channel.value = 0
  spanIndex.value = 2
  columns.value = 88
  rows.value = 26
}
function onKey(event: KeyboardEvent) {
  if (event.altKey || event.metaKey || event.ctrlKey) return
  switch (event.key) {
    case 'ArrowUp': channel.value = (channel.value + 3) % 4; break
    case 'ArrowDown': channel.value = (channel.value + 1) % 4; break
    case 'ArrowLeft': spanIndex.value = (spanIndex.value + 3) % 4; break
    case 'ArrowRight': spanIndex.value = (spanIndex.value + 1) % 4; break
    case ' ': if (!event.repeat) toggle(); break
    default: return
  }
  event.preventDefault()
}
function onVisibility() {
  if (document.hidden) pause()
}
onMounted(() => {
  document.addEventListener('visibilitychange', onVisibility)
  if (root.value && 'IntersectionObserver' in window) {
    observer = new IntersectionObserver(([entry]) => {
      if (!entry.isIntersecting) pause()
    })
    observer.observe(root.value)
  }
})
onBeforeUnmount(() => {
  pause()
  observer?.disconnect()
  document.removeEventListener('visibilitychange', onVisibility)
})
</script>

<template>
  <section ref="root" class="monitor" aria-label="TinyMonitor 交互演示">
    <header>
      <strong>TinyMonitor · 模拟采样</strong>
      <div class="actions">
        <button type="button" class="primary" @click="toggle">{{ playing ? '暂停采样' : '继续采样' }}</button>
        <button type="button" @click="reset">回到 #241</button>
      </div>
    </header>
    <div class="choices" role="group" aria-label="通道">
      <button v-for="(label, i) in labels" :key="label" type="button"
        :aria-pressed="channel === i" @click="channel = i">{{ label }}</button>
    </div>
    <div class="choices" role="group" aria-label="时间窗">
      <button v-for="(time, i) in spans" :key="time" type="button"
        :aria-pressed="spanIndex === i" @click="spanIndex = i">{{ time }} 秒</button>
    </div>

    <div class="screen" :class="{ wide }" :style="{ width: `${Math.min(100, columns / 88 * 100)}%` }"
      tabindex="0" role="group" aria-label="模拟终端，使用上下键换通道，左右键换时间窗，空格暂停或继续"
      aria-keyshortcuts="ArrowUp ArrowDown ArrowLeft ArrowRight Space" @keydown.self="onKey">
      <template v-if="fits">
        <div class="readout" :aria-live="playing ? 'off' : 'polite'">
          <strong>{{ labels[channel] }} {{ stats.latest }}</strong>
          <span>{{ seconds }}s</span>
          <span v-if="wide">#{{ count }}</span>
          <span>{{ playing ? (wide ? '模拟采样' : '模拟') : '暂停' }}</span>
        </div>
        <div class="chart-area">
          <svg class="wave" :viewBox="`0 0 ${width} ${height}`" preserveAspectRatio="none"
            :style="{ height: `${Math.max(76, height * 2)}px` }" role="img"
            :aria-label="`${labels[channel]}最近 ${seconds} 秒的曲线，纵轴范围 0 到 100`">
            <path :d="plot" fill="currentColor" />
          </svg>
          <div v-if="wide" class="thumbnails" aria-hidden="true">
            <div v-for="(item, i) in series" :key="labels[i]" :class="{ selected: i === channel }">
              <span>{{ i === channel ? '› ' : '' }}{{ labels[i] }}</span>
              <svg viewBox="0 0 18 8" preserveAspectRatio="none">
                <rect v-for="(value, j) in item.bars" :key="j" :x="j" :y="8 - value"
                  width="0.95" :height="value" fill="currentColor" />
              </svg>
            </div>
          </div>
        </div>
        <div v-if="wide" class="summary">均值 {{ stats.mean }}　峰值 {{ stats.peak }}</div>
        <div class="hint">↑↓ 通道　←→ 时窗　空格暂停或继续</div>
      </template>
      <div v-else class="too-small">Q 退出　请放大到 30x8</div>
    </div>

    <div class="explain" :aria-live="playing ? 'off' : 'polite'">
      <template v-if="wide">
        主图用 {{ current.values.length }} 个样本，峰值 {{ stats.peak }}。右侧只取 18 个，取到的最大值是 {{ current.thinPeak }}。
      </template>
      <template v-else-if="fits">窄版给主图留了 {{ width }} × {{ height }} 个点。回到 88 × 26，看看采样编号还在不在。</template>
      <template v-else>放不下曲线了。试试换通道，再把窗口调回 88 × 26。</template>
    </div>
    <div class="sliders">
      <label>宽 {{ columns }} 列<input v-model.number="columns" type="range" min="24" max="96" /></label>
      <label>高 {{ rows }} 行<input v-model.number="rows" type="range" min="7" max="30" /></label>
    </div>
    <div class="choices" role="group" aria-label="模拟终端尺寸">
      <button v-for="[w, h] in sizes" :key="w" type="button" :aria-pressed="columns === w && rows === h"
        @click="columns = w; rows = h">{{ w }} × {{ h }}</button>
    </div>
    <div class="note">网页简化演示，初始和离开画面时暂停。滑块调节模拟行列数，图案用 SVG 绘制。选中模拟终端后可用方向键和空格，Q 退出只在终端程序里生效。</div>
  </section>
</template>

<style scoped>
.monitor {
  --trace: #087067;
  margin: 1.5rem 0;
  padding: clamp(10px, 3vw, 18px);
  border: 1px solid var(--vp-c-divider);
  border-radius: 14px;
  color: var(--vp-c-text-1);
  font-size: 14px;
  line-height: 1.5;
  font-variant-numeric: tabular-nums;
  container-type: inline-size;
}
.dark .monitor { --trace: #62dfc8; }
header, .actions, .readout { display: flex; align-items: center; flex-wrap: wrap; gap: 6px 12px; }
header { justify-content: space-between; margin-bottom: 12px; }
.choices, .sliders { display: grid; grid-template-columns: repeat(4, minmax(0, 1fr)); gap: 6px; margin: 6px 0; }
button {
  min-height: 40px;
  border: 1px solid transparent;
  border-radius: 8px;
  padding: 4px;
  color: var(--vp-c-text-1);
  background: var(--vp-c-default-soft);
  cursor: pointer;
}
.actions button { padding-inline: 12px; }
button:hover, button[aria-pressed="true"], .primary {
  color: var(--vp-c-brand-1);
  background: var(--vp-c-brand-soft);
  border-color: currentColor;
}
button[aria-pressed="true"], .primary { font-weight: 600; }
button:focus-visible, input:focus-visible, .screen:focus-visible { outline: 2px solid var(--vp-c-brand-1); outline-offset: 2px; }
.screen {
  min-width: min(100%, 17rem);
  margin: 14px auto 8px;
  padding: 12px;
  box-sizing: border-box;
  border: 1px solid var(--vp-c-divider);
  border-radius: 10px;
  background: var(--vp-c-bg-soft);
  font-family: var(--vp-font-family-mono);
}
.wide { min-width: min(100%, 26rem); }
.chart-area { margin: 8px 0; }
.wide .chart-area { display: grid; align-items: center; grid-template-columns: minmax(0, 1fr) max(74px, 24%); gap: 12px; }
.wave, .thumbnails svg { display: block; width: 100%; color: var(--trace); }
.wave { border-block: 1px dashed var(--vp-c-divider); }
.thumbnails { display: grid; gap: 4px; font-size: 12px; color: var(--vp-c-text-2); }
.thumbnails svg { height: 14px; }
.selected { color: var(--trace); font-weight: bold; }
.summary { margin: 6px 0; }
.hint, .note { font-size: 13px; color: var(--vp-c-text-2); }
.too-small { padding: 24px 0; text-align: center; }
.explain { min-height: 3em; }
.sliders { grid-template-columns: 1fr 1fr; gap: 14px; }
label { display: grid; min-width: 0; }
input { width: 100%; min-width: 0; min-height: 32px; accent-color: var(--vp-c-brand-1); }
.note { margin-top: 12px; }
@container (max-width: 360px) {
  .choices { grid-template-columns: repeat(2, minmax(0, 1fr)); }
  .screen { padding: 8px; font-size: 13px; }
  .readout { gap: 4px 8px; }
}
</style>
