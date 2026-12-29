<template>
  <section ref="rootElement" class="online-compiler-demo">
    <div class="online-compiler-demo__header">
      <div>
        <p class="online-compiler-demo__eyebrow">Compiler Explorer</p>
        <h3>{{ title }}</h3>
        <p v-if="description" class="online-compiler-demo__description">
          {{ description }}
        </p>
      </div>
      <a
        class="online-compiler-demo__source"
        :href="sourceUrl"
        target="_blank"
        rel="noreferrer"
      >
        {{ sourcePath }}
      </a>
      <a
        v-if="armSourcePath"
        class="online-compiler-demo__source"
        :href="armSourceUrl"
        target="_blank"
        rel="noreferrer"
      >
        ARM: {{ armSourcePath }}
      </a>
    </div>

    <!-- 默认态:只读源码 + "动手试一试" CTA。源码占满正文宽,不再两栏挤压 -->
    <div class="online-compiler-demo__inline">
      <div v-if="armSourcePath" class="online-compiler-demo__source-tabs">
        <button
          type="button"
          class="online-compiler-demo__button online-compiler-demo__button--secondary online-compiler-demo__button--tab"
          :class="{ 'is-active': displayKind !== 'arm' }"
          @click="switchSourceKind('default')"
        >
          {{ t('源码', 'Source') }}
        </button>
        <button
          type="button"
          class="online-compiler-demo__button online-compiler-demo__button--secondary online-compiler-demo__button--tab"
          :class="{ 'is-active': displayKind === 'arm' }"
          @click="switchSourceKind('arm')"
        >
          {{ t('ARM 精简源码', 'Minimal ARM source') }}
        </button>
      </div>

      <div class="online-compiler-demo__source-view">
        <div
          v-if="highlightedHtml"
          class="online-compiler-demo__source-highlight"
          v-html="highlightedHtml"
        />
        <pre v-else class="online-compiler-demo__source-code"><code>{{ displaySource }}</code></pre>
      </div>

      <p
        v-if="sourceLoadState === 'loading' || sourceLoadState === 'error'"
        class="online-compiler-demo__source-hint"
      >
        {{ sourceHint }}
      </p>

      <button class="online-compiler-demo__cta" type="button" @click="openModal">
        <span class="online-compiler-demo__cta-text">{{ t('动手试一试', 'Try it yourself') }}</span>
        <span class="online-compiler-demo__cta-arrow" aria-hidden="true">→</span>
      </button>
    </div>

    <!-- 浮层态:Teleport 到 body,灰色遮罩 + 比页面小一圈的卡片,完整 IDE -->
    <Teleport to="body">
      <div
        v-if="modalOpen"
        class="online-compiler-demo__overlay"
        @click.self="closeModal"
      >
        <div
          class="online-compiler-demo__modal"
          role="dialog"
          aria-modal="true"
          aria-labelledby="ocd-modal-title"
        >
          <div class="online-compiler-demo__modal-header">
            <div>
              <p class="online-compiler-demo__eyebrow">Compiler Explorer</p>
              <strong id="ocd-modal-title">{{ title }}</strong>
            </div>
            <button
              class="online-compiler-demo__modal-close"
              type="button"
              :aria-label="t('关闭', 'Close')"
              @click="closeModal"
            >✕</button>
          </div>

          <div class="online-compiler-demo__split">
      <div class="online-compiler-demo__source-pane">
        <div v-if="armSourcePath" class="online-compiler-demo__source-tabs">
          <button
            type="button"
            class="online-compiler-demo__button online-compiler-demo__button--secondary online-compiler-demo__button--tab"
            :class="{ 'is-active': displayKind !== 'arm' }"
            @click="switchSourceKind('default')"
          >
            {{ t('源码', 'Source') }}
          </button>
          <button
            type="button"
            class="online-compiler-demo__button online-compiler-demo__button--secondary online-compiler-demo__button--tab"
            :class="{ 'is-active': displayKind === 'arm' }"
            @click="switchSourceKind('arm')"
          >
            {{ t('ARM 精简源码', 'Minimal ARM source') }}
          </button>
        </div>

        <div v-if="!editorOpen" class="online-compiler-demo__source-view">
          <div
            v-if="highlightedHtml"
            class="online-compiler-demo__source-highlight"
            v-html="highlightedHtml"
          />
          <pre v-else class="online-compiler-demo__source-code"><code>{{ displaySource }}</code></pre>
        </div>
        <div v-else class="online-compiler-demo__editor-wrap">
          <div
            ref="editorBackdropRef"
            class="online-compiler-demo__source-highlight online-compiler-demo__editor-backdrop"
            v-html="editorHighlightedHtml"
          />
          <textarea
            ref="editorTextareaRef"
            v-model="editorSource"
            class="online-compiler-demo__textarea online-compiler-demo__editor-textarea"
            spellcheck="false"
            autocomplete="off"
            autocorrect="off"
            autocapitalize="off"
            wrap="off"
            @scroll="onEditorScroll"
          />
        </div>

        <p
          v-if="!editorOpen && (sourceLoadState === 'loading' || sourceLoadState === 'error')"
          class="online-compiler-demo__source-hint"
        >
          {{ sourceHint }}
        </p>

        <div v-if="editorOpen" class="online-compiler-demo__editor-actions">
          <button
            class="online-compiler-demo__button online-compiler-demo__button--secondary"
            type="button"
            :disabled="Boolean(activeAction)"
            @click="resetEditor"
          >
            {{ t('还原源码', 'Reset source') }}
          </button>
          <button
            class="online-compiler-demo__button online-compiler-demo__button--secondary"
            type="button"
            @click="closeEditor"
          >
            {{ t('保存并收起', 'Save and close editor') }}
          </button>
        </div>
      </div>

      <div class="online-compiler-demo__control-pane">
        <div class="online-compiler-demo__meta">
          <span v-for="action in actions" :key="action.id">
            {{ action.label }}: {{ action.compiler }} {{ action.options }}
            <template v-if="action.id === 'arm-asm' && armSourcePath"> / {{ t('精简 ARM 源码', 'Minimal ARM source') }}</template>
          </span>
        </div>

        <div class="online-compiler-demo__actions">
          <button
            v-for="action in actions"
            :key="action.id"
            class="online-compiler-demo__button"
            type="button"
            :disabled="Boolean(activeAction)"
            @click="compile(action)"
          >
            <span v-if="activeAction === action.id">{{ t('处理中...', 'Working…') }}</span>
            <span v-else>{{ action.label }}</span>
          </button>
          <button
            v-if="actions.length"
            class="online-compiler-demo__button online-compiler-demo__button--secondary"
            type="button"
            :disabled="Boolean(activeAction)"
            @click="editorOpen ? closeEditor() : openEditor()"
          >
            {{ editorOpen ? t('只读预览', 'Read-only preview') : t('编辑源码', 'Edit source') }}
          </button>
          <button
            class="online-compiler-demo__button online-compiler-demo__button--secondary"
            type="button"
            :disabled="Boolean(activeAction)"
            @click="optionsOpen = !optionsOpen"
          >
            {{ t('编译条件', 'Compiler settings') }}
          </button>
          <button
            class="online-compiler-demo__button online-compiler-demo__button--secondary"
            type="button"
            :disabled="Boolean(activeAction)"
            @click="openGodbolt"
          >
            {{ t('打开 Godbolt', 'Open Godbolt') }}
          </button>
        </div>

        <div v-if="optionsOpen && actions.length" class="online-compiler-demo__options">
          <div class="online-compiler-demo__options-header">
            <strong>{{ t('编译条件', 'Compiler settings') }}</strong>
            <span>{{ t('运行、汇编和 Godbolt 外链都会使用当前设置', 'These settings apply to execution, assembly, and the Godbolt link.') }}</span>
          </div>
          <div class="online-compiler-demo__option-list">
            <label
              v-for="action in actions"
              :key="action.id"
              class="online-compiler-demo__option-row"
            >
              <span class="online-compiler-demo__option-label">{{ action.label }}</span>
              <input
                v-model.trim="actionSettings[action.id].compiler"
                class="online-compiler-demo__input"
                type="text"
                autocomplete="off"
                spellcheck="false"
                placeholder="compiler id"
              />
              <textarea
                v-model="actionSettings[action.id].options"
                class="online-compiler-demo__options-textarea"
                rows="2"
                autocomplete="off"
                spellcheck="false"
                placeholder="compiler options"
              />
            </label>
          </div>
          <div class="online-compiler-demo__editor-actions">
            <button
              class="online-compiler-demo__button online-compiler-demo__button--secondary"
              type="button"
              :disabled="Boolean(activeAction)"
              @click="resetCompileOptions"
            >
              {{ t('还原编译条件', 'Reset settings') }}
            </button>
            <button
              class="online-compiler-demo__button online-compiler-demo__button--secondary"
              type="button"
              @click="optionsOpen = false"
            >
              {{ t('收起编译条件', 'Hide settings') }}
            </button>
          </div>
        </div>

        <div v-if="result" class="online-compiler-demo__result">
          <div class="online-compiler-demo__result-header">
            <strong>{{ result.title }}</strong>
            <span>{{ result.compiler }} {{ result.options }}</span>
          </div>
          <pre><code>{{ result.text }}</code></pre>
        </div>
        <!-- 编译进行中（activeAction 置位、result 尚未返回）：shimmer 骨架，避免结果区整块消失干等 -->
        <div v-else-if="activeAction" class="online-compiler-demo__result online-compiler-demo__result--skeleton">
          <div class="online-compiler-demo__result-header">
            <span class="skel skel--title" />
            <span class="skel skel--meta" />
          </div>
          <div class="online-compiler-demo__skel-lines">
            <span
              v-for="(w, i) in [92, 78, 86, 58, 90, 72, 95, 48]"
              :key="i"
              class="skel skel--line"
              :style="{ width: w + '%' }"
            />
          </div>
        </div>
      </div>
    </div>
        </div>
      </div>
    </Teleport>

    <p v-if="error" class="online-compiler-demo__error">
      {{ error }}
    </p>

    <noscript class="online-compiler-demo__noscript">{{ t('需要启用 JavaScript 才能运行示例或请求汇编输出；源码仍可通过上方链接查看。', 'Enable JavaScript to run examples or request assembly. You can still view the source using the link above.') }}</noscript>
  </section>
