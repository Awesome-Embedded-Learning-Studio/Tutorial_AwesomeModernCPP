import { createApp, nextTick, onMounted } from 'vue'
import { subscribeAfterRouteChange } from './router-hooks'
import TerminalDemo from './components/TerminalDemo.vue'

/**
 * 把 ```terminal 代码块(terminal-plugin.ts 输出的 .term-demo)挂成 TerminalDemo。
 * 同 mermaid-client 的做法:构建期 SSR 出一份静态 <pre>,客户端挂载后替换。
 */
async function mountTerminals() {
  if (typeof window === 'undefined') return
  await nextTick()
  await new Promise<void>((r) => requestAnimationFrame(() => r()))

  const nodes = document.querySelectorAll<HTMLElement>('.term-demo[data-mounted="false"]')
  nodes.forEach((el) => {
    const script = el.dataset.term ? decodeURIComponent(el.dataset.term) : ''
    if (!script) return
    el.dataset.mounted = 'true'
    const en = document.documentElement.lang.toLowerCase().startsWith('en')
    createApp(TerminalDemo, { script, title: el.dataset.title ?? '', en }).mount(el)
  })
}

export function setupTerminal() {
  if (typeof window === 'undefined') return
  onMounted(() => mountTerminals())
  subscribeAfterRouteChange(() => mountTerminals())
}
