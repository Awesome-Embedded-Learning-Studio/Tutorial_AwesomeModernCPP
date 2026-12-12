import assert from 'node:assert/strict'
import { readFileSync } from 'node:fs'
import { join, resolve } from 'node:path'
import { fileURLToPath } from 'node:url'
import { describe, it, beforeEach } from 'node:test'
import { parseHTML } from 'linkedom'
import {
  renderThemeTokenCss,
  resolveThemeComponentConfig,
  resolveThemeCssVariables,
  scopeThemeStyleCss,
  validateThemeManifest,
  validateThemeStyleCss,
  type ThemeManifest,
} from './theme-schema'
import {
  getActiveCodeBlockShikiThemes,
  registerThemePack,
  resetThemeRuntimeForTests,
  setActiveTheme,
  subscribeThemeChange,
  unregisterThemePack,
  useThemeComponentConfig,
  useThemeComponentOverride,
  useThemeRuntime,
} from './theme-runtime'
import {
  DEFAULT_THEME_ID,
  THEME_STORAGE_KEY,
  THEME_VARS_SNAPSHOT_PREFIX,
  createSharedHead,
} from '../config/head'

const ROOT = resolve(fileURLToPath(new URL('../../..', import.meta.url)))
const TAMCPP_MANIFEST = JSON.parse(
  readFileSync(join(ROOT, 'site/.vitepress/theme/tamcpp.theme.json'), 'utf8'),
) as ThemeManifest

function installMockBrowser() {
  const { document } = parseHTML(`<!doctype html><html><head>
    <meta name="theme-color" content="#F7F3EC" data-theme-color="light">
    <meta name="theme-color" content="#17120E" media="(prefers-color-scheme: dark)" data-theme-color="dark">
  </head><body><div class="vp-doc"><div class="language-cpp"><pre></pre></div></div></body></html>`)

  const store = new Map<string, string>()
  const mockStorage = {
    getItem: (k: string) => (store.has(k) ? store.get(k)! : null),
    setItem: (k: string, v: string) => { store.set(k, String(v)) },
    removeItem: (k: string) => { store.delete(k) },
    clear: () => { store.clear() },
  }

  ;(globalThis as any).document = document
  ;(globalThis as any).localStorage = mockStorage
  return { document, store }
}

