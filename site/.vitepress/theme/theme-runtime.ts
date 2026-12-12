import { computed, markRaw, onMounted, reactive, ref, shallowReactive, type Component } from 'vue'
import tamcppManifestJson from './tamcpp.theme.json'
import {
  DEFAULT_THEME_COLOR_DARK,
  DEFAULT_THEME_COLOR_LIGHT,
  DEFAULT_THEME_ID,
  THEME_STORAGE_KEY,
  THEME_VARS_SNAPSHOT_PREFIX,
} from '../config/head'
import {
  renderThemeTokenCss,
  resolveThemeComponentConfig,
  resolveThemeCssVariables,
  scopeThemeStyleCss,
  validateThemeManifest,
  validateThemeStyleCss,
  type ThemeComponentName,
  type ThemeComponentsConfig,
  type ThemeManifest,
} from './theme-schema'

export type CodeBlockEnhancer = (block: HTMLElement) => void | (() => void)

export interface ThemeBehaviorContext {
  isDark(): boolean
  onAppearanceChange(fn: (dark: boolean) => void): () => void
  onRouteChange(fn: (href: string) => void): () => void
  registerCodeEnhancer(fn: CodeBlockEnhancer): () => void
  override(name: ThemeComponentName, component: Component): () => void
}

export interface ThemeBehaviorModule {
  setup?: (ctx: ThemeBehaviorContext) => void
  teardown?: () => void
}

export interface RegisteredThemePack {
  manifest: ThemeManifest
  styleCss?: string
  /** 包内相对路径（如 assets/cover-light.svg）到可访问 URL（如 blob: 或静态路径）的映射 */
  assets?: Record<string, string>
  scriptModule?: ThemeBehaviorModule
  hasScript?: boolean
  builtin?: boolean
}

const DEFAULT_MANIFEST = tamcppManifestJson as ThemeManifest
const RUNTIME_STYLE_ID = 'vp-theme-runtime-style'

const packs = reactive<Map<string, RegisteredThemePack>>(new Map())
const activeThemeId = ref<string>(DEFAULT_THEME_ID)
const isDarkRef = ref<boolean>(false)
const themeRevision = ref<number>(0)
const componentOverrides = shallowReactive<Partial<Record<ThemeComponentName, Component>>>({})

const appearanceListeners = new Set<(dark: boolean) => void>()
const themeChangeListeners = new Set<(themeId: string, dark: boolean) => void>()
const activeRouteListeners = new Set<(href: string) => void>()
const activeCodeEnhancers = new Set<CodeBlockEnhancer>()
const codeEnhancerCleanups: Array<() => void> = []
const activeThemeDisposers: Array<() => void> = []
const appliedInlineVarNames = new Set<string>()

let initialized = false
let appearanceObserver: MutationObserver | null = null

function ensureDefaultThemeRegistered(): void {
  if (!packs.has(DEFAULT_THEME_ID)) {
    packs.set(DEFAULT_THEME_ID, {
      manifest: DEFAULT_MANIFEST,
      builtin: true,
    })
  }
}

ensureDefaultThemeRegistered()

function readDomDark(): boolean {
  if (typeof document === 'undefined') return false
  return document.documentElement.classList.contains('dark')
}

function getBaseManifest(manifest: ThemeManifest): ThemeManifest | undefined {
  if (!manifest.extends) return undefined
  return packs.get(manifest.extends)?.manifest ?? (manifest.extends === DEFAULT_THEME_ID ? DEFAULT_MANIFEST : undefined)
}

function clearAppliedInlineVars(): void {
  if (typeof document === 'undefined') return
  const rootStyle = document.documentElement.style
  for (const name of appliedInlineVarNames) {
    rootStyle.removeProperty(name)
  }
  appliedInlineVarNames.clear()
}

function removeRuntimeStyleTag(): void {
  if (typeof document === 'undefined') return
  document.getElementById(RUNTIME_STYLE_ID)?.remove()
}

function injectThemeStyleTag(pack: RegisteredThemePack): void {
  if (typeof document === 'undefined') return
  removeRuntimeStyleTag()
  if (pack.manifest.id === DEFAULT_THEME_ID) return

  const vars = resolveThemeCssVariables(pack.manifest, getBaseManifest(pack.manifest))
  const tokenCss = renderThemeTokenCss(vars, pack.manifest.id)
  const extraCss = pack.styleCss ? scopeThemeStyleCss(pack.styleCss, pack.manifest.id) : ''
  const combined = [tokenCss, extraCss].filter(Boolean).join('\n')
  if (!combined.trim()) return

  const styleEl = document.createElement('style')
  styleEl.id = RUNTIME_STYLE_ID
  styleEl.setAttribute('data-theme-id', pack.manifest.id)
  styleEl.textContent = combined
  document.head.appendChild(styleEl)
}