</template>

<script setup lang="ts">
import { withBase } from 'vitepress'
import { computed, onBeforeUnmount, onMounted, reactive, ref } from 'vue'

import { useEditorOverlay, useShikiHighlight } from '../composables/useCodeEditor'
import { useModal } from '../composables/useModal'
import { extractAsmText, extractExecutionText, requestCeCompile } from '../utils/ce-api'
import { useLabText } from './useLabText'

const { t, en } = useLabText()

type ActionId = 'run' | 'x86-asm' | 'arm-asm'
type SourceKind = 'default' | 'arm'

interface DemoAction {
  id: ActionId
  label: string
  compiler: string
  options: string
  executorRequest: boolean
}

interface CompileResult {
  title: string
  compiler: string
  options: string
  text: string
}

interface ActionSetting {
  compiler: string
  options: string
}

const props = withDefaults(defineProps<{
  title: string
  sourcePath: string
  armSourcePath?: string
  description?: string
  allowRun?: boolean
  allowX86Asm?: boolean
  allowArmAsm?: boolean
  runCompiler?: string
  runOptions?: string
  x86Compiler?: string
  x86Options?: string
  armCompiler?: string
  armOptions?: string
  branch?: string
  rawBase?: string
}>(), {
  description: '',
  allowRun: false,
  allowX86Asm: false,
  allowArmAsm: false,
  runCompiler: 'g152',
  runOptions: '-O2 -std=c++20',
  x86Compiler: 'g152',
  x86Options: '-O2 -std=c++20',
  armCompiler: 'armg1520',
  armOptions: '-O2 -std=c++20 -mcpu=cortex-m3 -mthumb -ffreestanding -fno-exceptions -fno-rtti',
  branch: 'main',
  rawBase: 'https://raw.githubusercontent.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP',
})

