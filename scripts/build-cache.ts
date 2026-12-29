import { execFileSync } from 'node:child_process'
import { createHash } from 'node:crypto'
import { existsSync, readdirSync, readFileSync } from 'node:fs'
import { basename, join, relative } from 'node:path'

/** Content and relative paths stay stable across fresh checkouts. */
function hashDir(dir: string, ignoreFile?: (relativePath: string) => boolean): string {
  const h = createHash('sha256')
  function walk(current: string) {
    if (!existsSync(current)) return
    const entries = readdirSync(current, { withFileTypes: true }).sort((a, b) => a.name.localeCompare(b.name))
    for (const entry of entries) {
      if (entry.name.startsWith('.')) continue
      const full = join(current, entry.name)
      if (entry.isDirectory()) { walk(full); continue }
      const filePath = relative(dir, full).replace(/\\/g, '/')
      if (ignoreFile?.(filePath)) continue
      h.update(`file:${filePath}\n`)
      h.update(readFileSync(full))
      h.update('\n')
    }
  }
  walk(dir)
  return h.digest('hex').substring(0, 16)
}

function hashFile(path: string): string {
  return existsSync(path) ? createHash('sha256').update(readFileSync(path)).digest('hex').substring(0, 16) : ''
}

/** Only shared rendering inputs belong here; document history belongs to its volume. */
export function hashBuildInputs(projectRoot: string): string {
  const h = createHash('sha256')
  const site = join(projectRoot, 'site', '.vitepress')
  const ignoreSiteFile = (filePath: string) => basename(filePath) === 'README.md' || filePath.endsWith('.test.ts')
  for (const dir of ['config', 'plugins', 'public', 'theme']) {
    h.update(`site/${dir}:${hashDir(join(site, dir), ignoreSiteFile)}\n`)
  }
  // ScreenshotCarousel imports these images into the shared theme bundle.
  h.update(`screenshots:${hashDir(join(projectRoot, 'documents', 'images', 'screenshots'))}\n`)
  for (const file of ['package.json', 'pnpm-lock.yaml', 'scripts/build.ts', 'scripts/build-cache.ts', 'scripts/build_asm_playground.ts', 'scripts/build_theme_tokens.ts', 'scripts/tags.json']) {
    h.update(`${file}:${hashFile(join(projectRoot, file))}\n`)
  }
  return h.digest('hex').substring(0, 16)
}

export function hashVolumeInputs(projectRoot: string, srcDir: string, lang: 'zh' | 'en'): string {
  const h = createHash('sha256')
  const documentDirs = [`documents/${srcDir}`]
  // EN renders its own sidebar, but still inherits source credits/category
  // metadata and ZH assets (plus a complete source subtree for compilation).
  if (lang === 'en') documentDirs.push(`documents/en/${srcDir}`)
  for (const dir of documentDirs) {
    h.update(`${dir}:${hashDir(join(projectRoot, dir))}\n`)
  }

  // Keep contribution history and lastUpdated fresh even after an amend that
  // leaves Markdown bytes unchanged, without invalidating unrelated volumes.
  try {
    h.update(execFileSync('git', ['log', '--format=%H', '--', ...documentDirs], {
      cwd: projectRoot,
      maxBuffer: 16 * 1024 * 1024,
      stdio: ['ignore', 'pipe', 'pipe'],
    }))
  } catch (error) {
    const failure = error as NodeJS.ErrnoException & { stderr?: Buffer }
    // Source archives may have neither Git history nor a Git executable.
    if (failure.code !== 'ENOENT' && !failure.stderr?.toString().includes('not a git repository')) throw error
  }

  // Quiz metadata and solution directory names are embedded in ZH weekly pages.
  // Source code is copied to dist separately, so editing it needs no page rebuild.
  if (srcDir === 'weekly-problems' && lang === 'zh') {
    h.update(`weekly-code:${hashDir(join(projectRoot, 'code', 'volumn_codes', 'weekly-problems'), filePath => {
      const name = basename(filePath)
      return name !== 'quiz.json' && name !== 'answer.md'
    })}\n`)
  }
  return h.digest('hex').substring(0, 16)
}
