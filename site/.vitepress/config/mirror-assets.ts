import { existsSync } from 'node:fs'
import { extname, join } from 'node:path'

// Match the media copied into English volumes by the split build. Missing
// articles, scripts, and other files must never fall back to another locale.
export const mirroredAssets = new Set([
  '.png', '.jpg', '.jpeg', '.gif', '.svg', '.webp', '.bmp', '.ico', '.drawio',
  '.mp4', '.webm', '.mov', '.mp3', '.wav', '.ogg',
])

export function sharedMediaPath(docs: string, path: string): string | undefined {
  if (!path.startsWith('en/') || !mirroredAssets.has(extname(path).toLowerCase())) return
  const parts = path.split('/')
  if (parts.length < 3 || parts.some(part => !part || part === '.' || part === '..' || /[\\:]/.test(part))) return
  if (existsSync(join(docs, path))) return
  const source = path.slice(3)
  if (existsSync(join(docs, source))) return source
}
