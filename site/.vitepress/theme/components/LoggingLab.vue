<script setup lang="ts">
import { computed, onUnmounted, ref, watch } from 'vue'
import QueueTrack from './QueueTrack.vue'
import { advance, append, emptyQueue, fileLimit, filenames, levels, recordBytes, route, type Policy } from './logging-model'

const props = defineProps<{ mode: 'levels' | 'dispatch' | 'rotate' | 'queue' }>()
const titles = {
  levels: '哪些消息会显示？', dispatch: '一条消息，两个去处',
  rotate: '新的一行写进哪个文件？', queue: '后台写得慢，队列会怎样？',
}
const examples = ['进入配置读取函数', '正在读取 greet.yaml', '已读入配置', '未指定重复次数，沿用默认值', '缺少必填项 greeting', '服务无法启动']
const threshold = ref(2)
const message = ref(1)
const logger = ref(1)
const targets = ref([{ name: '控制台', level: 3 }, { name: '文件', level: 1 }])
const files = ref<number[][]>([[], [], []])
const count = ref(0)
const queue = ref(emptyQueue())
const batch = ref<ReturnType<typeof advance>>({ before: [], taken: [], dropped: [] })
const policy = ref<Policy>('block')
const produce = ref(3)
const consume = ref(1)
const note = ref('')
const playing = ref(false)
const rotation = computed(() => props.mode === 'rotate')
const finished = computed(() => rotation.value ? count.value >= 10 : queue.value.tick >= 20)
let timer: ReturnType<typeof setInterval>

function stop() {
  clearInterval(timer)
  playing.value = false
}
function reset() {
  stop()
  count.value = 0
  files.value = [[], [], []]
  queue.value = emptyQueue()
  batch.value = { before: [], taken: [], dropped: [] }
  note.value = ''
}
function tick() {
  if (rotation.value) {
    const { rotate, removed } = append(files.value, ++count.value)
    note.value = rotate
      ? `再写会超过 ${fileLimit} 字节，旧文件改名，新文件从第 ${count.value} 条开始。`
      : files.value[0].length * recordBytes === fileLimit ? '正好写满。文件名还没变。' : `第 ${count.value} 条追加到当前文件。`
    if (removed.length) note.value += `最早的 ${removed.join('、')} 已移除。`
  } else {
    batch.value = advance(queue.value, policy.value, produce.value, consume.value)
  }
  if (finished.value) stop()
}
function play() {
  if (playing.value) return stop()
  if (finished.value) reset()
  playing.value = true
  tick()
  if (playing.value) timer = setInterval(tick, 1450)
}
watch([policy, () => props.mode], reset)
onUnmounted(stop)
</script>

<template>
  <section class="log-lab" :aria-label="titles[mode]">
    <div class="top"><strong>{{ titles[mode] }}</strong><span>模拟</span></div>
    <template v-if="mode === 'levels'">
      <label class="slider">最低级别 <b>{{ levels[threshold] }}</b>
        <input v-model.number="threshold" type="range" min="0" max="6" :aria-valuetext="levels[threshold]">
      </label>
      <div class="summary" aria-live="polite">显示 {{ examples.length - threshold }} 条，过滤 {{ threshold }} 条</div>
      <div v-for="(text, i) in examples" :key="text" class="event" :class="{ muted: i < threshold }">
        <b>{{ levels[i] }}</b><span>{{ text }}</span><span>{{ i < threshold ? '过滤' : '显示' }}</span>
      </div>
      <div class="hint">每行是独立的消息示例。off 表示关闭输出。</div>
    </template>
    <template v-else-if="mode === 'dispatch'">
      <div class="inputs">
        <label>消息级别<select v-model.number="message"><option v-for="(l, i) in levels.slice(0, 6)" :key="l" :value="i">{{ l }}</option></select></label>
        <label>记录器最低级别<select v-model.number="logger"><option v-for="(l, i) in levels" :key="l" :value="i">{{ l }}</option></select></label>
      </div>
      <div class="message" :key="message">[{{ levels[message] }}] {{ examples[message] }}</div>
      <div class="fork" :class="{ blocked: message < logger }" aria-hidden="true"></div>
      <div class="inputs">
        <div v-for="target in targets" :key="target.name" class="target">
          <label>{{ target.name }}最低级别<select v-model.number="target.level"><option v-for="(l, i) in levels" :key="l" :value="i">{{ l }}</option></select></label>
          <div aria-live="polite" class="result" :class="{ ok: message >= Math.max(logger, target.level) }">{{ route(message, logger, target.level) }}</div>
        </div>
      </div>
      <div class="hint">记录器放行的消息才会送到两个输出目标。每个目标再按自己的级别决定是否写入。</div>
    </template>
    <template v-else>
      <template v-if="rotation">
        <div class="hint">假设每条含换行共 {{ recordBytes }} 字节，文件上限 {{ fileLimit }} 字节，保留两份备份。数字是消息序号。</div>
        <div v-for="(file, i) in files" :key="filenames[i]" class="file">
          <div>{{ filenames[i] }} <span>{{ i === 0 ? '当前' : '备份' }}</span></div>
          <div class="slots"><b v-for="j in 3" :key="file[j-1] ?? -j" :class="{ filled: file[j-1] }">{{ file[j-1] ?? '·' }}</b></div>
        </div>
        <div class="summary">当前文件 {{ files[0].length * recordBytes }} / {{ fileLimit }} 字节</div>
      </template>
      <template v-else>
        <label>队满策略（更换后重新开始）
          <select v-model="policy">
            <option value="block">等待空位 · block</option>
            <option value="overrun_oldest">覆盖最旧 · overrun_oldest</option>
            <option value="discard_new">丢弃新消息 · discard_new</option>
          </select>
        </label>
        <div class="inputs">
          <label>每轮最多写出 {{ consume }} 条<input v-model.number="consume" type="range" min="0" max="5"></label>
          <label>每轮最多产生 {{ produce }} 条<input v-model.number="produce" type="range" min="1" max="5"></label>
        </div>
        <QueueTrack :queue="queue" :batch="batch" :policy="policy" />
      </template>
      <div v-if="rotation" class="note" aria-live="polite">{{ note || '当前文件为空。' }}</div>
      <div class="actions">
        <button type="button" @click="reset">重置</button>
        <button type="button" class="play" @click="play">{{ playing ? '暂停' : finished ? '重播' : '播放' }}</button>
        <button type="button" :disabled="finished" @click="stop(); tick()">{{ rotation ? '写一条' : '走一轮' }}</button>
      </div>
    </template>
  </section>