const source = ref('')
const armSource = ref('')
const displayKind = ref<SourceKind>('default')
const sourceLoadState = ref<'idle' | 'loading' | 'loaded' | 'error'>('idle')
const sourceHint = computed(() => sourceLoadState.value === 'error'
  ? t('源码加载失败，可点上方源码链接查看', 'Could not load the source. Try the link above.')
  : t('加载源码中…', 'Loading source…'))
const rootElement = ref<HTMLElement | null>(null)
const activeAction = ref<ActionId | 'godbolt' | 'source' | ''>('')
const error = ref('')
const result = ref<CompileResult | null>(null)
const editorOpen = ref(false)
const {
  backdropRef: editorBackdropRef,
  textareaRef: editorTextareaRef,
  syncScroll: onEditorScroll,
} = useEditorOverlay()
const optionsOpen = ref(false)
const editorSourceKind = ref<SourceKind>('default')
const editorSource = ref('')
const actionSettings = reactive<Record<ActionId, ActionSetting>>({
  run: { compiler: props.runCompiler, options: props.runOptions },
  'x86-asm': { compiler: props.x86Compiler, options: props.x86Options },
  'arm-asm': { compiler: props.armCompiler, options: props.armOptions },
})

const normalizedSourcePath = computed(() => props.sourcePath.replace(/^\/+/, ''))
const normalizedArmSourcePath = computed(() => (props.armSourcePath || props.sourcePath).replace(/^\/+/, ''))
const sourceUrl = computed(() => withBase(`/${normalizedSourcePath.value}`))
const armSourceUrl = computed(() => withBase(`/${normalizedArmSourcePath.value}`))
const rawSourceUrl = computed(() => `${props.rawBase}/${props.branch}/${normalizedSourcePath.value}`)
const rawArmSourceUrl = computed(() => `${props.rawBase}/${props.branch}/${normalizedArmSourcePath.value}`)

