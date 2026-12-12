/**
 * 站点主题包清单规范、校验器与 CSS 变量生成器。
 *
 * 纯 TypeScript、零 Node.js 依赖：构建期生成脚本（scripts/build_theme_tokens.ts）
 * 与浏览器运行时（theme-runtime.ts）共用同一份校验与解析逻辑。
 */

export const SUPPORTED_THEME_FORMAT = 1

export const REQUIRED_COLOR_ROLES = [
  'bg',
  'text1',
  'border',
  'link',
  'button',
  'accent',
  'success',
  'warning',
  'danger',
] as const

export type RequiredColorRole = (typeof REQUIRED_COLOR_ROLES)[number]

export const THEME_COMPONENT_NAMES = [
  'cover-art',
  'progress-segments',
  'reading-progress',
  'hero-visual',
  'code-block',
] as const

export type ThemeComponentName = (typeof THEME_COMPONENT_NAMES)[number]

export type ProgressSegmentsVariant = 'segments' | 'bar' | 'slots'
export type ReadingProgressVariant = 'line' | 'segments'

export interface ThemeFontEntry {
  family: string
  file?: string
}

export interface ThemeFontsConfig {
  body?: ThemeFontEntry | string
  mono?: ThemeFontEntry | string
}

export interface ThemeShapeConfig {
  cardRadius?: string
  buttonRadius?: string
  borderWidth?: string
}

export interface ThemeCoverArtConfig {
  image?: string
}

export interface ThemeProgressSegmentsConfig {
  variant?: ProgressSegmentsVariant
}

export interface ThemeReadingProgressConfig {
  variant?: ReadingProgressVariant
}

export interface ThemeHeroVisualConfig {
  image?: string
}

export interface ThemeCodeBlockConfig {
  shikiLight?: string
  shikiDark?: string
}

export interface ThemeComponentsConfig {
  'cover-art'?: ThemeCoverArtConfig
  'progress-segments'?: ThemeProgressSegmentsConfig
  'reading-progress'?: ThemeReadingProgressConfig
  'hero-visual'?: ThemeHeroVisualConfig
  'code-block'?: ThemeCodeBlockConfig
}

export interface ThemeModeTokens {
  colors?: Record<string, string>
  /** 浏览器地址栏 theme-color；未填时回退到 colors.bg */
  themeColor?: string
  fonts?: ThemeFontsConfig
  shape?: ThemeShapeConfig
  components?: ThemeComponentsConfig
  /** 站点级 CSS 变量声明（以 -- 开头，开放集合，供默认主题与进阶主题精确覆盖） */
  variables?: Record<string, string>
}

export interface ThemeCommonConfig {
  fonts?: ThemeFontsConfig
  shape?: ThemeShapeConfig
  components?: ThemeComponentsConfig
  /** 亮暗共用 CSS 变量（如始终深色的终端/编辑器色板） */
  variables?: Record<string, string>
}

export interface ThemeManifest {
  format: number
  id: string
  name: string
  version: string
  extends?: string
  common?: ThemeCommonConfig
  modes: {
    light: ThemeModeTokens
    dark: ThemeModeTokens
  }
}

export interface ThemeValidationIssue {
  field: string
  message: string
}

export interface ThemeValidationResult {
  valid: boolean
  issues: ThemeValidationIssue[]
}

export interface ResolvedThemeVariables {
  light: Record<string, string>
  dark: Record<string, string>
}

/** 禁止导入主题的 style.css 覆盖的读者布局设置变量 */
export const FORBIDDEN_THEME_CSS_VARS = [
  '--vp-layout-max-width',
  '--vp-sidebar-width',
  '--vp-aside-width',
] as const

