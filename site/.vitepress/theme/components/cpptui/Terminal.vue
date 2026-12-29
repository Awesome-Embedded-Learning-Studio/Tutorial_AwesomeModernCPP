<script setup lang="ts">
import { computed, ref, watch } from 'vue'
import Lab from './Lab.vue'

const props = defineProps<{ scene: 'overwrite' | 'cursor' }>()
const pad = ref(false)
const prefix = '10/10\r9/9'
const bytes = computed(() => prefix + (props.scene === 'cursor' ? '\x1b[K\x1b[3;5HCppTUI' : pad.value ? '  ' : ''))
const step = ref(5)
watch(bytes, () => { step.value = 5 })
const columns = 12
const state = computed(() => {
  const cells = Array.from({ length: columns * 3 }, () => '')
  let pos = 0
  let pending = ''
  let note = '光标在第一行的开头。'
  for (const b of bytes.value.slice(0, step.value)) {
    if (pending || b === '\x1b') {
      pending += b
      if (pending === '\x1b[K') {
        cells.fill('', pos, columns)
        note = 'K 到了。从光标所在格擦到第一行末尾，光标不动。'
        pending = ''
      } else if (pending === '\x1b[3;5H') {
        pos = 2 * columns + 4
        note = 'H 到了。把光标移到第 3 行第 5 列。'
        pending = ''
      } else note = `已收到 ${pending.replace('\x1b', 'ESC ')}，控制序列还没收齐。`
    } else if (b === '\r') {
      pos = 0
      note = '回到了行首。哪一个字被擦掉了？'
    } else {
      note = `第 ${pos % columns + 1} 列写入${b === ' ' ? '一个空格' : ` ${b}`}。`
      cells[pos++] = b
    }
  }
  return { pos, cells, note }
})
function label(b: string) {
  if (b === '\r') return 'CR'
  if (b === '\x1b') return 'ESC'
  return b === ' ' ? '␣' : b
}
</script>

<template>
  <Lab title="让终端一次收一个字节" detail="固定片段模拟 · 行列从 1 数起">
    <label v-if="scene === 'overwrite'"><input v-model="pad" type="checkbox" />在 9/9 后补两个空格</label>
    <div class="stream"><span v-for="(b, i) in bytes" :key="i" :class="{ read: i < step, last: i === step - 1 }">{{ label(b) }}</span></div>
    <div class="screen">
      <div class="cells">
        <span v-for="(ch, i) in state.cells.slice(0, scene === 'cursor' ? 36 : 12)" :key="i" :class="{ cursor: i === state.pos }">{{ ch || ' ' }}</span>
      </div>
      <div>光标 {{ Math.floor(state.pos / columns) + 1 }} 行 {{ state.pos % columns + 1 }} 列</div>
    </div>
    <div class="controls">
      <button type="button" @click="step = 0">回到开头</button>
      <button type="button" :disabled="!step" @click="step--">退一步</button>
      <button type="button" class="primary" :disabled="step === bytes.length" @click="step++">下一字节</button>
      <button type="button" @click="step = bytes.length">走完</button>
    </div>
    <div class="note" aria-live="polite">{{ step }} / {{ bytes.length }}　{{ state.note }}</div>
    <small>CR 是回车，␣ 是空格。这里只截取要看的写入动作，略去程序里的换行。高亮格标出下一次写入的位置。</small>
  </Lab>
</template>

<style scoped>
.stream { display: flex; flex-wrap: wrap; gap: 4px; }
.stream span { padding: 1px 6px; border-radius: 4px; font: 14px/1.8 var(--vp-font-family-mono); background: var(--vp-c-bg-soft); color: var(--vp-c-text-2); }
.stream .read { background: var(--vp-c-brand-soft); color: var(--vp-c-brand-1); }
.stream .last { outline: 1px solid currentColor; }
.screen { font-size: 13px; }
.cells { display: grid; grid-template-columns: repeat(12, minmax(0, 1fr)); gap: 2px; margin-bottom: 8px; }
.cells span { background: #233951; text-align: center; font-size: 18px; }
.cells .cursor { background: #82e4d2; color: #11223a; }
</style>