const displaySource = computed(() =>
  displayKind.value === 'arm' ? armSource.value : source.value,
)

// 只读源码区 / 编辑态的高亮(共享 composable):源码一变(懒加载完成 / 切 ARM tab / 编辑中)
// 就重新高亮;高亮异步未就绪时 template 先用纯文本 fallback,就绪后替换为着色 HTML
const highlightedHtml = useShikiHighlight(displaySource)
// 编辑态(overlay 技巧):编辑框背后垫一层 shiki 高亮,文字透明,光标/选区由 textarea 接管
const editorHighlightedHtml = useShikiHighlight(editorSource)

const actions = computed<DemoAction[]>(() => {
  const available: DemoAction[] = []
  if (props.allowRun) {
    available.push({
      id: 'run',
      label: t('运行', 'Run'),
      compiler: actionSettings.run.compiler,
      options: actionSettings.run.options,
      executorRequest: true,
    })
  }
  if (props.allowX86Asm) {
    available.push({
      id: 'x86-asm',
      label: t('看 x86-64 汇编', 'View x86-64 assembly'),
      compiler: actionSettings['x86-asm'].compiler,
      options: actionSettings['x86-asm'].options,
      executorRequest: false,
    })
  }
  if (props.allowArmAsm) {
    available.push({
      id: 'arm-asm',
      label: t('看 ARM 汇编', 'View ARM assembly'),
      compiler: actionSettings['arm-asm'].compiler,
      options: actionSettings['arm-asm'].options,
      executorRequest: false,
    })
  }
  return available
})

function sourceKindForAction(action?: DemoAction): SourceKind {
  return action?.id === 'arm-asm' && props.armSourcePath ? 'arm' : 'default'
}

async function loadSource(action?: DemoAction): Promise<string> {
  const kind = sourceKindForAction(action)
  if (editorOpen.value && editorSourceKind.value === kind) {
    return editorSource.value
  }
  return loadSourceForKind(kind)
}

