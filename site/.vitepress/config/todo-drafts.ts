import { posix } from 'node:path'

// Paths are relative to the VitePress source directory (documents/).
export const todoDraftGlobs = [
  'todo/**/outline*.md',
  'todo/**/lib-selection.md',
  'todo/**/config-libraries.md',
]

export function isTodoDraft(relativePath: string): boolean {
  const path = relativePath.replace(/\\/g, '/')
  return todoDraftGlobs.some(glob => posix.matchesGlob(path, glob))
}