/** 标准语义颜色角色到全站 CSS 变量的映射 */
export const COLOR_ROLE_TO_CSS_VARS: Record<string, readonly string[]> = {
  bg: ['--vp-c-bg'],
  bgSoft: ['--vp-c-bg-soft'],
  bgSoftUp: ['--vp-c-bg-soft-up'],
  bgElv: ['--vp-c-bg-elv'],
  bgAlt: ['--vp-c-bg-alt'],
  text1: ['--vp-c-text-1'],
  text2: ['--vp-c-text-2'],
  text3: ['--vp-c-text-3'],
  divider: ['--vp-c-divider'],
  border: ['--vp-c-border'],
  link: ['--vp-c-brand-1'],
  linkHover: ['--vp-c-brand-2'],
  linkSoft: ['--vp-c-brand-soft'],
  button: ['--tp-button-bg', '--weekly-primary-bg'],
  buttonHover: ['--tp-button-bg-hover', '--weekly-primary-bg-hover'],
  buttonText: ['--tp-button-text', '--weekly-primary-text'],
  accent: ['--tp-accent', '--weekly-amber'],
  accentSoft: ['--tp-accent-soft', '--weekly-amber-soft'],
  success: ['--tp-success', '--weekly-success'],
  warning: ['--tp-warning'],
  danger: ['--tp-danger'],
}

const THEME_ID_RE = /^[a-z0-9][a-z0-9-]{0,63}$/
const CSS_VAR_NAME_RE = /^--[a-zA-Z0-9_-]+$/
const HEX_COLOR_RE = /^#(?:[0-9a-fA-F]{3}|[0-9a-fA-F]{4}|[0-9a-fA-F]{6}|[0-9a-fA-F]{8})$/
const FUNC_COLOR_RE = /^(?:rgba?|hsla?|oklch|oklab|lch|lab|color-mix)\([^;{}<>]*\)$/i
const CSS_VAR_REF_RE = /^var\(--[a-zA-Z0-9_-]+(?:\s*,\s*[^;{}<>]+)?\)$/
const NAMED_SAFE_COLORS = new Set(['transparent', 'currentcolor', 'inherit', 'white', 'black'])

export function isValidColorValue(value: unknown): value is string {
  if (typeof value !== 'string') return false
  const trimmed = value.trim()
  if (!trimmed || trimmed.length > 256 || /[;{}<>]/.test(trimmed)) return false
  if (HEX_COLOR_RE.test(trimmed)) return true
  if (FUNC_COLOR_RE.test(trimmed)) return true
  if (CSS_VAR_REF_RE.test(trimmed)) return true
  if (NAMED_SAFE_COLORS.has(trimmed.toLowerCase())) return true
  return false
}

export function isSafeAssetPath(assetPath: unknown): assetPath is string {
  if (typeof assetPath !== 'string') return false
  const trimmed = assetPath.trim()
  if (!trimmed || trimmed.length > 260) return false
  if (trimmed.startsWith('/') || trimmed.startsWith('\\')) return false
  if (/^[a-zA-Z][a-zA-Z0-9+.-]*:/.test(trimmed)) return false
  if (trimmed.includes('\\') || trimmed.includes('\0')) return false
  const segments = trimmed.split('/')
  if (segments.some(seg => seg === '' || seg === '.' || seg === '..')) return false
  return true
}

function isPlainObject(v: unknown): v is Record<string, unknown> {
  return !!v && typeof v === 'object' && !Array.isArray(v)
}

function validateFontConfig(
  fonts: unknown,
  prefix: string,
  issues: ThemeValidationIssue[],
  availableAssets?: Set<string>,
): void {
  if (fonts === undefined) return
  if (!isPlainObject(fonts)) {
    issues.push({ field: prefix, message: 'fonts 必须是对象' })
    return
  }
  for (const slot of ['body', 'mono'] as const) {
    const entry = fonts[slot]
    if (entry === undefined) continue
    if (typeof entry === 'string') {
      if (!entry.trim()) issues.push({ field: `${prefix}.${slot}`, message: '字体栈不能为空' })
      continue
    }
    if (!isPlainObject(entry) || typeof entry.family !== 'string' || !entry.family.trim()) {
      issues.push({ field: `${prefix}.${slot}`, message: '字体项必须提供非空 family' })
      continue
    }
    if (entry.file !== undefined) {
      if (!isSafeAssetPath(entry.file)) {
        issues.push({ field: `${prefix}.${slot}.file`, message: `非法的资产路径: ${String(entry.file)}` })
      } else if (availableAssets && !availableAssets.has(entry.file)) {
        issues.push({ field: `${prefix}.${slot}.file`, message: `包内缺少资产文件: ${entry.file}` })
      }
    }
  }
}