async function loadSourceForKind(kind: SourceKind): Promise<string> {
  const useArmSource = kind === 'arm'
  const cachedSource = useArmSource ? armSource : source
  const localUrl = useArmSource ? armSourceUrl.value : sourceUrl.value
  const rawUrl = useArmSource ? rawArmSourceUrl.value : rawSourceUrl.value

  if (cachedSource.value) return cachedSource.value

  const localSource = await fetchText(localUrl)
  if (localSource.ok) {
    cachedSource.value = localSource.text
    return cachedSource.value
  }

  const rawSource = await fetchText(rawUrl)
  if (rawSource.ok) {
    cachedSource.value = rawSource.text
    return cachedSource.value
  }

  const fallback = useArmSource ? builtInArmSources[normalizedArmSourcePath.value] : ''
  if (fallback) {
    cachedSource.value = fallback
    return cachedSource.value
  }

  throw new Error(t(`无法读取源码（本地: ${localSource.status}; GitHub raw: ${rawSource.status}）`,
    `Could not load source (local: ${localSource.status}; GitHub raw: ${rawSource.status})`))
}

async function fetchText(url: string): Promise<{ ok: true; text: string } | { ok: false; status: string }> {
  try {
    const response = await fetch(url)
    if (!response.ok) {
      return { ok: false, status: `${response.status} ${response.statusText}`.trim() }
    }
    return { ok: true, text: await response.text() }
  } catch (err) {
    return { ok: false, status: err instanceof Error ? err.message : String(err) }
  }
}

async function openEditor(): Promise<void> {
  activeAction.value = 'source'
  error.value = ''

  try {
    editorSourceKind.value = displayKind.value
    editorSource.value = await loadSourceForKind(displayKind.value)
    editorOpen.value = true
  } catch (err) {
    error.value = err instanceof Error ? err.message : String(err)
  } finally {
    activeAction.value = ''
  }
}

function closeEditor(): void {
  // 收起编辑器前把编辑内容回写到对应源码缓存：只读预览就显示改过的代码，
  // 后续运行 / 汇编 / Godbolt 也会使用这份内容（loadSource 命中缓存即可）。
  if (editorSourceKind.value === 'arm') {
    armSource.value = editorSource.value
  } else {
    source.value = editorSource.value
  }
  editorOpen.value = false
}

// ── 浮层(模态):默认只显源码,点"动手试一试"弹完整 IDE ──
// 开关/ESC/滚动锁定/卸载清理都在 useModal;close 时先回写编辑内容再摘遮罩与监听
const { modalOpen, open: openModalLayer, close: closeModalLayer } = useModal(closeEditor)

async function openModal(): Promise<void> {
  openModalLayer()
  await openEditor()  // 加载可编辑源码、置 editorOpen=true
}

function closeModal(): void {
  closeModalLayer()  // useModal 先调 closeEditor(回写编辑内容 + editorOpen=false),再摘遮罩与监听
}

async function resetEditor(): Promise<void> {
  activeAction.value = 'source'
  error.value = ''

  try {
    const kind = editorSourceKind.value
    if (kind === 'arm') {
      armSource.value = ''
    } else {
      source.value = ''
    }
    editorSource.value = await loadSourceForKind(kind)
  } catch (err) {
    error.value = err instanceof Error ? err.message : String(err)
  } finally {
    activeAction.value = ''
  }
}

function resetCompileOptions(): void {
  actionSettings.run.compiler = props.runCompiler
  actionSettings.run.options = props.runOptions
  actionSettings['x86-asm'].compiler = props.x86Compiler
  actionSettings['x86-asm'].options = props.x86Options
  actionSettings['arm-asm'].compiler = props.armCompiler
  actionSettings['arm-asm'].options = props.armOptions
}

