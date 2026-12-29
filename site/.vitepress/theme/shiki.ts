import type { Highlighter } from 'shiki/bundle/web'
import { articleCodeThemes } from '../config/article-code-theme'
import { getActiveCodeBlockShikiThemes } from './theme-runtime'

// shiki 单例：只在客户端、且首次有源码需要高亮时才动态加载 shiki/bundle/web
// （JS regex 引擎，无需 WASM）。一页多个 OnlineCompilerDemo 共享同一个 highlighter，
// 默认注册与正文构建期完全一致的 article-light / article-dark 主题，保证在线编译器与正文同色；
// 若当前主题声明了内置 Shiki 主题名，也支持按需加载。
let highlighterPromise: Promise<Highlighter> | null = null
const loadedThemes = new Set<string>(['article-light', 'article-dark'])

async function getHighlighter(): Promise<Highlighter> {
  if (!highlighterPromise) {
    highlighterPromise = (async () => {
      const { createHighlighter } = await import('shiki/bundle/web')
      return createHighlighter({
        langs: ['cpp'],
        themes: [articleCodeThemes.light, articleCodeThemes.dark],
      })
    })()
  }
  return highlighterPromise
}

// 返回带 --shiki-light / --shiki-dark 双主题 CSS 变量的 HTML（defaultColor:false，
// 颜色交给 custom.css 里的 html.dark 选择器切换）。SSR 不执行（仅组件 onMounted 后调用）。
// cpp/c 共用 cpp 语法;asm(题解里偶尔出现的 GCC 汇编块)初始不注册,
// 首次用到再从 shiki/langs/asm.mjs 动态加载,平时不增加首屏负担。
export type ShikiLang = 'cpp' | 'asm'

let asmLoaded = false

async function resolveThemePair(highlighter: Highlighter): Promise<{ light: string; dark: string }> {
  const desired = getActiveCodeBlockShikiThemes()
  const resolveOne = async (name: string, fallback: string): Promise<string> => {
    if (loadedThemes.has(name)) return name
    try {
      await highlighter.loadTheme(name as Parameters<Highlighter['loadTheme']>[0])
      loadedThemes.add(name)
      return name
    } catch {
      return fallback
    }
  }
  return {
    light: await resolveOne(desired.light, 'article-light'),
    dark: await resolveOne(desired.dark, 'article-dark'),
  }
}

export async function highlightCode(code: string, lang: ShikiLang = 'cpp'): Promise<string> {
  const highlighter = await getHighlighter()
  if (lang === 'asm' && !asmLoaded) {
    await highlighter.loadLanguage((await import('shiki/langs/asm.mjs')).default)
    asmLoaded = true
  }
  const themes = await resolveThemePair(highlighter)
  return highlighter.codeToHtml(code, {
    lang,
    themes,
    defaultColor: false,
  })
}

export async function highlightCpp(code: string): Promise<string> {
  return highlightCode(code, 'cpp')
}
