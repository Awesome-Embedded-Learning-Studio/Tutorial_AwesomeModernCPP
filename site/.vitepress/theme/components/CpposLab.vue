<script setup lang="ts">
import { LabShell } from '@aels/loupe-ui'
import { EngineClient, type EngineClientHandlers, type SerialOptions } from '@aels/wasm-runtime-host'
import { withBase } from 'vitepress'
import { computed, ref, shallowRef, watch } from 'vue'
import images from './cppos.json'
import { useCpposStations } from './cpposStations'
import { useLabText } from './useLabText'

const { en, t } = useLabText()
const stations = useCpposStations()
// loupe 的发行包按域名根目录解析路径，分卷构建也要指向站点的公共目录。
const asset = (file: typeof images.engine) => ({ ...file, url: withBase(file.url) })
const manifest = computed(() => 'data:application/json,' + encodeURIComponent(JSON.stringify({
  engine: asset(images.engine),
  presets: stations.value.map(({ item, picker }) => ({ ...item, elf: asset(item.elf), label: picker })),
})))
const createWorker = () => new Worker(new URL('./cppos.worker.ts', import.meta.url), { type: 'module' })

// LabShell 的预设是 Vue 响应式对象，浏览器不能把代理直接发给 Worker。
class CpposClient extends EngineClient {
  override load(url: string, serial?: SerialOptions) {
    return super.load(url, { ...serial })
  }
}
const client = shallowRef<CpposClient>()
const createClient = (worker: Worker, handlers: EngineClientHandlers) => {
  client.value = new CpposClient(worker, handlers)
  return client.value
}
const panel = ref<HTMLElement>()
const shell = ref<InstanceType<typeof LabShell>>()
const phase = computed(() => shell.value?.phase ?? 'idle')
const ready = computed(() => !!shell.value?.presets.length && !['loading', 'booting'].includes(phase.value))
const interactive = computed(() => ['ch12-shell', 'ch13-isolation'].includes(shell.value?.selectedId ?? ''))
// cppos 只在行尾编辑，Delete 没有可删的字符。把 ESC [ 3 ~ 发给它会把 [3~ 写进命令。
function onKeydown(event: KeyboardEvent) {
  if (event.key !== 'Delete' || !(event.target instanceof Element) || !event.target.matches('.term')) return
  event.preventDefault()
  event.stopPropagation()
}
// LabShell 0.2 has no locale prop. Its toolbar is static, but the terminal
// element is replaced on each boot. Leave the serial output itself untouched.
watch([shell, phase], () => {
  if (!en.value || !panel.value) return
  const labels: Record<string, string> = { 启动: 'Start', 暂停: 'Pause', 继续: 'Resume' }
  for (const button of panel.value.querySelectorAll('.bar button')) {
    const label = labels[button.textContent?.trim() ?? '']
    if (label) button.textContent = label
  }
  panel.value.querySelector('.bar select')?.setAttribute('aria-label', 'Kernel image')
  panel.value.querySelector('.term')?.setAttribute('title', 'Click the terminal to type directly into the serial console.')
}, { flush: 'post' })
const hint = computed(() => {
  const status = shell.value?.status ?? ''
  if (phase.value === 'idle' && ready.value && !status.startsWith('失败:')) {
    return interactive.value
      ? t('点「启动」，在 cppos> 后敲 hello 试试。', 'Click Start, then type hello at the cppos> prompt.')
      : t('这一站会打印实验结果，然后自动关机。', 'This kernel prints its results and shuts down automatically.')
  }
  if (!en.value || !status) return status
  return status.replace(/^就绪。.*/, 'Ready to start.').replace('准备中…', 'Preparing…')
    .replace('镜像清单加载失败:', 'Could not load kernel list: ').replace('失败:', 'Failed: ')
    .replace('下载引擎', 'Downloading engine').replace('下载内核', 'Downloading kernel')
    .replace('引导中', 'Booting').replace('运行中 · 引擎', 'Running · Engine')
    .replace('已暂停', 'Paused').replace('条指令', 'instructions')
    .replace('已正常关机', 'Shut down normally').replace('已停止：', 'Stopped: ').replaceAll('，', ', ')
})
function run(id: string) {
  if (!ready.value || !shell.value) return
  shell.value.selectedId = id
  panel.value?.scrollIntoView({ block: 'center' })
  void shell.value.boot()
}
defineExpose({ run, ready })
</script>