async function compile(action: DemoAction): Promise<void> {
  activeAction.value = action.id
  error.value = ''
  result.value = null

  try {
    if (!action.compiler.trim()) {
      throw new Error(t(`${action.label} 缺少 compiler id`, `Missing compiler ID for ${action.label}`))
    }

    if (action.id === 'arm-asm' && props.armSourcePath) {
      displayKind.value = 'arm'
      await ensureSourceLoaded('arm')
    }

    const currentSource = await loadSource(action)
    const payload = await requestCeCompile(currentSource, {
      compiler: action.compiler,
      options: action.options,
      executorRequest: action.executorRequest,
      intel: action.id === 'x86-asm',
    }, en.value)
    result.value = {
      title: action.label,
      compiler: action.compiler,
      options: action.options,
      text: action.executorRequest ? extractExecutionText(payload, en.value) : extractAsmText(payload, en.value),
    }
  } catch (err) {
    error.value = err instanceof Error ? err.message : String(err)
  } finally {
    activeAction.value = ''
  }
}

async function openGodbolt(): Promise<void> {
  activeAction.value = 'godbolt'
  error.value = ''

  try {
    const kind: SourceKind = editorOpen.value
      ? editorSourceKind.value
      : (props.allowArmAsm && !props.allowRun && props.armSourcePath ? 'arm' : 'default')
    const currentSource = editorOpen.value ? editorSource.value : await loadSourceForKind(kind)
    const state = buildClientState(currentSource, kind)
    const encoded = encodeURIComponent(toBase64(JSON.stringify(state)))
    window.open(`https://godbolt.org/clientstate/${encoded}`, '_blank', 'noopener,noreferrer')
  } catch (err) {
    error.value = err instanceof Error ? err.message : String(err)
  } finally {
    activeAction.value = ''
  }
}

function buildClientState(currentSource: string, kind: SourceKind) {
  const compilers = actions.value
    .filter((action) => sourceKindForAction(action) === kind)
    .filter((action) => !action.executorRequest)
    .map((action, index) => ({
      id: index + 1,
      compiler: action.compiler,
      options: action.options,
      filters: {
        binary: false,
        commentOnly: true,
        demangle: true,
        directives: true,
        intel: action.id === 'x86-asm',
        labels: true,
        libraryCode: false,
        trim: false,
      },
    }))

  const executors = actions.value
    .filter((action) => sourceKindForAction(action) === kind)
    .filter((action) => action.executorRequest)
    .map((action, index) => ({
      id: index + 1,
      compiler: action.compiler,
      options: action.options,
      arguments: '',
      stdin: '',
    }))

  return {
    sessions: [{
      id: 1,
      language: 'c++',
      source: currentSource,
      filename: (kind === 'arm' ? normalizedArmSourcePath.value : normalizedSourcePath.value).split('/').pop() || 'demo.cpp',
      compilers,
      executors,
    }],
  }
}

function toBase64(value: string): string {
  const bytes = new TextEncoder().encode(value)
  let binary = ''
  const chunkSize = 0x8000
  for (let i = 0; i < bytes.length; i += chunkSize) {
    const chunk = bytes.subarray(i, i + chunkSize)
    binary += String.fromCharCode(...chunk)
  }
  return btoa(binary)
}

