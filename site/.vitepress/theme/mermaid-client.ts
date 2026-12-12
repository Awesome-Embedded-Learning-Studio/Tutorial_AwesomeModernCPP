import { nextTick, onMounted } from 'vue'
import { subscribeAfterRouteChange } from './router-hooks'
import { openMermaidLightbox } from './mermaid-lightbox'
import { subscribeThemeChange } from './theme-runtime'

// mermaid 的 API 形状(只取我们用到的两个方法),避免依赖整包类型
type MermaidApi = {
  initialize: (config: Record<string, unknown>) => void
  render: (id: string, text: string) => Promise<{ svg: string; bindFunctions?: (el: Element) => void }>
}

// 模块级加载缓存：只动态 import 一次；每次切换亮暗或主题时按最新 CSS 变量重新 initialize。
let mermaidPromise: Promise<MermaidApi> | null = null
let lastThemeSignature = ''

function readCssVar(name: string, fallback: string): string {
  if (typeof document === 'undefined') return fallback
  const val = getComputedStyle(document.documentElement).getPropertyValue(name).trim()
  return val || fallback
}

function buildMermaidConfig() {
  const darkMode = typeof document !== 'undefined' && document.documentElement.classList.contains('dark')
  const bg = readCssVar('--vp-c-bg', darkMode ? '#17120E' : '#FCFAF6')
  const bgSoft = readCssVar('--vp-c-bg-soft', darkMode ? '#1F1812' : '#F4F0E9')
  const bgElv = readCssVar('--vp-c-bg-elv', darkMode ? '#241C15' : '#FFFDF9')
  const text1 = readCssVar('--vp-c-text-1', darkMode ? '#E8D8CA' : '#2A2420')
  const text2 = readCssVar('--vp-c-text-2', darkMode ? '#B5A89E' : '#5C524A')
  const border = readCssVar('--vp-c-border', darkMode ? '#3D3225' : '#D6CDBF')
  const divider = readCssVar('--vp-c-divider', darkMode ? '#33291F' : '#E0D8CC')
  const brand = readCssVar('--vp-c-brand-1', darkMode ? '#60A5FA' : '#2563EB')

  const themeVariables = {
    darkMode,
    fontSize: '15px',
    fontFamily: readCssVar('--vp-font-family', 'sans-serif'),
    background: bg,
    mainBkg: bgElv,
    primaryColor: bgSoft,
    primaryTextColor: text1,
    primaryBorderColor: brand,
    secondaryColor: bgElv,
    secondaryTextColor: text1,
    secondaryBorderColor: border,
    tertiaryColor: bgSoft,
    tertiaryTextColor: text2,
    tertiaryBorderColor: divider,
    lineColor: text2,
    textColor: text1,
    nodeBkg: bgElv,
    nodeBorder: border,
    clusterBkg: bgSoft,
    clusterBorder: divider,
    edgeLabelBackground: bg,
    actorBkg: bgElv,
    actorBorder: brand,
    actorTextColor: text1,
    signalColor: text2,
    signalTextColor: text1,
    labelBoxBkgColor: bgSoft,
    labelBoxBorderColor: border,
    labelTextColor: text1,
    noteBkgColor: bgSoft,
    noteBorderColor: border,
    noteTextColor: text1,
  }

  return {
    signature: `${darkMode ? 'dark' : 'light'}|${bg}|${bgSoft}|${text1}|${border}|${brand}`,
    config: {
      startOnLoad: false,
      securityLevel: 'loose',
      theme: 'base',
      darkMode,
      flowchart: {
        htmlLabels: true,
        nodeSpacing: 50,
        rankSpacing: 50,
        padding: 15,
      },
      themeVariables,
    },
  }
}

function loadMermaid(): Promise<MermaidApi> {
  if (typeof window === 'undefined') return Promise.reject(new Error('SSR 环境不加载 mermaid'))
  if (!mermaidPromise) {
    // 动态 import → Vite 把 mermaid 打进客户端异步 chunk(同源 + hash 缓存,离线/被墙都能渲染);
    // config 里的 ssr.external: ['mermaid'] 让 SSR build 不求值 mermaid,运行时 onMounted 才取。
    mermaidPromise = import('mermaid').then((mod) => {
      return (mod as { default?: MermaidApi }).default ?? (mod as unknown as MermaidApi)
    })
  }
  return mermaidPromise
}