function persistThemeSnapshot(pack: RegisteredThemePack): void {
  if (typeof localStorage === 'undefined') return
  try {
    localStorage.setItem(THEME_STORAGE_KEY, pack.manifest.id)
    if (pack.manifest.id !== DEFAULT_THEME_ID) {
      const vars = resolveThemeCssVariables(pack.manifest, getBaseManifest(pack.manifest))
      localStorage.setItem(
        `${THEME_VARS_SNAPSHOT_PREFIX}${pack.manifest.id}`,
        JSON.stringify(vars),
      )
    }
  } catch {
    // 无痕模式或存储配额满时静默降级
  }
}

function resolveThemeColor(pack: RegisteredThemePack, dark: boolean): string {
  const mode = dark ? pack.manifest.modes.dark : pack.manifest.modes.light
  if (mode.themeColor) return mode.themeColor
  if (mode.colors?.bg) return mode.colors.bg
  const base = getBaseManifest(pack.manifest)
  if (base) {
    const baseMode = dark ? base.modes.dark : base.modes.light
    if (baseMode.themeColor) return baseMode.themeColor
    if (baseMode.colors?.bg) return baseMode.colors.bg
  }
  return dark ? DEFAULT_THEME_COLOR_DARK : DEFAULT_THEME_COLOR_LIGHT
}

export function updateMetaThemeColor(pack?: RegisteredThemePack, dark = isDarkRef.value): void {
  if (typeof document === 'undefined') return
  const target = pack ?? packs.get(activeThemeId.value) ?? packs.get(DEFAULT_THEME_ID)!
  const color = resolveThemeColor(target, dark)
  const metas = Array.from(document.querySelectorAll<HTMLMetaElement>('meta[name="theme-color"]'))
  if (metas.length === 0) {
    const meta = document.createElement('meta')
    meta.name = 'theme-color'
    meta.content = color
    document.head.appendChild(meta)
    return
  }
  // 当前生效的主题色同步写进主 meta，同时保留对应亮暗槽位一致
  for (const meta of metas) {
    const slot = meta.getAttribute('data-theme-color')
    if (slot === 'light') {
      meta.content = resolveThemeColor(target, false)
      if (!dark) meta.removeAttribute('media')
      else meta.setAttribute('media', '(prefers-color-scheme: light)')
    } else if (slot === 'dark') {
      meta.content = resolveThemeColor(target, true)
      if (dark) meta.removeAttribute('media')
      else meta.setAttribute('media', '(prefers-color-scheme: dark)')
    } else {
      meta.content = color
    }
  }
}

function runCodeEnhancers(): void {
  if (typeof document === 'undefined' || activeCodeEnhancers.size === 0) return
  clearCodeEnhancerCleanups()
  const blocks = document.querySelectorAll<HTMLElement>('.vp-doc div[class*="language-"]')
  blocks.forEach((block) => {
    for (const enhancer of activeCodeEnhancers) {
      try {
        const dispose = enhancer(block)
        if (typeof dispose === 'function') codeEnhancerCleanups.push(dispose)
      } catch (e) {
        console.error('[theme-runtime] code enhancer 抛错', e)
      }
    }
  })
}

function clearCodeEnhancerCleanups(): void {
  while (codeEnhancerCleanups.length > 0) {
    const fn = codeEnhancerCleanups.pop()
    try { fn?.() } catch {}
  }
}

function teardownCurrentThemeBehavior(prevPack: RegisteredThemePack | undefined): void {
  if (prevPack?.scriptModule?.teardown) {
    try {
      prevPack.scriptModule.teardown()
    } catch (e) {
      console.error(`[theme-runtime] 主题 ${prevPack.manifest.id} teardown 抛错`, e)
    }
  }
  while (activeThemeDisposers.length > 0) {
    const dispose = activeThemeDisposers.pop()
    try { dispose?.() } catch {}
  }
  clearCodeEnhancerCleanups()
  activeCodeEnhancers.clear()
  activeRouteListeners.clear()
  for (const key of Object.keys(componentOverrides) as ThemeComponentName[]) {
    delete componentOverrides[key]
  }
}

