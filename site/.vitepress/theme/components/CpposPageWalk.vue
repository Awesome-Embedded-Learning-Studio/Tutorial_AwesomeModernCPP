<script setup lang="ts">
import { computed, ref } from 'vue'
import { useLabText } from './useLabText'

const { t, en } = useLabText()
const props = defineProps<{ scene: 'index' | 'range' }>()
const start = ref(props.scene === 'index' ? '0x10000' : '0x1ffffe')
const writing = ref(true)
const bytes = ref(6)
const other = ref(false)
const pageSize = 4096
const boundary = 0x200000
const hex = (value: number) => `0x${value.toString(16)}`
const byteCount = (n: number) => en.value ? `${n} ${n === 1 ? 'byte' : 'bytes'}` : `${n} 字节`
const address = computed(() => {
  const raw = start.value.trim()
  if (!/^(?:0x)?[0-9a-f]+$/i.test(raw)) return null
  const value = Number.parseInt(raw, 16)
  return value < 2 ** 38 ? value : null
})
const fields = computed(() => {
  if (address.value === null) return []
  const value = address.value
  // JavaScript 的位运算会把数截成 32 位，这里直接除以对应位的权重。
  return [30, 21, 12, 0].map((shift, i) => {
    const width = shift ? 9 : 12
    const index = Math.floor(value / 2 ** shift) % 2 ** width
    return { name: shift ? `VPN[${2 - i}]` : t('页内偏移', 'Page offset'), index,
      bits: index.toString(2).padStart(width, '0'), high: shift + width - 1, low: shift }
  })
})

// 第三站 test/space.cpp 中 test_ranges() 的两棵页表，只列用户可见的映射。
function rights(page: number) {
  if (page === boundary) return 'RW'
  if (!other.value && page === boundary - pageSize) return 'RW'
  if (!other.value && page === boundary + pageSize) return 'RX'
  return ''
}
const segments = computed(() => {
  const result: { at: number, count: number, access: string, reason: string }[] = []
  if (address.value === null) return result
  let at = address.value
  const end = at + bytes.value
  while (at < end) {
    const page = at - (at % pageSize)
    const count = Math.min(end - at, page + pageSize - at)
    const access = rights(page)
    const reason = at >= 0x800000 ? t('超出用户地址范围', 'Outside the user address range')
      : !access ? t('没有映射', 'Unmapped')
      : writing.value && !access.includes('W') ? t('不可写', 'Not writable') : ''
    result.push({ at, count, access, reason })
    at += count
  }
  return result
})
const rejected = computed(() => segments.value.some(part => part.reason))
const resultText = computed(() => {
  if (rejected.value) return t('整段检查失败，复制 0 字节。', 'Range check failed. No bytes copied.')
  const count = byteCount(bytes.value)
  return t(`检查通过，可以${writing.value ? '写入' : '读取'} ${count}。`,
    `Check passed. You can ${writing.value ? 'write' : 'read'} ${count}.`)
})
function example(value: number, size: number) {
  start.value = hex(value)
  bytes.value = size
  other.value = false
  writing.value = true
}
</script>