describe('theme-schema', () => {
  it('validates tamcpp.theme.json cleanly and matches original custom.css light/dark tokens', () => {
    const check = validateThemeManifest(TAMCPP_MANIFEST)
    assert.equal(check.valid, true, JSON.stringify(check.issues))

    const vars = resolveThemeCssVariables(TAMCPP_MANIFEST)
    // 核对原 custom.css 的核心亮暗变量逐值一致
    assert.equal(vars.light['--vp-c-brand-1'], '#2563EB')
    assert.equal(vars.light['--vp-c-brand-2'], '#1E40AF')
    assert.equal(vars.light['--vp-c-brand-3'], '#3B82F6')
    assert.equal(vars.light['--vp-c-bg'], '#FCFAF6')
    assert.equal(vars.light['--vp-c-bg-soft'], '#F4F0E9')
    assert.equal(vars.light['--vp-c-bg-elv'], '#FFFDF9')
    assert.equal(vars.light['--vp-c-bg-alt'], '#F4F0E9')
    assert.equal(vars.light['--vp-c-text-1'], '#2A2420')
    assert.equal(vars.light['--vp-c-divider'], '#E0D8CC')
    assert.equal(vars.light['--vp-c-border'], '#D6CDBF')
    assert.equal(vars.light['--term-bg-from'], '#0f172a')
    assert.equal(vars.light['--weekly-amber'], '#a9550b')
    assert.equal(vars.light['--weekly-success'], '#24734a')

    assert.equal(vars.dark['--vp-c-brand-1'], '#60A5FA')
    assert.equal(vars.dark['--vp-c-bg'], '#17120E')
    assert.equal(vars.dark['--vp-c-bg-alt'], '#1D1712')
    assert.equal(vars.dark['--vp-c-text-1'], '#E8D8CA')
    assert.equal(vars.dark['--vp-c-divider'], '#33291F')
    assert.equal(vars.dark['--weekly-amber'], '#f2b45e')
    assert.equal(vars.dark['--weekly-success'], '#70c89b')

    const generated = readFileSync(
      join(ROOT, 'site/.vitepress/theme/generated/tamcpp-tokens.css'),
      'utf8',
    )
    assert.ok(generated.includes(renderThemeTokenCss(vars)))
  })

  it('supports minimal extends theme that overrides only link accent color', () => {
    const minimal: ThemeManifest = {
      format: 1,
      id: 'accent-green',
      name: 'Accent Green',
      version: '0.1.0',
      extends: 'tamcpp',
      modes: {
        light: { colors: { link: '#15803d' } },
        dark: { colors: { link: '#4ade80' } },
      },
    }
    const check = validateThemeManifest(minimal)
    assert.equal(check.valid, true, JSON.stringify(check.issues))

    const vars = resolveThemeCssVariables(minimal, TAMCPP_MANIFEST)
    assert.equal(vars.light['--vp-c-brand-1'], '#15803d')
    assert.equal(vars.light['--vp-c-bg'], '#FCFAF6')
    assert.equal(vars.dark['--vp-c-brand-1'], '#4ade80')
    assert.equal(vars.dark['--vp-c-bg'], '#17120E')

    const css = renderThemeTokenCss(vars, 'accent-green')
    assert.ok(css.includes("html[data-theme='accent-green'] {"))
    assert.ok(css.includes("html.dark[data-theme='accent-green'] {"))
  })

  it('rejects bad format, missing required roles, path traversal, and forbidden layout vars', () => {
    const bad = validateThemeManifest({
      format: 2,
      id: 'Bad_ID',
      name: '',
      version: '',
      common: {
        components: { 'cover-art': { image: 'assets/a.svg' } },
        variables: { '--vp-sidebar-width': '300px' },
      },
      modes: {
        light: {
          colors: { bg: 'not-a-color' },
          components: { 'hero-visual': { image: '../secret.svg' } },
        },
        dark: { colors: {} },
      },
    })
    assert.equal(bad.valid, false)
    const fields = bad.issues.map(i => i.field)
    assert.ok(fields.includes('format'))
    assert.ok(fields.includes('id'))
    assert.ok(fields.includes('common.components.cover-art.image'))
    assert.ok(fields.includes('common.variables.--vp-sidebar-width'))
    assert.ok(fields.includes('modes.light.components.hero-visual.image'))
    assert.ok(fields.includes('modes.light.colors.text1'))

    const cssIssues = validateThemeStyleCss(':root { --vp-layout-max-width: 900px; } @import url(https://evil.test/x.css);')
    assert.ok(cssIssues.length >= 2)
  })

  it('scopes arbitrary style.css rules under html[data-theme] while preserving @media/@keyframes', () => {
    const scoped = scopeThemeStyleCss(
      `.tp-hero-visual { border-radius: 0; }
      @media (max-width: 639px) { .card { padding: 8px; } }
      @keyframes pop { from { opacity: 0; } to { opacity: 1; } }`,
      'minecraft',
    )
    assert.ok(scoped.includes("html[data-theme='minecraft'] .tp-hero-visual"))
    assert.ok(scoped.includes("html[data-theme='minecraft'] .card"))
    assert.ok(scoped.includes('@keyframes pop'))
  })

  it('merges common and mode component configs', () => {
    const cfg = resolveThemeComponentConfig(TAMCPP_MANIFEST, 'light', 'reading-progress')
    assert.equal(cfg.variant, 'line')
  })
})