function validateShapeConfig(shape: unknown, prefix: string, issues: ThemeValidationIssue[]): void {
  if (shape === undefined) return
  if (!isPlainObject(shape)) {
    issues.push({ field: prefix, message: 'shape 必须是对象' })
    return
  }
  for (const key of ['cardRadius', 'buttonRadius', 'borderWidth'] as const) {
    const val = shape[key]
    if (val === undefined) continue
    if (typeof val !== 'string' || !val.trim() || /[;{}<>]/.test(val)) {
      issues.push({ field: `${prefix}.${key}`, message: 'shape 字段必须为安全 CSS 长度字符串' })
    }
  }
}

function validateVariablesMap(vars: unknown, prefix: string, issues: ThemeValidationIssue[]): void {
  if (vars === undefined) return
  if (!isPlainObject(vars)) {
    issues.push({ field: prefix, message: 'variables 必须是对象' })
    return
  }
  for (const [k, v] of Object.entries(vars)) {
    if (!CSS_VAR_NAME_RE.test(k)) {
      issues.push({ field: `${prefix}.${k}`, message: `无效的 CSS 变量名: ${k}` })
      continue
    }
    if ((FORBIDDEN_THEME_CSS_VARS as readonly string[]).includes(k)) {
      issues.push({ field: `${prefix}.${k}`, message: `主题不允许覆盖读者布局设置变量: ${k}` })
      continue
    }
    if (typeof v !== 'string' || !v.trim() || /[;{}<>]/.test(v)) {
      issues.push({ field: `${prefix}.${k}`, message: `无效的 CSS 变量值: ${String(v)}` })
    }
  }
}

function validateComponentsConfig(
  components: unknown,
  prefix: string,
  allowImages: boolean,
  issues: ThemeValidationIssue[],
  availableAssets?: Set<string>,
): void {
  if (components === undefined) return
  if (!isPlainObject(components)) {
    issues.push({ field: prefix, message: 'components 必须是对象' })
    return
  }
  const allowedNames = new Set<string>(THEME_COMPONENT_NAMES)
  for (const [name, cfg] of Object.entries(components)) {
    if (!allowedNames.has(name)) {
      issues.push({ field: `${prefix}.${name}`, message: `未知的主题组件名: ${name}` })
      continue
    }
    if (!isPlainObject(cfg)) {
      issues.push({ field: `${prefix}.${name}`, message: '组件覆盖项必须是对象' })
      continue
    }
    if (name === 'cover-art' || name === 'hero-visual') {
      if (cfg.image !== undefined) {
        if (!allowImages) {
          issues.push({ field: `${prefix}.${name}.image`, message: '图片覆盖必须写在 modes.light 与 modes.dark 下' })
        } else if (!isSafeAssetPath(cfg.image)) {
          issues.push({ field: `${prefix}.${name}.image`, message: `非法的资产路径: ${String(cfg.image)}` })
        } else if (availableAssets && !availableAssets.has(cfg.image)) {
          issues.push({ field: `${prefix}.${name}.image`, message: `包内缺少资产文件: ${cfg.image}` })
        }
      }
    } else if (name === 'progress-segments') {
      if (cfg.variant !== undefined && !['segments', 'bar', 'slots'].includes(String(cfg.variant))) {
        issues.push({ field: `${prefix}.${name}.variant`, message: `不支持的变体: ${String(cfg.variant)}` })
      }
    } else if (name === 'reading-progress') {
      if (cfg.variant !== undefined && !['line', 'segments'].includes(String(cfg.variant))) {
        issues.push({ field: `${prefix}.${name}.variant`, message: `不支持的变体: ${String(cfg.variant)}` })
      }
    }
  }
}