<template>
  <section class="page-walk" :aria-label="scene === 'index' ? t('Sv39 地址分解', 'Sv39 address fields') : t('跨页读写检查', 'Cross-page access check')">
    <strong>{{ scene === 'index' ? t('这个地址要查哪几个表项？', 'Which entries do we look up for this address?')
      : t('跨过页尾，还能继续写吗？', 'Can we keep writing past the end of this page?') }}</strong>
    <div class="controls">
      <label>{{ t('虚拟地址（十六进制）', 'Virtual address (hex)') }}<input v-model="start" spellcheck="false" :aria-invalid="address === null"></label>
      <template v-if="scene === 'range'">
        <label>{{ t('页表', 'Page table') }}<select v-model="other"><option :value="false">first</option><option :value="true">second</option></select></label>
        <label>{{ t('操作', 'Operation') }}<select v-model="writing"><option :value="true">{{ t('写入', 'Write') }}</option><option :value="false">{{ t('读取', 'Read') }}</option></select></label>
        <label>{{ t('长度', 'Length') }}<select v-model="bytes"><option v-for="n in 8" :key="n" :value="n">{{ byteCount(n) }}</option></select></label>
      </template>
    </div>
    <div class="controls examples">
      <template v-if="scene === 'index'">
        <button v-for="v in [0x10000, 0x1fffff, 0x200000, 0x80200000]" :key="v" type="button" @click="example(v, 1)">{{ hex(v) }}</button>
      </template>
      <template v-else>
        <button type="button" @click="example(boundary - 2, 6)">{{ t('跨两张可写页', 'Across two writable pages') }}</button>
        <button type="button" @click="example(boundary + pageSize - 1, 2)">{{ t('第二页不可写', 'Second page not writable') }}</button>
        <button type="button" @click="example(boundary + 2 * pageSize - 1, 2)">{{ t('第二页未映射', 'Second page unmapped') }}</button>
      </template>
    </div>
    <div role="status" aria-live="polite">
      <div v-if="address === null">{{ t('请填入 0 到 0x3fffffffff 之间的十六进制数。', 'Enter a hexadecimal value from 0 to 0x3fffffffff.') }}</div>
      <template v-else-if="scene === 'index'">
        <div class="fields">
          <div v-for="f in fields" :key="f.name" class="cell">
            <span>{{ f.name }} · {{ t('位', 'bits') }} {{ f.high }}:{{ f.low }}</span>
            <b>{{ f.index }}</b><samp>{{ f.bits }}</samp>
          </div>
        </div>
        <small>{{ t('仅演示 Sv39 低半区的地址字段。4 KiB 页会用到三级索引，遇到大页的叶表项会提前停止。这里没有判断地址是否已经映射。',
          'This shows only the fields of lower-half Sv39 addresses. A 4 KiB page uses all three indices. A large-page leaf ends the walk early. We don’t check whether the address is mapped here.') }}</small>
      </template>
      <template v-else>
        <div v-for="s in segments" :key="s.at" class="cell part" :class="{ denied: s.reason }">
          <samp>{{ hex(s.at) }} {{ t('至', 'to') }} {{ hex(s.at + s.count - 1) }}</samp>
          <span>{{ byteCount(s.count) }}</span><b>{{ s.access }} {{ s.reason || t('允许', 'Allowed') }}</b>
        </div>
        <strong>{{ resultText }}</strong>
        <small>{{ t('取自 test_ranges() 的映射。R 表示可读，W 表示可写，X 表示可执行。这里只演示检查，不修改内存。',
          'These mappings come from test_ranges(). R allows reads, W allows writes, and X allows execution. This demo checks access without changing memory.') }}</small>
      </template>
    </div>
  </section>
</template>

<style scoped>
.page-walk { margin: 1.5rem 0; padding: clamp(12px, 3vw, 20px); border: 1px solid var(--vp-c-divider); border-radius: 14px; font-size: 15px; line-height: 1.55; }
.controls, .part { display: flex; gap: 8px 12px; flex-wrap: wrap; align-items: center; }
.controls { margin: 12px 0; }
label { display: grid; gap: 4px; font-size: 14px; }
button, input, select { border: 1px solid var(--vp-c-divider); border-radius: 8px; padding: 6px 10px; min-height: 38px; color: var(--vp-c-text-1); background: var(--vp-c-bg); }
button { font-size: 14px; background: var(--vp-c-default-soft); }
input, samp { font-family: var(--vp-font-family-mono); }
input { width: min(100%, 14em); }
button:hover { color: var(--vp-c-brand-1); }
:is(button, input, select):focus-visible { outline: 2px solid var(--vp-c-brand-1); outline-offset: 2px; }
.fields { display: grid; grid-template-columns: repeat(auto-fit, minmax(min(100%, 140px), 1fr)); gap: 6px; }
.cell { background: var(--vp-c-bg-soft); padding: 10px; border-radius: 8px; overflow-wrap: anywhere; }
.cell b { display: block; color: var(--vp-c-brand-1); }
.fields b { font-size: 22px; }
.cell span, small { font-size: 13px; color: var(--vp-c-text-2); }
small { display: block; margin-top: 10px; }
.part { justify-content: space-between; margin-bottom: 8px; }
.denied b { color: var(--vp-c-danger-1); }
</style>