async function renderMermaidDiagrams(forceRerender = false) {
  if (typeof window === 'undefined') return

  const selector = forceRerender
    ? '.mermaid-diagram[data-mermaid]'
    : '.mermaid-diagram[data-rendered="false"]'

  await nextTick()
  await new Promise<void>((r) => requestAnimationFrame(() => r()))

  const nodes = Array.from(document.querySelectorAll<HTMLElement>(selector))
  if (nodes.length === 0) return

  let mermaid: MermaidApi
  try {
    mermaid = await loadMermaid()
  } catch (e) {
    console.error('[mermaid] 运行时加载失败', e)
    return
  }

  const { signature, config } = buildMermaidConfig()
  if (forceRerender || signature !== lastThemeSignature) {
    mermaid.initialize(config)
    lastThemeSignature = signature
  }

  for (let i = 0; i < nodes.length; i++) {
    const el = nodes[i]
    const raw = el.dataset.mermaid
    if (!raw) continue
    if (!forceRerender && el.dataset.rendered !== 'false') continue

    const source = decodeURIComponent(raw)
    const id = `mermaid-${Date.now()}-${i}-${Math.random().toString(36).slice(2, 8)}`

    try {
      const { svg } = await mermaid.render(id, source)
      el.innerHTML = svg
      el.dataset.rendered = 'true'
      attachMaximize(el, source)
    } catch {
      el.dataset.rendered = 'error'
      el.innerHTML = `<pre class="mermaid-error">${escapeHtml(source)}</pre>`
    }
  }
}

function escapeHtml(s: string) {
  return s.replaceAll('&', '&amp;').replaceAll('<', '&lt;').replaceAll('>', '&gt;')
    .replaceAll('"', '&quot;').replaceAll("'", '&#39;')
}

// ── maximize 按钮:每张图都挂(跟 GitHub 一样,所有图都可缩放),点开进全屏模态 ──

// Feather maximize-2 图标(四角向外箭头),currentColor 随主题。
const MAXIMIZE_ICON =
  '<svg viewBox="0 0 24 24" width="15" height="15" fill="none" stroke="currentColor" ' +
  'stroke-width="2" stroke-linecap="round" stroke-linejoin="round" aria-hidden="true">' +
  '<polyline points="15 3 21 3 21 9"/><polyline points="9 21 3 21 3 15"/>' +
  '<line x1="21" y1="3" x2="14" y2="10"/><line x1="3" y1="21" x2="10" y2="14"/></svg>'

function attachMaximize(el: HTMLElement, source: string) {
  const svg = el.querySelector('svg')
  if (!svg) return
  el.classList.add('mermaid-diagram--zoomable')

  const btn = document.createElement('button')
  btn.type = 'button'
  btn.className = 'mermaid-maximize-btn'
  btn.setAttribute('aria-label', '放大查看图表')
  btn.title = '放大查看图表'
  btn.innerHTML = MAXIMIZE_ICON
  btn.addEventListener('click', () => {
    openMermaidLightbox({ svg, source, trigger: btn })
  })
  el.appendChild(btn)
}

export function setupMermaid() {
  // 用订阅器而非直接赋值 router.onAfterRouteChange:后者是单值属性,
  // 会被 ReadingProgress 等组件覆盖,导致 SPA 跳转后 mermaid 不渲染。
  // .catch 治「静默失败」:之前 onMounted 调用没接住 reject,加载失败时图直接消失无痕。
  onMounted(() => renderMermaidDiagrams().catch((e) => console.error('[mermaid] onMounted 渲染失败', e)))
  subscribeAfterRouteChange(() => renderMermaidDiagrams().catch((e) => console.error('[mermaid] 路由切换渲染失败', e)))
  subscribeThemeChange(() => {
    renderMermaidDiagrams(true).catch((e) => console.error('[mermaid] 主题切换重绘失败', e))
  })
}