export function validateThemeManifest(
  input: unknown,
  options?: { availableAssets?: Iterable<string> },
): ThemeValidationResult {
  const issues: ThemeValidationIssue[] = []
  const availableAssets = options?.availableAssets ? new Set(options.availableAssets) : undefined

  if (!isPlainObject(input)) {
    return { valid: false, issues: [{ field: 'root', message: 'theme.json 顶层必须是 JSON 对象' }] }
  }

  if (input.format !== SUPPORTED_THEME_FORMAT) {
    issues.push({
      field: 'format',
      message: `不支持的 format 版本（期望 ${SUPPORTED_THEME_FORMAT}，收到 ${String(input.format)}）`,
    })
  }

  if (typeof input.id !== 'string' || !THEME_ID_RE.test(input.id)) {
    issues.push({ field: 'id', message: 'id 必须为小写字母、数字和连字符组成（1–64 字符）' })
  }

  if (typeof input.name !== 'string' || !input.name.trim()) {
    issues.push({ field: 'name', message: 'name 必须为非空字符串' })
  }

  if (typeof input.version !== 'string' || !input.version.trim()) {
    issues.push({ field: 'version', message: 'version 必须为非空字符串' })
  }

  const hasExtends = input.extends !== undefined
  if (hasExtends) {
    if (typeof input.extends !== 'string' || !THEME_ID_RE.test(input.extends)) {
      issues.push({ field: 'extends', message: 'extends 必须为合法的主题 id' })
    } else if (input.extends === input.id) {
      issues.push({ field: 'extends', message: '主题不能继承自身' })
    }
  }

  if (input.common !== undefined) {
    if (!isPlainObject(input.common)) {
      issues.push({ field: 'common', message: 'common 必须是对象' })
    } else {
      validateFontConfig(input.common.fonts, 'common.fonts', issues, availableAssets)
      validateShapeConfig(input.common.shape, 'common.shape', issues)
      validateComponentsConfig(input.common.components, 'common.components', false, issues, availableAssets)
      validateVariablesMap(input.common.variables, 'common.variables', issues)
    }
  }

  if (!isPlainObject(input.modes)) {
    issues.push({ field: 'modes', message: 'modes 必填，且需包含 light 与 dark' })
  } else {
    for (const mode of ['light', 'dark'] as const) {
      const modeObj = input.modes[mode]
      const prefix = `modes.${mode}`
      if (!isPlainObject(modeObj)) {
        issues.push({ field: prefix, message: `${prefix} 必须是对象` })
        continue
      }
      if (!isPlainObject(modeObj.colors)) {
        issues.push({ field: `${prefix}.colors`, message: `${prefix}.colors 必须是对象` })
      } else {
        if (!hasExtends) {
          for (const role of REQUIRED_COLOR_ROLES) {
            if (!(role in modeObj.colors)) {
              issues.push({ field: `${prefix}.colors.${role}`, message: `缺少必填颜色角色: ${role}` })
            }
          }
        }
        for (const [role, val] of Object.entries(modeObj.colors)) {
          if (!isValidColorValue(val)) {
            issues.push({ field: `${prefix}.colors.${role}`, message: `非法颜色值: ${String(val)}` })
          }
        }
      }
      if (modeObj.themeColor !== undefined && !isValidColorValue(modeObj.themeColor)) {
        issues.push({ field: `${prefix}.themeColor`, message: `非法 themeColor: ${String(modeObj.themeColor)}` })
      }
      validateFontConfig(modeObj.fonts, `${prefix}.fonts`, issues, availableAssets)
      validateShapeConfig(modeObj.shape, `${prefix}.shape`, issues)
      validateComponentsConfig(modeObj.components, `${prefix}.components`, true, issues, availableAssets)
      validateVariablesMap(modeObj.variables, `${prefix}.variables`, issues)
    }
  }

  return { valid: issues.length === 0, issues }
}