function createBehaviorContext(): ThemeBehaviorContext {
  return {
    isDark: () => isDarkRef.value,
    onAppearanceChange(fn) {
      appearanceListeners.add(fn)
      const dispose = () => { appearanceListeners.delete(fn) }
      activeThemeDisposers.push(dispose)
      return dispose
    },
    onRouteChange(fn) {
      activeRouteListeners.add(fn)
      const dispose = () => { activeRouteListeners.delete(fn) }
      activeThemeDisposers.push(dispose)
      return dispose
    },
    registerCodeEnhancer(fn) {
      activeCodeEnhancers.add(fn)
      runCodeEnhancers()
      const dispose = () => { activeCodeEnhancers.delete(fn) }
      activeThemeDisposers.push(dispose)
      return dispose
    },
    override(name, component) {
      componentOverrides[name] = markRaw(component)
      const dispose = () => {
        if (componentOverrides[name] === component) delete componentOverrides[name]
      }
      activeThemeDisposers.push(dispose)
      return dispose
    },
  }
}

function notifyThemeChanged(): void {
  themeRevision.value++
  for (const fn of themeChangeListeners) {
    try { fn(activeThemeId.value, isDarkRef.value) } catch (e) {
      console.error('[theme-runtime] themeChange listener 抛错', e)
    }
  }
}

/** 注册一份主题包（会过清单与 style.css 校验） */
export function registerThemePack(pack: RegisteredThemePack): void {
  ensureDefaultThemeRegistered()
  const manifestCheck = validateThemeManifest(pack.manifest, {
    availableAssets: pack.assets ? Object.keys(pack.assets) : undefined,
  })
  if (!manifestCheck.valid) {
    const msg = manifestCheck.issues.map(i => `${i.field}: ${i.message}`).join(', ')
    throw new Error(`主题清单校验失败: ${msg}`)
  }
  if (pack.styleCss) {
    const styleIssues = validateThemeStyleCss(pack.styleCss)
    if (styleIssues.length > 0) {
      const msg = styleIssues.map(i => i.message).join(', ')
      throw new Error(`主题样式校验失败: ${msg}`)
    }
  }
  packs.set(pack.manifest.id, pack)
}

/** 卸载主题包；如果正在使用则自动回退到 TAMCPP 默认主题 */
export function unregisterThemePack(themeId: string): boolean {
  if (themeId === DEFAULT_THEME_ID || !packs.has(themeId)) return false
  const wasActive = activeThemeId.value === themeId
  if (wasActive) {
    setActiveTheme(DEFAULT_THEME_ID)
  }
  packs.delete(themeId)
  if (typeof localStorage !== 'undefined') {
    try { localStorage.removeItem(`${THEME_VARS_SNAPSHOT_PREFIX}${themeId}`) } catch {}
  }
  return true
}

/**
 * 切换当前主题，按四步顺序执行：
 * 1. 写 localStorage（vp-theme 与变量快照）
 * 2. 改 <html> 的 data-theme 并切换 scoped 样式
 * 3. 调用旧主题 teardown()，再调用新主题 setup(ctx)
 * 4. 更新 <meta name="theme-color">
 */
export function setActiveTheme(themeId: string): boolean {
  ensureDefaultThemeRegistered()
  const nextPack = packs.get(themeId)
  if (!nextPack) return false

  const prevPack = packs.get(activeThemeId.value)

  // 1. 持久化选择与快照
  persistThemeSnapshot(nextPack)

  // 2. 更新 DOM 属性与作用域样式（清掉首屏脚本可能写上的临时内联变量）
  clearAppliedInlineVars()
  if (typeof document !== 'undefined') {
    document.documentElement.dataset.theme = nextPack.manifest.id
    injectThemeStyleTag(nextPack)
  }
  activeThemeId.value = nextPack.manifest.id

  // 3. 行为层 teardown -> setup
  teardownCurrentThemeBehavior(prevPack)
  if (nextPack.scriptModule?.setup) {
    try {
      nextPack.scriptModule.setup(createBehaviorContext())
    } catch (e) {
      console.error(`[theme-runtime] 主题 ${nextPack.manifest.id} setup 抛错`, e)
    }
  }

  // 4. 更新 <meta name="theme-color">
  updateMetaThemeColor(nextPack, isDarkRef.value)
  notifyThemeChanged()
  return true
}

/** 订阅亮暗变化（全局，不随单个主题 teardown 销毁；供 Mermaid / CodeMirror 等站点基础设施用） */
export function subscribeThemeChange(fn: (themeId: string, dark: boolean) => void): () => void {
  themeChangeListeners.add(fn)
  return () => { themeChangeListeners.delete(fn) }
}