describe('theme-runtime & shared head', () => {
  beforeEach(() => {
    installMockBrowser()
    resetThemeRuntimeForTests()
  })

  it('exports shared head with theme-color metas and all three bootstrap scripts', () => {
    const head = createSharedHead()
    const scripts = head.filter(entry => entry[0] === 'script').map(entry => String(entry[2] ?? ''))
    assert.equal(scripts.length, 3)
    assert.ok(scripts.some(s => s.includes('vp-font-size')))
    assert.ok(scripts.some(s => s.includes('vp-sidebar-width')))
    assert.ok(scripts.some(s => s.includes(THEME_STORAGE_KEY)))
    const themeMetas = head.filter(entry => entry[0] === 'meta' && (entry[1] as any)?.name === 'theme-color')
    assert.equal(themeMetas.length, 2)
  })

  it('switches themes in order, invokes teardown -> setup, updates overrides/meta, and falls back on unregister', () => {
    const { document, store } = installMockBrowser()
    const events: string[] = []
    const FakeHero = { name: 'FakeHero' }

    const demoManifest: ThemeManifest = {
      format: 1,
      id: 'demo-pack',
      name: 'Demo Pack',
      version: '1.0.0',
      extends: 'tamcpp',
      common: {
        components: { 'progress-segments': { variant: 'slots' } },
      },
      modes: {
        light: {
          themeColor: '#e8f0e8',
          colors: { bg: '#e8f0e8', link: '#3b8a3b' },
          components: { 'cover-art': { image: 'assets/cover.svg' } },
        },
        dark: {
          themeColor: '#102010',
          colors: { bg: '#102010', link: '#66cc66' },
        },
      },
    }

    registerThemePack({
      manifest: demoManifest,
      styleCss: '.tp-progress-segments { gap: 4px; }',
      assets: { 'assets/cover.svg': 'blob:demo-cover-light' },
      scriptModule: {
        setup(ctx) {
          events.push('setup:demo')
          ctx.override('hero-visual', FakeHero)
          ctx.registerCodeEnhancer((block) => {
            block.dataset.enhanced = 'yes'
            return () => { delete block.dataset.enhanced }
          })
        },
        teardown() {
          events.push('teardown:demo')
        },
      },
    })

    const changes: string[] = []
    const stopSub = subscribeThemeChange((id, dark) => changes.push(`${id}:${dark ? 'dark' : 'light'}`))

    assert.equal(setActiveTheme('demo-pack'), true)
    assert.equal(store.get(THEME_STORAGE_KEY), 'demo-pack')
    assert.ok(store.get(`${THEME_VARS_SNAPSHOT_PREFIX}demo-pack`)?.includes('#3b8a3b'))
    assert.equal(document.documentElement.dataset.theme, 'demo-pack')
    assert.equal(useThemeComponentOverride('hero-visual').value, FakeHero)
    assert.equal(useThemeComponentConfig('progress-segments').value.variant, 'slots')
    assert.equal(useThemeComponentConfig('cover-art').value.image, 'blob:demo-cover-light')
    assert.equal(document.querySelector('.language-cpp')?.getAttribute('data-enhanced'), 'yes')
    assert.equal(document.querySelector('meta[data-theme-color="light"]')?.getAttribute('content'), '#e8f0e8')
    assert.equal(document.getElementById('vp-theme-runtime-style')?.getAttribute('data-theme-id'), 'demo-pack')

    // 卸载当前激活主题：自动回到 tamcpp、触发 teardown、清除 override 与快照
    assert.equal(unregisterThemePack('demo-pack'), true)
    assert.equal(useThemeRuntime().activeThemeId.value, DEFAULT_THEME_ID)
    assert.equal(document.documentElement.dataset.theme, DEFAULT_THEME_ID)
    assert.equal(useThemeComponentOverride('hero-visual').value, null)
    assert.equal(document.querySelector('.language-cpp')?.getAttribute('data-enhanced'), null)
    assert.equal(document.getElementById('vp-theme-runtime-style'), null)
    assert.equal(store.has(`${THEME_VARS_SNAPSHOT_PREFIX}demo-pack`), false)
    assert.deepEqual(events, ['setup:demo', 'teardown:demo'])
    assert.deepEqual(changes, ['demo-pack:light', 'tamcpp:light'])

    // 默认主题 Shiki 主题已与正文对齐
    assert.deepEqual(getActiveCodeBlockShikiThemes(), { light: 'article-light', dark: 'article-dark' })
    stopSub()
  })
})
