import type { PluginSimple } from 'markdown-it'
import type MarkdownIt from 'markdown-it'

/**
 * ```terminal 标题(可省)
 * $ g++ main.cpp
 * $ ./a.out
 * 你好，世界！
 * ```
 *
 * 渲染成一个终端卡片 div,脚本原文放在 data-term 里,客户端 terminal-client.ts
 * 挂 TerminalDemo.vue 做逐字动画。div 里先放一份转义后的 <pre>,SSR 和无 JS 时
 * 读者看到的就是静态文本,挂载后被替换掉。
 *
 * token 类型改成 term_demo,Shiki 不会碰它(同 mermaid-plugin 的做法)。
 */

function escapeHtml(s: string): string {
  return s
    .replaceAll('&', '&amp;')
    .replaceAll('<', '&lt;')
    .replaceAll('>', '&gt;')
    .replaceAll('"', '&quot;')
}

export const terminalPlugin: PluginSimple = (md: MarkdownIt) => {
  md.core.ruler.push('terminal_block', (state) => {
    for (const token of state.tokens) {
      if (token.type !== 'fence') continue
      const [lang, ...rest] = token.info.trim().split(/\s+/)
      if (lang !== 'terminal') continue
      token.type = 'term_demo'
      token.tag = ''
      token.nesting = 0
      token.meta = { title: rest.join(' ') }
    }
    return true
  })

  md.renderer.rules.term_demo = (tokens, idx) => {
    const token = tokens[idx]
    const script = token.content.replace(/\n+$/, '')
    const title = String(token.meta?.title ?? '')
    const encoded = encodeURIComponent(script)
    const titleAttr = title ? ` data-title="${escapeHtml(title)}"` : ''
    return (
      `<div class="term-demo" data-term="${encoded}"${titleAttr} data-mounted="false">` +
      `<pre class="term-demo-fallback">${escapeHtml(script)}</pre>` +
      `</div>\n`
    )
  }
}
