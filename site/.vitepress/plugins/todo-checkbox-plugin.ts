import type { PluginSimple } from 'markdown-it'

const taskMarker = /^\[([ xX])\][ \t]+/

export const todoCheckboxPlugin: PluginSimple = md => {
  md.core.ruler.after('inline', 'todo_checkboxes', state => {
    if (!state.env.relativePath?.startsWith('todo/')) return

    const tokens = state.tokens
    for (let i = 0; i + 2 < tokens.length; i++) {
      const [item, paragraph, inline] = tokens.slice(i, i + 3)
      if (item.type !== 'list_item_open' || paragraph.type !== 'paragraph_open' || inline.type !== 'inline') continue
      const text = inline.children?.[0]
      const marker = taskMarker.exec(inline.content)
      if (text?.type !== 'text' || !marker || !text.content.startsWith(marker[0])) continue

      const checked = marker[1] !== ' '
      const checkbox = new state.Token('html_inline', '', 0)
      checkbox.content = checked
        ? '<input type="checkbox" disabled checked aria-label="已完成"> '
        : '<input type="checkbox" disabled aria-label="未完成"> '
      text.content = text.content.slice(marker[0].length)
      inline.children!.unshift(checkbox)
    }
  })
}