/** 校验导入主题包的 style.css，阻止修改读者布局变量与危险外部引用 */
export function validateThemeStyleCss(css: string): ThemeValidationIssue[] {
  const issues: ThemeValidationIssue[] = []
  if (!css || !css.trim()) return issues

  const stripped = css.replace(/\/\*[\s\S]*?\*\//g, '')

  for (const forbidden of FORBIDDEN_THEME_CSS_VARS) {
    const defRe = new RegExp(`${forbidden.replace(/[.*+?^${}()|[\]\\]/g, '\\$&')}\\s*:`, 'i')
    if (defRe.test(stripped)) {
      issues.push({
        field: 'style.css',
        message: `style.css 不允许覆盖读者布局设置变量: ${forbidden}`,
      })
    }
  }

  if (/@import\b/i.test(stripped)) {
    issues.push({ field: 'style.css', message: 'style.css 不允许使用 @import' })
  }

  if (/url\(\s*['"]?\s*(?:https?:|\/\/|javascript:)/i.test(stripped)) {
    issues.push({ field: 'style.css', message: 'style.css 不允许引用外链或脚本协议 url()' })
  }

  if (/expression\s*\(/i.test(stripped)) {
    issues.push({ field: 'style.css', message: 'style.css 包含不安全表达式' })
  }

  return issues
}

function fontFamilyOf(entry: ThemeFontEntry | string | undefined): string | undefined {
  if (!entry) return undefined
  return typeof entry === 'string' ? entry : entry.family
}

function applyModeToVars(
  target: Record<string, string>,
  common: ThemeCommonConfig | undefined,
  mode: ThemeModeTokens | undefined,
): void {
  if (common?.variables) {
    Object.assign(target, common.variables)
  }

  const shape = { ...common?.shape, ...mode?.shape }
  if (shape.cardRadius) target['--tp-card-radius'] = shape.cardRadius
  if (shape.buttonRadius) target['--tp-button-radius'] = shape.buttonRadius
  if (shape.borderWidth) target['--tp-border-width'] = shape.borderWidth

  const bodyFont = fontFamilyOf(mode?.fonts?.body) ?? fontFamilyOf(common?.fonts?.body)
  if (bodyFont) target['--vp-font-family'] = bodyFont

  const monoFont = fontFamilyOf(mode?.fonts?.mono) ?? fontFamilyOf(common?.fonts?.mono)
  if (monoFont) target['--article-code-font'] = monoFont

  if (mode?.colors) {
    for (const [role, value] of Object.entries(mode.colors)) {
      const cssVars = COLOR_ROLE_TO_CSS_VARS[role]
      if (cssVars) {
        for (const varName of cssVars) {
          target[varName] = value
        }
      }
    }
  }

  if (mode?.variables) {
    Object.assign(target, mode.variables)
  }
}

/**
 * 将主题清单（含声明层 extends 继承）解析为亮/暗两组最终 CSS 变量。
 * 若提供 baseManifest 且 manifest.extends === baseManifest.id，先应用基础主题再叠加当前主题。
 */
export function resolveThemeCssVariables(
  manifest: ThemeManifest,
  baseManifest?: ThemeManifest,
): ResolvedThemeVariables {
  const light: Record<string, string> = {}
  const dark: Record<string, string> = {}

  if (manifest.extends && baseManifest && baseManifest.id === manifest.extends) {
    const baseVars = resolveThemeCssVariables(baseManifest)
    Object.assign(light, baseVars.light)
    Object.assign(dark, baseVars.dark)
  }

  applyModeToVars(light, manifest.common, manifest.modes.light)
  // 暗色只在亮色之上覆盖差异项（与原 custom.css 的 :root + .dark 级联一致），
  // 但对直接覆写的暗色角色/变量需要显式落进 dark 表。
  applyModeToVars(dark, undefined, manifest.modes.dark)

  return { light, dark }
}

function formatDeclBlock(selector: string, vars: Record<string, string>): string {
  const entries = Object.entries(vars)
  if (entries.length === 0) return ''
  const body = entries.map(([k, v]) => `  ${k}: ${v};`).join('\n')
  return `${selector} {\n${body}\n}`
}

/**
 * 将亮/暗 CSS 变量表渲染成 CSS 文本。
 * - 默认主题（不传 scopeThemeId）：产出 `:root` 与 `.dark`（只输出与亮色不同的暗色覆盖项，避免冗余）
 * - 导入主题（传 scopeThemeId）：产出 `html[data-theme='<id>']` 与 `html.dark[data-theme='<id>']`
 */
export function renderThemeTokenCss(vars: ResolvedThemeVariables, scopeThemeId?: string): string {
  const lightSel = scopeThemeId ? `html[data-theme='${scopeThemeId}']` : ':root'
  const darkSel = scopeThemeId ? `html.dark[data-theme='${scopeThemeId}']` : '.dark'

  const darkOverrides: Record<string, string> = {}
  for (const [k, v] of Object.entries(vars.dark)) {
    if (vars.light[k] !== v) {
      darkOverrides[k] = v
    }
  }

  const blocks = [
    formatDeclBlock(lightSel, vars.light),
    formatDeclBlock(darkSel, darkOverrides),
  ].filter(Boolean)

  return blocks.join('\n\n') + '\n'
}

/**
 * 给导入主题的 style.css 规则自动加上 `html[data-theme='<id>']` 作用域。
 * 保留 @media / @supports / @keyframes 外壳，仅对普通选择器加前缀。
 */
export function scopeThemeStyleCss(css: string, themeId: string): string {
  if (!css.trim()) return ''
  const prefix = `html[data-theme='${themeId}']`

  const scopeSelectorList = (raw: string): string =>
    raw
      .split(',')
      .map((part) => {
        const s = part.trim()
        if (!s) return ''
        if (s.startsWith(prefix)) return s
        if (s === ':root' || s === 'html') return prefix
        if (s.startsWith('html.dark')) return `${prefix}${s.slice('html'.length)}`
        if (s.startsWith('.dark ')) return `html.dark[data-theme='${themeId}'] ${s.slice('.dark '.length)}`
        if (s === '.dark') return `html.dark[data-theme='${themeId}']`
        return `${prefix} ${s}`
      })
      .filter(Boolean)
      .join(', ')

  // 简易状态机：保留注释、@keyframes/@font-face 原样，递归处理 @media/@supports
  let i = 0
  const len = css.length

  function parseBlock(insideAtRule: boolean): string {
    let out = ''
    while (i < len) {
      if (css[i] === '}' && insideAtRule) {
        i++
        return out
      }
      // 跳过注释
      if (css[i] === '/' && css[i + 1] === '*') {
        const end = css.indexOf('*/', i + 2)
        if (end === -1) { out += css.slice(i); i = len; break }
        out += css.slice(i, end + 2)
        i = end + 2
        continue
      }
      // 空白直接保留
      if (/\s/.test(css[i])) {
        out += css[i++]
        continue
      }
      // @ 规则
      if (css[i] === '@') {
        const start = i
        while (i < len && css[i] !== '{' && css[i] !== ';') i++
        if (i >= len || css[i] === ';') {
          out += css.slice(start, Math.min(len, i + 1))
          i++
          continue
        }
        const header = css.slice(start, i).trim()
        i++ // skip '{'
        if (/^@(?:media|supports|layer)\b/i.test(header)) {
          const inner = parseBlock(true)
          out += `${header} {${inner}}`
        } else {
          // @keyframes / @font-face 等整块保留
          let depth = 1
          const bodyStart = i
          while (i < len && depth > 0) {
            if (css[i] === '{') depth++
            else if (css[i] === '}') depth--
            i++
          }
          out += `${header} {${css.slice(bodyStart, i - 1)}}`
        }
        continue
      }
      // 普通选择器规则
      const selStart = i
      while (i < len && css[i] !== '{' && css[i] !== '}') i++
      if (i >= len || css[i] === '}') {
        out += css.slice(selStart, i)
        if (css[i] === '}' && insideAtRule) { i++; return out }
        break
      }
      const selector = css.slice(selStart, i).trim()
      i++ // skip '{'
      let depth = 1
      const bodyStart = i
      while (i < len && depth > 0) {
        if (css[i] === '{') depth++
        else if (css[i] === '}') depth--
        i++
      }
      const decls = css.slice(bodyStart, i - 1)
      out += `${scopeSelectorList(selector)} {${decls}}`
    }
    return out
  }

  return parseBlock(false)
}

/** 合并 common.components 与当前模式的 components 配置 */
export function resolveThemeComponentConfig<K extends ThemeComponentName>(
  manifest: ThemeManifest,
  mode: 'light' | 'dark',
  name: K,
): NonNullable<ThemeComponentsConfig[K]> {
  const fromCommon = manifest.common?.components?.[name] ?? {}
  const fromMode = manifest.modes[mode]?.components?.[name] ?? {}
  return { ...fromCommon, ...fromMode } as NonNullable<ThemeComponentsConfig[K]>
}
