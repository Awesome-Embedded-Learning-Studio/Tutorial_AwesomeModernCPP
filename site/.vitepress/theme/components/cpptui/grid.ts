// Match the deliberately small columns() / next_glyph() in ch02-text, not browser typography.
export type Glyph = { text: string, width: number }
export function glyphs(text: string): Glyph[] {
  const result: Glyph[] = []
  const chars = Array.from(text)
  const accent = (s: string) => /[\u0300-\u036f]/u.test(s)
  for (let i = 0; i < chars.length; i++) {
    const ch = chars[i]
    const cp = ch.codePointAt(0)!
    if (cp < 32 || (cp >= 127 && cp <= 159) || cp === 0xfffd || accent(ch)) {
      result.push({ text: '�', width: 1 })
      continue
    }
    const wide = /[\u4e00-\u9fff\uff01-\uff60\u{1f300}-\u{1faff}]/u.test(ch)
    let value = ch
    while (i + 1 < chars.length && accent(chars[i + 1])) value += chars[++i]
    result.push({ text: value, width: wide ? 2 : 1 })
  }
  return result
}

export type Cell = Glyph & { ink: number }
const blank = (): Cell => ({ text: ' ', width: 1, ink: 0 })

// An edit can land on either half of a wide character. Clear the entire old glyph first.
export function put(cells: Cell[], x: number, text: string, ink: number) {
  const out = cells.slice()
  for (const glyph of glyphs(text)) {
    if (x < 0 || x + glyph.width > out.length) break
    for (let n = x; n < x + glyph.width; n++) {
      const start = out[n].width === 0 ? n - 1 : n
      if (out[start].width === 2) out[start + 1] = blank()
      out[start] = blank()
    }
    out[x] = { ...glyph, ink }
    if (glyph.width === 2) out[x + 1] = { text: '', width: 0, ink }
    x += glyph.width
  }
  return out
}
export const clock = put(Array.from({ length: 4 }, blank), 0, '时钟', 36)
export function changes(next: Cell[], textOnly: boolean) {
  const writes: number[] = []
  let screen = clock
  let output = ''
  next.forEach((cell, x) => {
    const old = clock[x]
    if (cell.width === 0) return
    if (cell.text === old.text && (textOnly || (cell.width === old.width && cell.ink === old.ink))) return
    writes.push(x)
    output += `\x1b[1;${x + 1}H\x1b[${cell.ink}m${cell.text}`
    screen = put(screen, x, cell.text, cell.ink)
  })
  if (output) output += '\x1b[0m'
  return { writes, screen, output, bytes: new TextEncoder().encode(output).length }
}