const builtInArmSources: Record<string, string> = {
  'code/examples/compiler_explorer/gpio_zero_overhead_arm.cpp': String.raw`#include <cstdint>

#define GPIO_PORT_A_C ((volatile std::uint32_t*)0x40020000u)
#define PIN_5_C (1u << 5)

void set_pin_c() {
    *GPIO_PORT_A_C |= PIN_5_C;
}

template<std::uint32_t Address>
class GPIO_Port {
    static volatile std::uint32_t& reg() {
        return *reinterpret_cast<volatile std::uint32_t*>(Address);
    }

public:
    static void set_pin(std::uint8_t pin) {
        reg() |= (1u << pin);
    }
};

using GPIOA = GPIO_Port<0x40020000u>;

void set_pin_cpp() {
    GPIOA::set_pin(5);
}
`,
  'code/examples/compiler_explorer/constexpr_baud_arm.cpp': String.raw`#include <cstdint>

std::uint32_t calculate_baud_divisor_runtime(std::uint32_t cpu_freq, std::uint32_t baud) {
    return cpu_freq / (16u * baud);
}

constexpr std::uint32_t calculate_baud_divisor_constexpr(std::uint32_t cpu_freq, std::uint32_t baud) {
    return cpu_freq / (16u * baud);
}

constexpr std::uint32_t divisor = calculate_baud_divisor_constexpr(72000000u, 115200u);
static_assert(divisor == 39u);

std::uint32_t runtime_divisor(std::uint32_t baud) {
    return calculate_baud_divisor_runtime(72000000u, baud);
}

std::uint32_t constexpr_divisor() {
    return divisor;
}
`,
  'code/examples/compiler_explorer/static_polymorphism_arm.cpp': String.raw`int read_adc_hw() {
    return 42;
}

struct ADCSensor {
    int read() {
        return read_adc_hw();
    }
};

struct TempSensor {
    int read() {
        return 25;
    }
};

template<typename Sensor>
int poll(Sensor& sensor) {
    return sensor.read();
}

int poll_adc() {
    ADCSensor adc;
    return poll(adc);
}

int poll_temp() {
    TempSensor temp;
    return poll(temp);
}
`,
  'code/examples/compiler_explorer/fixed_pool_arm.cpp': String.raw`#include <cstddef>
#include <cstdint>

template<std::size_t BlockSize, std::size_t BlockCount>
class FixedPool {
    struct Block {
        alignas(std::max_align_t) std::uint8_t data[BlockSize];
    };

    Block pool_[BlockCount];
    std::size_t free_list_[BlockCount];
    std::size_t free_head_;
    std::size_t used_count_;

public:
    FixedPool() : free_head_(0), used_count_(0) {
        for (std::size_t i = 0; i < BlockCount; ++i) {
            free_list_[i] = i + 1;
        }
        free_list_[BlockCount - 1] = static_cast<std::size_t>(-1);
    }

    void* allocate() {
        if (free_head_ == static_cast<std::size_t>(-1)) {
            return nullptr;
        }

        const std::size_t index = free_head_;
        free_head_ = free_list_[index];
        ++used_count_;
        return pool_[index].data;
    }

    void deallocate(void* ptr) {
        if (!ptr) {
            return;
        }

        const auto base = reinterpret_cast<std::uintptr_t>(&pool_[0]);
        const auto current = reinterpret_cast<std::uintptr_t>(ptr);
        const std::size_t index = (current - base) / sizeof(Block);

        free_list_[index] = free_head_;
        free_head_ = index;
        --used_count_;
    }

    std::size_t used_count() const {
        return used_count_;
    }
};

FixedPool<32, 8> pool;

void* allocate_packet_buffer() {
    return pool.allocate();
}

void release_packet_buffer(void* buffer) {
    pool.deallocate(buffer);
}

std::size_t used_packet_buffers() {
    return pool.used_count();
}
`,
}

// —— 源码区分栏与懒加载：进入视口即加载主源码 ——
function switchSourceKind(kind: SourceKind): void {
  if (editorOpen.value) closeEditor()
  displayKind.value = kind
  ensureSourceLoaded(kind)
}

async function ensureSourceLoaded(kind: SourceKind = displayKind.value): Promise<void> {
  const cache = kind === 'arm' ? armSource : source
  if (cache.value) {
    sourceLoadState.value = 'loaded'
    return
  }
  sourceLoadState.value = 'loading'
  try {
    await loadSourceForKind(kind)
    sourceLoadState.value = 'loaded'
  } catch {
    sourceLoadState.value = 'error'
  }
}

let lazyObserver: IntersectionObserver | null = null

onMounted(() => {
  const target = rootElement.value
  if (!target) return

  const trigger = (entries: IntersectionObserverEntry[]) => {
    if (entries.some((entry) => entry.isIntersecting)) {
      lazyObserver?.disconnect()
      lazyObserver = null
      ensureSourceLoaded('default')
    }
  }

  if (typeof IntersectionObserver === 'undefined') {
    ensureSourceLoaded('default')
    return
  }

  lazyObserver = new IntersectionObserver(trigger, { rootMargin: '256px' })
  lazyObserver.observe(target)
})

onBeforeUnmount(() => {
  lazyObserver?.disconnect()
  lazyObserver = null
})
</script>