<template>
  <section id="在浏览器里试试-cppos" ref="panel" class="machine" :aria-label="t('在浏览器里试试 cppos', 'Try cppos in your browser')"
    @keydown.capture="onKeydown">
    <div class="top"><span><i :class="phase" />cppos / RV64</span><span>128 MiB · {{ t('串口终端', 'Serial console') }}</span></div>
    <ClientOnly>
      <LabShell :key="en ? 'en' : 'zh'" ref="shell" :manifest="manifest" :create-worker="createWorker" :create-client="createClient"
        preset="ch13-isolation" :height="208" />
    </ClientOnly>
    <div v-if="phase === 'idle'" class="blueprint" aria-hidden="true">
      <svg viewBox="0 0 440 176" fill="none" stroke="#7598ba" stroke-width="1.5" stroke-linejoin="round">
        <g id="cppos-trace">
          <path d="M48 59h46l18 18h36M32 93h116M76 127h26l18-18h28M89 26h26l24 24h9"/>
          <g fill="#192c44"><circle cx="48" cy="59" r="4"/><circle cx="76" cy="127" r="4"/><circle cx="89" cy="26" r="4"/></g>
          <circle cx="32" cy="93" r="4" fill="#fbb95d" stroke="none"/>
        </g>
        <use href="#cppos-trace" transform="translate(440 0) scale(-1 1)" />
        <rect x="147" y="15" width="146" height="115" rx="9" fill="#233d59"/>
        <rect x="147" y="11" width="146" height="113" rx="9" fill="#162b42" stroke="#9cb9d2"/>
        <rect x="158" y="22" width="124" height="76" rx="6" fill="#0f2032" />
        <path d="m192 45 18 15-18 15m28 0h24" stroke="#ffbf66" stroke-width="5"/>
        <path d="M161 111h24m5 0h5"/><circle cx="275" cy="111" r="3" fill="#ffbf66" stroke="none"/>
        <path d="M139 140h162l14 21v5H125v-5z" fill="#213b56"/><path d="M125 161h190M147 147h146m-153 7h43m74 0h43" stroke-dasharray="7 4"/><path d="M189 154h62"/>
      </svg>
    </div>
    <div v-if="phase === 'running' && interactive" class="commands">
      <span>{{ t('试试', 'Try') }}</span>
      <button v-for="cmd in ['hello', 'ls', 'ps', 'mem', 'exit']" :key="cmd" @click="client?.inject(cmd, true)">{{ cmd }}</button>
    </div>
    <p v-else class="hint">{{ hint }}</p>
  </section>
</template>

<style scoped>
.machine { position: relative; min-width: 0; border-radius: 17px; overflow: hidden; background: #14263c; color: #c3d6e9; box-shadow: 0 18px 36px -24px #071d39aa; scroll-margin-top: 100px; }
.top, .commands, .hint { display: flex; gap: 10px; align-items: center; min-height: 44px; padding: 0 18px; font: 12px/1.5 var(--vp-font-family-mono); }
.top { justify-content: space-between; border-bottom: 1px solid #32455c; }
i { display: inline-block; width: 8px; height: 8px; margin-right: 9px; background: #fbba60; border-radius: 50%; }
i.running { background: #77e2ba; }
.blueprint { position: absolute; inset: 44px 0 auto; height: 208px; display: grid; place-items: center; background: linear-gradient(#98b9dc0c 1px, transparent 1px), linear-gradient(90deg,#98b9dc0c 1px,transparent 1px), #14263c; background-size: 24px 24px; }
.blueprint svg { width: 100%; height: 176px; }
.machine :deep(.lab-shell) { margin: 0; gap: 0; flex-direction: column-reverse; }
.machine :deep(.term-wrap) { margin: 0; flex: 0 0 208px; }
.machine :deep(.term) { min-width: 0; border: none; border-radius: 0; padding: 16px 18px; font: 14px/1.5 var(--vp-font-family-mono); background: #101e30; color: #d9f5e8; }
.machine :deep(.bar) { display: grid; grid-template-columns: minmax(0, 1fr) auto auto auto; padding: 14px 16px 0; border-top: 1px solid #32455c; }
.machine :deep(.status) { display: none; }
.machine :deep(.bar select), .machine :deep(.bar button), .commands button { background: #213750; color: #edf4ff; border: 1px solid #405670; border-radius: 6px; min-width: 0; padding: 6px 10px; line-height: 1.5; }
.machine :deep(.bar select) { appearance: auto; text-overflow: ellipsis; }
.machine :deep(.bar .primary) { background: #ffbf66; color: #162436; border-color: transparent; font-weight: 700; }
.machine :deep(button:not(:disabled):hover) { filter: brightness(1.2); }
.machine .hint { margin: 0; color: #c3d6e9; overflow-wrap: anywhere; font-size: 12px; }
.commands button { font-size: 12px; padding: 2px 7px; }
@media(max-width: 540px) {
  .blueprint, .blueprint svg { height: 132px; }
  .machine:has(.blueprint) :deep(.term-wrap) { flex-basis: 132px; }
  .machine :deep(.bar) { grid-template-columns: repeat(3, 1fr); }
  .machine :deep(.bar select) { grid-column: 1 / -1; width: 100%; }
  .commands { gap: 6px; flex-wrap: wrap; padding: 8px 12px; }
  .commands button { padding: 5px 7px; }
}
</style>