</template>

<style scoped>
.log-lab { --teal: #08786e; margin: 24px auto; padding: clamp(12px, 3vw, 22px); border: 1px solid var(--vp-c-divider); border-radius: 16px; font-size: 14px; line-height: 1.6; background: var(--vp-c-bg) }
.top, .summary, .actions, .slots { display: flex; align-items: center; gap: 8px }
.top { justify-content: space-between; font-size: 16px; margin-bottom: 16px }
.top span { flex: none; font-size: 12px; padding: 2px 9px; border-radius: 12px; background: var(--vp-c-bg-soft) }
.inputs { display: grid; grid-template-columns: repeat(2, minmax(0,1fr)); gap: 12px }
label { display: block; font-size: 14px; font-weight: 550 }
select, input { display: block; width: 100%; margin: 6px 0 12px; cursor: pointer; accent-color: var(--teal) }
input { min-height: 24px }
select { appearance: auto; border: 1px solid var(--vp-c-divider); border-radius: 8px; padding: 7px 4px; background: var(--vp-c-bg-soft); color: var(--vp-c-text-1); font: 14px var(--vp-font-family-mono) }
.slider b { float: right }
.summary { justify-content: center; margin: 12px 0; padding: 8px 4px; background: var(--vp-c-bg-soft); border-radius: 8px; font-variant-numeric: tabular-nums }
.hint, .file span { color: var(--vp-c-text-2); font-size: 13px }
.hint { margin: 12px 0 }
.event { display: grid; grid-template-columns: 82px 1fr 30px; align-items: center; gap: 6px; padding: 9px 0; border-bottom: 1px solid var(--vp-c-divider); transition: color .25s }
.event b, .file, .message, .slots { font-family: var(--vp-font-family-mono) }
.event b { border-left: 3px solid var(--teal); padding-left: 5px; transition: border-color .25s }
.muted { color: var(--vp-c-text-2) }
.muted b { border-color: var(--vp-c-divider) }
.message, .result { padding: 9px; border-radius: 8px; text-align: center; transition: background .25s; background: var(--vp-c-bg-soft) }
.message { background: #16283a; color: #e4f7ff; animation: arrive .28s ease-out }
.fork { width: 50%; margin: 18px auto 5px; height: 16px; border: 2px solid var(--teal); border-bottom: none; border-radius: 6px 6px 0 0; position: relative; color: var(--teal) }
.fork::before { content: ''; width: 2px; height: 18px; position: absolute; left: calc(50% - 1px); top: -20px; background: currentColor }
.blocked { color: var(--vp-c-divider); border-color: currentColor; border-style: dashed }
.file { display: grid; grid-template-columns: minmax(130px, 1fr) 1.5fr; gap: 8px; align-items: center; padding: 8px 0 }
.file span { display: inline-block }
.slots b { flex: 1; line-height: 38px; text-align: center; background: var(--vp-c-bg-soft); border-radius: 7px }
.note { min-height: 3.2em; margin: 14px 0 }
button { flex: 1; background: var(--vp-c-bg-soft); font-weight: 600; border-radius: 8px; padding: 9px 4px }
.slots .filled, .ok, .play { background: var(--teal); color: white }
.filled { animation: arrive .3s ease-out }
button:disabled { opacity: .5 }
button:enabled:hover { filter: brightness(.9) }
@keyframes arrive { from { opacity: 0; transform: translateY(-7px) } }
@media (prefers-reduced-motion: reduce) { .log-lab * { animation: none; transition: none } }
</style>