/** 启动主题运行时（在 theme/index.ts 的 setup() 中调用） */
export function setupThemeRuntime(
  subscribeRouteChange?: (fn: (href: string) => void) => () => void,
): void {
  ensureDefaultThemeRegistered()
  if (typeof window === 'undefined') return

  if (!initialized) {
    initialized = true
    subscribeRouteChange?.((href) => {
      for (const fn of activeRouteListeners) {
        try { fn(href) } catch (e) { console.error('[theme-runtime] route listener 抛错', e) }
      }
      runCodeEnhancers()
    })
  }

  onMounted(() => {
    isDarkRef.value = readDomDark()

    // 采集首屏脚本可能写入的临时内联 CSS 变量，切换回默认主题时能清理干净
    const inlineStyle = document.documentElement.style
    for (let i = 0; i < inlineStyle.length; i++) {
      const prop = inlineStyle[i]
      if (prop.startsWith('--') && !prop.startsWith('--vp-sidebar-width') && !prop.startsWith('--vp-aside-width')) {
        appliedInlineVarNames.add(prop)
      }
    }

    // 恢复已保存的主题（未注册时自动回退到 TAMCPP）
    let desired = DEFAULT_THEME_ID
    try {
      const saved = localStorage.getItem(THEME_STORAGE_KEY)
      if (saved && packs.has(saved)) desired = saved
    } catch {}
    setActiveTheme(desired)

    // 监听 <html>.dark 变化，同步亮暗状态与 <meta name="theme-color">
    if (!appearanceObserver) {
      appearanceObserver = new MutationObserver(() => {
        const nextDark = readDomDark()
        if (nextDark === isDarkRef.value) return
        isDarkRef.value = nextDark
        updateMetaThemeColor(undefined, nextDark)
        for (const fn of appearanceListeners) {
          try { fn(nextDark) } catch (e) { console.error('[theme-runtime] appearance listener 抛错', e) }
        }
        notifyThemeChanged()
      })
      appearanceObserver.observe(document.documentElement, {
        attributes: true,
        attributeFilter: ['class'],
      })
    }
  })
}

// ── Composable & 主题组件读取接口 ──────────────────────────────────────

export function useThemeRuntime() {
  ensureDefaultThemeRegistered()
  const themes = computed(() => Array.from(packs.values()))
  const activePack = computed(() => packs.get(activeThemeId.value) ?? packs.get(DEFAULT_THEME_ID)!)
  return {
    themes,
    activeThemeId,
    activePack,
    isDark: isDarkRef,
    themeRevision,
    setActiveTheme,
    registerThemePack,
    unregisterThemePack,
  }
}

export function useThemeComponentOverride(name: ThemeComponentName) {
  return computed<Component | null>(() => componentOverrides[name] ?? null)
}

export function useThemeComponentConfig<K extends ThemeComponentName>(name: K) {
  ensureDefaultThemeRegistered()
  return computed(() => {
    const pack = packs.get(activeThemeId.value) ?? packs.get(DEFAULT_THEME_ID)!
    const mode = isDarkRef.value ? 'dark' : 'light'
    const base = getBaseManifest(pack.manifest)
    const baseCfg = base ? resolveThemeComponentConfig(base, mode, name) : {}
    const ownCfg = resolveThemeComponentConfig(pack.manifest, mode, name)
    const merged = { ...baseCfg, ...ownCfg } as NonNullable<ThemeComponentsConfig[K]>

    // 若配置含 image 相对路径且 pack.assets 里提供了映射 URL，则自动解析
    if ('image' in merged && typeof merged.image === 'string' && pack.assets?.[merged.image]) {
      return { ...merged, image: pack.assets[merged.image] }
    }
    return merged
  })
}

/** 供 shiki.ts 读取当前主题的代码高亮主题名 */
export function getActiveCodeBlockShikiThemes(): { light: string; dark: string } {
  ensureDefaultThemeRegistered()
  const pack = packs.get(activeThemeId.value) ?? packs.get(DEFAULT_THEME_ID)!
  const cfg = resolveThemeComponentConfig(pack.manifest, isDarkRef.value ? 'dark' : 'light', 'code-block')
  return {
    light: cfg.shikiLight ?? 'article-light',
    dark: cfg.shikiDark ?? 'article-dark',
  }
}

/** 仅供单元测试重置模块级状态 */
export function resetThemeRuntimeForTests(): void {
  teardownCurrentThemeBehavior(packs.get(activeThemeId.value))
  packs.clear()
  ensureDefaultThemeRegistered()
  activeThemeId.value = DEFAULT_THEME_ID
  isDarkRef.value = false
  themeRevision.value = 0
  appearanceListeners.clear()
  themeChangeListeners.clear()
  clearAppliedInlineVars()
  removeRuntimeStyleTag()
  appearanceObserver?.disconnect()
  appearanceObserver = null
  initialized = false
}
