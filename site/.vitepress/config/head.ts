import type { HeadConfig } from 'vitepress'

// 站点头部的单一事实源：config/shared.ts(分卷构建)与 config/index.ts(dev/单体构建)共用。
// 首屏恢复脚本放在这里，确保两处配置永远同步，不再手抄副本。

export const THEME_STORAGE_KEY = 'vp-theme'
export const THEME_VARS_SNAPSHOT_PREFIX = 'vp-theme-vars:'
export const DEFAULT_THEME_ID = 'tamcpp'

export const DEFAULT_THEME_COLOR_LIGHT = '#F7F3EC'
export const DEFAULT_THEME_COLOR_DARK = '#17120E'

// 首屏立即应用字号档(从 localStorage 读,默认 normal),防刷新闪烁。
// 与 FontSizeSwitcher.vue 的 STORAGE_KEY('vp-font-size')保持一致。
export const FONT_SIZE_BOOTSTRAP_SCRIPT =
  `(function(){try{var s=localStorage.getItem('vp-font-size')||'normal';if(s!=='xxsmall'&&s!=='small'&&s!=='normal'&&s!=='large'&&s!=='xxlarge'){s='normal';}document.documentElement.dataset.fontSize=s;}catch(e){}})()`

// 首屏立即应用侧栏宽度(左导航 + 右大纲),防刷新闪烁。key 与 ResizableSidebar.vue 一致。
export const SIDEBAR_WIDTH_BOOTSTRAP_SCRIPT =
  `(function(){try{var w=parseInt(localStorage.getItem('vp-sidebar-width'));if(!w||w<280||w>480||w===320){w=420;}document.documentElement.style.setProperty('--vp-sidebar-width',w+'px');var a=parseInt(localStorage.getItem('vp-aside-width'));if(!a||a<180||a>360){a=256;}document.documentElement.style.setProperty('--vp-aside-width',a+'px');}catch(e){}})()`

// 首屏立即应用主题标识与声明层变量快照,防导入主题刷新时闪默认配色。
// 与 theme-runtime.ts 的存储键('vp-theme' / 'vp-theme-vars:<id>')保持一致。
export const THEME_BOOTSTRAP_SCRIPT =
  `(function(){try{var t=localStorage.getItem('${THEME_STORAGE_KEY}')||'${DEFAULT_THEME_ID}';if(!/^[a-z0-9][a-z0-9-]{0,63}$/.test(t)){t='${DEFAULT_THEME_ID}';}var root=document.documentElement;root.dataset.theme=t;if(t!=='${DEFAULT_THEME_ID}'){var raw=localStorage.getItem('${THEME_VARS_SNAPSHOT_PREFIX}'+t);if(raw){var snap=JSON.parse(raw);var ap=localStorage.getItem('vitepress-theme-appearance')||'auto';var dark=root.classList.contains('dark')||ap==='dark'||(ap==='auto'&&window.matchMedia&&window.matchMedia('(prefers-color-scheme: dark)').matches);var vars=(dark?snap.dark:snap.light)||snap.light;if(vars&&typeof vars==='object'){for(var k in vars){if(k.indexOf('--')===0&&typeof vars[k]==='string'){root.style.setProperty(k,vars[k]);}}}}}}catch(e){}})()`

export function createSharedHead(): HeadConfig[] {
  return [
    ['link', { rel: 'icon', href: '/Tutorial_AwesomeModernCPP/favicon.ico' }],
    // 浏览器地址栏/壁纸融合(明暗双值,与站点暖中性底一致;运行时切换主题或亮暗时动态更新)
    ['meta', { name: 'theme-color', content: DEFAULT_THEME_COLOR_LIGHT, 'data-theme-color': 'light' }],
    ['meta', { name: 'theme-color', content: DEFAULT_THEME_COLOR_DARK, media: '(prefers-color-scheme: dark)', 'data-theme-color': 'dark' }],
    ['script', {}, FONT_SIZE_BOOTSTRAP_SCRIPT],
    ['script', {}, SIDEBAR_WIDTH_BOOTSTRAP_SCRIPT],
    ['script', {}, THEME_BOOTSTRAP_SCRIPT],
  ]
}
