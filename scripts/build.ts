import { execFile } from 'child_process'
import {
  cpSync, mkdirSync, rmSync, writeFileSync,
  readdirSync, readFileSync, existsSync,
  symlinkSync, statSync,
} from 'fs'
import { join, resolve, relative, basename, dirname, extname } from 'path'
import { createRequire } from 'module'
import { hashBuildInputs, hashVolumeInputs } from './build-cache'
const require = createRequire(import.meta.url)

// ── CLI Flags ───────────────────────────────────────────────

const FORCE_REBUILD = process.argv.includes('--force') || process.argv.includes('--clean')
const CONCURRENCY = parseInt(process.env.BUILD_CONCURRENCY || '4', 10)

// ── Configuration ───────────────────────────────────────────

interface Volume {
  name: string
  srcDir: string
  urlPrefix: string
}

const VOLUMES: Volume[] = [
  { name: 'getting-started', srcDir: 'getting-started', urlPrefix: '/getting-started' },
  { name: 'vol1', srcDir: 'vol1-fundamentals', urlPrefix: '/vol1-fundamentals' },
  { name: 'vol2', srcDir: 'vol2-modern-features', urlPrefix: '/vol2-modern-features' },
  { name: 'vol3', srcDir: 'vol3-standard-library', urlPrefix: '/vol3-standard-library' },
  { name: 'vol4', srcDir: 'vol4-advanced', urlPrefix: '/vol4-advanced' },
  { name: 'vol5', srcDir: 'vol5-concurrency', urlPrefix: '/vol5-concurrency' },
  { name: 'vol6', srcDir: 'vol6-performance', urlPrefix: '/vol6-performance' },
  { name: 'vol7', srcDir: 'vol7-engineering', urlPrefix: '/vol7-engineering' },
  { name: 'vol8', srcDir: 'vol8-domains', urlPrefix: '/vol8-domains' },
  { name: 'vol9', srcDir: 'vol9-open-source-project-learn', urlPrefix: '/vol9-open-source-project-learn' },
  { name: 'vol10', srcDir: 'vol10-open-lecture-notes', urlPrefix: '/vol10-open-lecture-notes' },
  { name: 'compilation', srcDir: 'compilation', urlPrefix: '/compilation' },
  { name: 'crash-lab', srcDir: 'crash-lab', urlPrefix: '/crash-lab' },
  { name: 'weekly-problems', srcDir: 'weekly-problems', urlPrefix: '/weekly-problems' },
  { name: 'cpp-reference', srcDir: 'cpp-reference', urlPrefix: '/cpp-reference' },
  { name: 'projects', srcDir: 'projects', urlPrefix: '/projects' },
  { name: 'community', srcDir: 'community', urlPrefix: '/community' },
  { name: 'roadmap', srcDir: 'roadmap', urlPrefix: '/roadmap' },
  { name: 'appendix', srcDir: 'appendix', urlPrefix: '/appendix' },
  { name: 'team', srcDir: 'team', urlPrefix: '/team' },
]

const PROJECT_ROOT = resolve(import.meta.dirname, '..')
const SITE_DIR = join(PROJECT_ROOT, 'site')
const MAIN_VP = join(SITE_DIR, '.vitepress')
const BUILD_TMP = join(MAIN_VP, '.build-tmp')
const CACHE_DIR = join(MAIN_VP, '.build-cache')
const MANIFEST_PATH = join(CACHE_DIR, 'manifest.json')
const DIST_FINAL = join(MAIN_VP, 'dist')
const DOCUMENTS = join(PROJECT_ROOT, 'documents')
const CODE_EXAMPLES = join(PROJECT_ROOT, 'code', 'examples')
// 「每周一些题」的题目目录(quiz.json/problem.md/…)——答题卡运行时按路径 fetch
const WEEKLY_PROBLEMS_CODE = join(PROJECT_ROOT, 'code', 'volumn_codes', 'weekly-problems')
const WEEKLY_DIST_ROOT = join(DIST_FINAL, 'code', 'volumn_codes', 'weekly-problems')
const VITEPRESS_BIN = join(resolve(require.resolve('vitepress/package.json'), '..'), 'bin', 'vitepress.js')

// ── Logging ─────────────────────────────────────────────────

function ts(): string {
  return new Date().toISOString().substring(11, 19)
}

function log(msg: string) { console.log(`[${ts()}] ${msg}`) }
function logStep(msg: string) {
  console.log(`\n[${ts()}] ${'═'.repeat(60)}`)
  log(`  ${msg}`)
  console.log(`[${ts()}] ${'═'.repeat(60)}`)
}

function memMB(): string {
  const m = process.memoryUsage()
  return `RSS=${(m.rss / 1024 / 1024).toFixed(0)}MB Heap=${(m.heapUsed / 1024 / 1024).toFixed(0)}/${(m.heapTotal / 1024 / 1024).toFixed(0)}MB`
}

// ── Helpers ─────────────────────────────────────────────────

function ensureClean(dir: string) {
  if (existsSync(dir)) rmSync(dir, { recursive: true })
  mkdirSync(dir, { recursive: true })
}

function symlinkDir(target: string, link: string) {
  if (existsSync(link)) rmSync(link, { recursive: true })
  try {
    // Junctions do not require elevated privileges on Windows and preserve
    // realpath-based relative imports used by the VitePress theme.
    symlinkSync(target, link, process.platform === 'win32' ? 'junction' : 'dir')
  } catch (error) {
    const code = (error as NodeJS.ErrnoException).code
    if (code !== 'EPERM' && code !== 'EACCES' && code !== 'ENOTSUP') throw error
    // Windows may deny symlink creation without Developer Mode or elevation.
    // The temporary build tree can use a copy without changing the output.
    cpSync(target, link, { recursive: true })
  }
}

function countMdFiles(dir: string): number {
  let count = 0
  try {
    for (const e of readdirSync(dir, { withFileTypes: true })) {
      if (e.name.startsWith('.')) continue
      const full = join(dir, e.name)
      if (e.isDirectory()) count += countMdFiles(full)
      else if (e.name.endsWith('.md')) count++
    }
  } catch { /* ignore */ }
  return count
}

// 图片类资产扩展名:en 正文以卷内相对路径引图,但资产往往只存在中文侧
// (含音视频:HTML <video>/<audio> 标签的相对 src 也走同样的回拷路径)
const ASSET_EXTENSIONS = new Set(['.png', '.jpg', '.jpeg', '.gif', '.svg', '.webp', '.bmp', '.ico', '.drawio', '.mp4', '.webm', '.mov', '.mp3', '.wav', '.ogg'])

/**
 * 把中文卷目录下的图片资产回拷进 en 暂存树(en 侧已有同名文件则跳过)。
 * compilation 卷的 compilation-linking-2-reuse-concept 整目录回拷是更早的特例,
 * 本函数把同样的做法推广到全部卷,供 en 卷构建时调用。
 */
function copyZhAssets(srcDir: string, enDestRoot: string): void {
  const zhRoot = join(DOCUMENTS, srcDir)
  if (!existsSync(zhRoot)) return
  function walk(dir: string) {
    for (const e of readdirSync(dir, { withFileTypes: true })) {
      const full = join(dir, e.name)
      if (e.isDirectory()) walk(full)
      else if (ASSET_EXTENSIONS.has(extname(e.name).toLowerCase())) {
        const dest = join(enDestRoot, relative(zhRoot, full))
        if (existsSync(dest)) continue
        mkdirSync(dirname(dest), { recursive: true })
        cpSync(full, dest)
      }
    }
  }
  walk(zhRoot)
}

// ── Manifest (incremental build state) ──────────────────────

interface ManifestEntry { hash: string; timestamp: string }
type Manifest = Record<string, ManifestEntry>

function readManifest(): Manifest {
  if (FORCE_REBUILD) {
    log('  --force: discarding build cache')
    if (existsSync(CACHE_DIR)) rmSync(CACHE_DIR, { recursive: true })
    return {}
  }
  if (!existsSync(MANIFEST_PATH)) return {}
  try { return JSON.parse(readFileSync(MANIFEST_PATH, 'utf-8')) } catch { return {} }
}

function writeManifest(manifest: Manifest) {
  mkdirSync(CACHE_DIR, { recursive: true })
  writeFileSync(MANIFEST_PATH, JSON.stringify(manifest, null, 2))
}

// ── Legacy directory renames (URL redirects) ─────────────
// documents/ 下的章节目录改名后，旧地址会 404。这里登记每条改名，构建时扫描
// 新目录里的文章，在旧 URL 处生成 meta-refresh 跳转页指到新地址。目录再改
// 名时追加一行，并把正文里的旧路径链接一并改掉。
const LEGACY_DIR_RENAMES: Array<{ vol: string; old: string; now: string }> = [
  { vol: 'vol7-engineering', old: 'engineering-intro', now: 'chapter00-engineering-intro' },
  { vol: 'vol7-engineering', old: 'ch00-cmake-fundamentals', now: 'chapter01-cmake-fundamentals' },
  { vol: 'vol7-engineering', old: 'ch02-dependencies', now: 'chapter02-dependencies' },
  { vol: 'vol7-engineering', old: 'ch03-debugging', now: 'chapter03-debugging' },
  { vol: 'vol7-engineering', old: 'ch04-testing', now: 'chapter04-testing' },
  { vol: 'vol7-engineering', old: 'ch05-code-quality', now: 'chapter05-code-quality' },
  { vol: 'vol7-engineering', old: 'ch06-ci-release', now: 'chapter06-ci-release' },
]

function redirectPageHtml(target: string): string {
  return [
    '<!DOCTYPE html>',
    '<html lang="zh-CN">',
    '<head>',
    '<meta charset="utf-8">',
    `<meta http-equiv="refresh" content="0;url=${target}">`,
    `<link rel="canonical" href="${target}">`,
    '<title>页面已迁移</title>',
    '</head>',
    '<body>',
    `<p>该页面已迁移，正在跳转到 <a href="${target}">${target}</a>。</p>`,
    '</body>',
    '</html>',
  ].join('\n')
}

// ── Legacy file renames (URL redirects) ─────────────
// 同一目录里的文章改了文件名，旧地址会 404。登记每条改名，构建时在旧地址
// 生成 meta-refresh 跳转页。文件再改名时追加一行，并把正文里的旧链接一并改掉。
const LEGACY_FILE_RENAMES: Array<{ vol: string; dir: string; old: string; now: string }> = [
  { vol: 'vol7-engineering', dir: 'chapter00-engineering-intro', old: '02-from-code-to-delivery', now: '03-from-code-to-delivery' },
]

function writeLegacyFileRedirects(distDir: string): void {
  const base = '/Tutorial_AwesomeModernCPP/'
  for (const { vol, dir, old, now } of LEGACY_FILE_RENAMES) {
    for (const lang of ['', 'en/'] as const) {
      const srcFile = join(DOCUMENTS, lang, vol, dir, `${now}.md`)
      if (!existsSync(srcFile)) continue
      const oldHtml = join(distDir, lang, vol, dir, `${old}.html`)
      mkdirSync(dirname(oldHtml), { recursive: true })
      writeFileSync(oldHtml, redirectPageHtml(`${base}${lang}${vol}/${dir}/${now}`))
      log(`  redirects: /${lang}${vol}/${dir}/${old} -> ${now}`)
    }
  }
}

function writeLegacyRedirects(distDir: string): void {
  const base = '/Tutorial_AwesomeModernCPP/'
  for (const { vol, old, now } of LEGACY_DIR_RENAMES) {
    for (const lang of ['', 'en/'] as const) {
      const srcDir = join(DOCUMENTS, lang, vol, now)
      if (!existsSync(srcDir)) continue
      const oldBase = join(distDir, lang, vol, old)
      mkdirSync(oldBase, { recursive: true })
      for (const f of readdirSync(srcDir).filter(f => f.endsWith('.md'))) {
        if (f === 'index.md') {
          writeFileSync(join(oldBase, 'index.html'), redirectPageHtml(`${base}${lang}${vol}/${now}/`))
          writeFileSync(`${oldBase}.html`, redirectPageHtml(`${base}${lang}${vol}/${now}/`))
        } else {
          writeFileSync(join(oldBase, f.replace(/\.md$/, '.html')), redirectPageHtml(`${base}${lang}${vol}/${now}/${f.replace(/\.md$/, '')}`))
        }
      }
      log(`  redirects: /${lang}${vol}/${old}/ -> ${now}`)
    }
  }
}

// ── Config Generators ───────────────────────────────────────

function generateVolumeConfig(vol: Volume, lang: 'zh' | 'en', absSiteDir: string, absSrcDir: string): string {
  const relSrc = relative(absSiteDir, absSrcDir)
  const outDirName = lang === 'en' ? `${vol.name}-en` : vol.name
  const relOut = relative(absSiteDir, join(BUILD_TMP, 'output', outDirName))
  const prefix = lang === 'en' ? `/en${vol.urlPrefix}` : vol.urlPrefix
  const locale = lang === 'en'
    ? `locales: { root: { label: 'English', lang: 'en-US', title: 'Modern C++ Tutorial', description: 'A systematic modern C++ tutorial' } },`
    : `locales: { root: { label: '中文', lang: 'zh-CN', title: '现代 C++ 教程', description: '系统化的现代 C++ 教程' } },`
  const vpDir = join(absSiteDir, '.vitepress')
  const relShared = relative(vpDir, join(MAIN_VP, 'config', 'shared')).replace(/\\/g, '/')
  const relSidebar = relative(vpDir, join(MAIN_VP, 'config', 'sidebar')).replace(/\\/g, '/')
  const relTagsManifest = relative(vpDir, join(MAIN_VP, 'config', 'tags-manifest')).replace(/\\/g, '/')
  const relContributors = relative(vpDir, join(MAIN_VP, 'config', 'article-contributors')).replace(/\\/g, '/')
  const relCommunity = relative(vpDir, join(MAIN_VP, 'config', 'community-manifest')).replace(/\\/g, '/')

  return `import { defineConfig } from 'vitepress'
import withDrawio from '@dhlx/vitepress-plugin-drawio'
import { sharedBase, ${lang === 'en' ? 'sharedEnThemeConfig' : 'sharedThemeConfig'} } from '${relShared}'
import { volumeSidebar } from '${relSidebar}'
import { applyTagsPageData } from '${relTagsManifest}'
import { applyArticleContributors } from '${relContributors}'
import { applyCommunityPageData } from '${relCommunity}'

export default withDrawio(defineConfig({
  ...sharedBase,
  srcDir: '${relSrc.replace(/\\/g, '/')}',
  outDir: '${relOut.replace(/\\/g, '/')}',
  ignoreDeadLinks: true,
  transformPageData(pageData) { applyTagsPageData(pageData); applyArticleContributors(pageData); applyCommunityPageData(pageData) },
  title: '${lang === 'en' ? 'Modern C++ Tutorial' : '现代 C++ 教程'}',
  lang: '${lang === 'en' ? 'en-US' : 'zh-CN'}',
  ${locale}
  themeConfig: {
    ...${lang === 'en' ? 'sharedEnThemeConfig' : 'sharedThemeConfig'}(),
    sidebar: { '${prefix}': volumeSidebar('${vol.srcDir}', '${prefix}') },
  },
}), {
  width: '100%',
  height: '600px',
  darkMode: 'auto',
  resize: true,
  // 不传 zoom: 会变成每图 toolbar 配置 → GraphViewer 渲染 body 级悬浮工具条,
  // 滚动后飘在图外压正文(2026-09-05 幽灵工具条真凶), 勿再加回
})
`
}

function generateRootConfig(absSiteDir: string, absSrcDir: string): string {
  const relSrc = relative(absSiteDir, absSrcDir)
  const relOut = relative(absSiteDir, join(BUILD_TMP, 'output', 'root'))
  const vpDir = join(absSiteDir, '.vitepress')
  const relShared = relative(vpDir, join(MAIN_VP, 'config', 'shared')).replace(/\\/g, '/')
  const relNav = relative(vpDir, join(MAIN_VP, 'config', 'nav')).replace(/\\/g, '/')
  const relSidebar = relative(vpDir, join(MAIN_VP, 'config', 'sidebar')).replace(/\\/g, '/')
  const relTagsManifest = relative(vpDir, join(MAIN_VP, 'config', 'tags-manifest')).replace(/\\/g, '/')
  const relContributors = relative(vpDir, join(MAIN_VP, 'config', 'article-contributors')).replace(/\\/g, '/')

  return `import { defineConfig } from 'vitepress'
import withDrawio from '@dhlx/vitepress-plugin-drawio'
import { sharedBase, sharedThemeConfig, sharedEnThemeConfig, makeSocialLinks } from '${relShared}'
import { navEn } from '${relNav}'
import { buildSidebar } from '${relSidebar}'
import { applyTagsPageData } from '${relTagsManifest}'
import { applyArticleContributors } from '${relContributors}'

export default withDrawio(defineConfig({
  ...sharedBase,
  srcDir: '${relSrc.replace(/\\/g, '/')}',
  outDir: '${relOut.replace(/\\/g, '/')}',
  // 根站 srcDir 只有 index/tags/bookmarks(中英),首页正文链向各卷的入口物理不存在,
  // 只忽略各卷挂载前缀(含 /en 侧);根站页面之间的链接(/tags /bookmarks /en/tags...)仍被死链检查覆盖。
  ignoreDeadLinks: ${JSON.stringify([
    ...VOLUMES.flatMap(v => [v.urlPrefix, `${v.urlPrefix}/**`, `/en${v.urlPrefix}`, `/en${v.urlPrefix}/**`]),
  ])},
  transformPageData(pageData) { applyTagsPageData(pageData); applyArticleContributors(pageData) },
  title: '现代 C++ 教程',
  description: '系统化的现代 C++ 教程 — 从基础入门到领域实战',
  lang: 'zh-CN',
  locales: {
    root: { label: '中文', lang: 'zh-CN', title: '现代 C++ 教程', description: '系统化的现代 C++ 教程 — 从基础入门到领域实战' },
    en: { label: 'English', lang: 'en-US', title: 'Modern C++ Tutorial', description: 'A systematic modern C++ tutorial', link: '/en/',
      themeConfig: { nav: navEn, socialLinks: makeSocialLinks('/Tutorial_AwesomeModernCPP/en/community/join'), editLink: { pattern: 'https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/edit/main/documents/:path', text: 'Edit this page on GitHub' } } },
  },
  themeConfig: {
    ...sharedThemeConfig(),
    sidebar: buildSidebar(),
  },
}), {
  width: '100%',
  height: '600px',
  darkMode: 'auto',
  resize: true,
  // 不传 zoom: 会变成每图 toolbar 配置 → GraphViewer 渲染 body 级悬浮工具条,
  // 滚动后飘在图外压正文(2026-09-05 幽灵工具条真凶), 勿再加回
})
`
}

// ── Build Tasks ─────────────────────────────────────────────

interface BuildTask {
  id: string                // e.g. "vol1-zh", "vol1-en"
  vol: Volume
  lang: 'zh' | 'en'
  cacheKey: string          // hash of shared inputs and this volume's inputs
  cached: boolean           // can skip build?
}

interface SearchIndexSource {
  dir: string
  lang: 'zh' | 'en' | 'mixed'
}

function prepareVolume(vol: Volume, lang: 'zh' | 'en', manifest: Manifest, buildInputsHash: string): BuildTask {
  const id = lang === 'en' ? `${vol.name}-en` : vol.name
  const cacheKey = `${buildInputsHash}-${hashVolumeInputs(PROJECT_ROOT, vol.srcDir, lang)}`
  const prev = manifest[id]
  const cached = !FORCE_REBUILD && prev && prev.hash === cacheKey && existsSync(join(CACHE_DIR, 'output', id))
  return { id, vol, lang, cacheKey, cached }
}

function execFileAsync(file: string, args: string[], opts?: { cwd?: string }): Promise<void> {
  return new Promise((resolve, reject) => {
    execFile(file, args, { cwd: opts?.cwd ?? PROJECT_ROOT }, (err, stdout, stderr) => {
      if (stdout) process.stdout.write(stdout)
      if (stderr) process.stderr.write(stderr)
      if (err) reject(err)
      else resolve()
    })
  })
}

async function buildVolume(task: BuildTask): Promise<string> {
  const { id, vol, lang } = task
  const volDocDir = lang === 'en' ? join(DOCUMENTS, 'en', vol.srcDir) : join(DOCUMENTS, vol.srcDir)
  const srcDirName = id
  const volSrcDir = join(BUILD_TMP, `src-${srcDirName}`)
  const tmpSite = join(BUILD_TMP, `site-${srcDirName}`)
  const volOutput = join(BUILD_TMP, 'output', srcDirName)
  const cachedOutput = join(CACHE_DIR, 'output', srcDirName)

  // Cached output can be consumed directly during the serialized merge phase.
  if (task.cached) {
    log(`  ${id}: ✓ cached (unchanged)`)
    return cachedOutput
  }

  const mdCount = countMdFiles(volDocDir)
  log(`  ${id}: building ${mdCount} files...`)

  // Prepare source
  if (lang === 'en') {
    mkdirSync(join(volSrcDir, 'en'), { recursive: true })
    cpSync(volDocDir, join(volSrcDir, 'en', vol.srcDir), { recursive: true })
    if (vol.srcDir === 'compilation') {
      const sharedAssets = join(DOCUMENTS, 'compilation', 'compilation-linking-2-reuse-concept')
      if (existsSync(sharedAssets)) {
        const assetDest = join(volSrcDir, 'en', vol.srcDir, 'compilation-linking-2-reuse-concept')
        rmSync(assetDest, { recursive: true, force: true })
        cpSync(sharedAssets, assetDest, { recursive: true })
      }
    }
    // 中文侧图片资产回拷(en 正文卷内相对路径引图,资产不在 en 源码树)
    copyZhAssets(vol.srcDir, join(volSrcDir, 'en', vol.srcDir))
  } else {
    mkdirSync(volSrcDir, { recursive: true })
    cpSync(volDocDir, join(volSrcDir, vol.srcDir), { recursive: true })
  }

  // Prepare site
  mkdirSync(join(tmpSite, '.vitepress'), { recursive: true })
  writeFileSync(join(tmpSite, '.vitepress', 'config.ts'), generateVolumeConfig(vol, lang, tmpSite, volSrcDir))
  symlinkDir(join(MAIN_VP, 'theme'), join(tmpSite, '.vitepress', 'theme'))
  symlinkDir(join(MAIN_VP, 'plugins'), join(tmpSite, '.vitepress', 'plugins'))
  // 静态资源走 documents/public:root 构建把它拷进 srcDir,VitePress 只认 <srcDir>/public
  // (曾经的 .vitepress/public 符号链接从未被 VitePress 读取,线上 favicon 404 即此因)

  const t0 = Date.now()
  await execFileAsync(process.execPath, [VITEPRESS_BIN, 'build', relative(PROJECT_ROOT, tmpSite)])
  const elapsed = ((Date.now() - t0) / 1000).toFixed(1)

  if (!existsSync(volOutput)) throw new Error(`${id}: output dir not found after build`)
  log(`  ${id}: ✓ built in ${elapsed}s (${mdCount} files, ${memMB()})`)

  return volOutput
}

// ── FS Resilience (Windows transients) ──────────────────────

/** Error codes observed as transient Windows build-I/O failures. */
function isTransientFsError(error: unknown): boolean {
  const code = (error as NodeJS.ErrnoException).code
  return code === 'ENOENT' || code === 'ESRCH'
}

/**
 * Retry a filesystem operation that Windows may transiently fail: external
 * scanners (antivirus / search indexer) can make a freshly written path
 * briefly invisible. Non-Windows platforms get a single attempt so that a
 * genuinely missing file still fails the build loudly.
 */
async function retryFs<T>(label: string, fn: () => T): Promise<T> {
  const attempts = process.platform === 'win32' ? 3 : 1
  for (let attempt = 1; ; attempt++) {
    try {
      return fn()
    } catch (error) {
      const code = (error as NodeJS.ErrnoException).code
      if (!isTransientFsError(error) || attempt === attempts) throw error
      log(`  ${label}: ${code}, retrying (${attempt}/${attempts})`)
      await new Promise<void>((resolve) => setTimeout(resolve, 100))
    }
  }
}

/** Refresh one private cache entry after all VitePress child processes finish. */
async function saveVolumeToCache(id: string, volOutput: string): Promise<void> {
  const cachedOutput = join(CACHE_DIR, 'output', id)
  mkdirSync(join(CACHE_DIR, 'output'), { recursive: true })
  await retryFs(`${id}: cache copy`, () => {
    rmSync(cachedOutput, { recursive: true, force: true })
    cpSync(volOutput, cachedOutput, { recursive: true })
  })
}

/** Run tasks with limited concurrency */
async function runParallel<T>(tasks: T[], fn: (t: T) => Promise<void>, limit: number): Promise<void> {
  let idx = 0
  const workers: Promise<void>[] = []
  for (let i = 0; i < Math.min(limit, tasks.length); i++) {
    workers.push((async () => {
      while (idx < tasks.length) {
        const task = tasks[idx++]
        if (task) await fn(task)
      }
    })())
  }
  await Promise.all(workers)
}

// ── Cross-Volume Data Unification ────────────────────────────

async function unifyCrossVolumeData(distDir: string) {
  logStep('Step 3.5/4: Unifying cross-volume hash maps & site data')

  const htmlFiles: string[] = []
  const missingFiles = new Set<string>()

  // Every volume copy is awaited (serialized in main()) before this step,
  // so an ENOENT here is never an in-process race. On Windows an external
  // scanner (antivirus / search indexer) can still make a freshly written
  // file briefly invisible: retryFs absorbs exactly that blip, and the
  // guards below fail the build loudly when a file stays missing.
  async function readHtmlFile(path: string): Promise<string | undefined> {
    try {
      return await retryFs(`unify read ${relative(PROJECT_ROOT, path)}`, () => readFileSync(path, 'utf-8'))
    } catch (error) {
      if ((error as NodeJS.ErrnoException).code !== 'ENOENT') throw error
      if (!missingFiles.has(path)) {
        missingFiles.add(path)
        log(`  ⚠ HTML missing after retries: ${relative(PROJECT_ROOT, path)}`)
      }
      return undefined
    }
  }

  async function walk(d: string) {
    const entries = await retryFs(`unify walk ${relative(PROJECT_ROOT, d)}`, () =>
      readdirSync(d, { withFileTypes: true }))
    for (const e of entries) {
      const full = join(d, e.name)
      if (e.isDirectory()) await walk(full)
      else if (e.name.endsWith('.html')) htmlFiles.push(full)
    }
  }
  await walk(distDir)
  if (htmlFiles.length === 0) throw new Error(`no HTML files under ${relative(PROJECT_ROOT, distDir)} — dist assembly failed`)
  log(`  Found ${htmlFiles.length} HTML files`)

  // 1. Collect all hash map entries and find the root site data
  const mergedHashMap: Record<string, string> = {}
  let rootSiteDataExpr = ''

  for (const f of htmlFiles) {
    const c = await readHtmlFile(f)
    if (c === undefined) continue

    // Extract hash map — captured content is JS string literal (has \" escaping)
    const hmMatch = c.match(/__VP_HASH_MAP__\s*=\s*JSON\.parse\("(.+?)"\)/)
    if (hmMatch) {
      try {
        const mapObj: Record<string, string> = JSON.parse(new Function(`return "${hmMatch[1]}"`)())
        Object.assign(mergedHashMap, mapObj)
      } catch { /* skip */ }
    }

    // Extract site data expression — use root's (has full sidebar/nav)
    if (f === join(distDir, 'index.html')) {
      const sdMatch = c.match(/__VP_SITE_DATA__\s*=\s*JSON\.parse\("(.+?)"\)/)
      if (sdMatch) rootSiteDataExpr = sdMatch[1]
    }
  }

  const totalEntries = Object.keys(mergedHashMap).length
  log(`  Merged hash map: ${totalEntries} entries`)
  log(`  Root site data: ${rootSiteDataExpr ? 'found' : 'MISSING'}`)
  if (!rootSiteDataExpr) throw new Error('root site data missing from dist/index.html — refusing to ship volume-local site data')

  // 2. Build replacement expressions using JSON.stringify for proper JS string literal escaping
  const hmJsLiteral = JSON.stringify(JSON.stringify(mergedHashMap))

  let patched = 0
  for (const f of htmlFiles) {
    let c = await readHtmlFile(f)
    if (c === undefined) continue
    let changed = false

    // Replace hash map
    const hmReplace = c.replace(
      /__VP_HASH_MAP__\s*=\s*JSON\.parse\(".+?"\)/,
      `__VP_HASH_MAP__=JSON.parse(${hmJsLiteral})`
    )
    if (hmReplace !== c) { c = hmReplace; changed = true }

    // Replace site data with root's (full nav/sidebar) — skip root itself
    if (rootSiteDataExpr && f !== join(distDir, 'index.html')) {
      const sdReplace = c.replace(
        /__VP_SITE_DATA__\s*=\s*JSON\.parse\(".+?"\)/,
        `__VP_SITE_DATA__=JSON.parse("${rootSiteDataExpr}")`
      )
      if (sdReplace !== c) { c = sdReplace; changed = true }
    }

    if (changed) {
      writeFileSync(f, c)
      patched++
    }
  }
  log(`  Patched ${patched} files with unified data`)
  if (missingFiles.size > 0) {
    const sample = [...missingFiles].slice(0, 5).map((p) => relative(PROJECT_ROOT, p)).join(', ')
    throw new Error(`${missingFiles.size} HTML file(s) missing after retries: ${sample}${missingFiles.size > 5 ? ', …' : ''}`)
  }
}

// ── Search Index Merge ──────────────────────────────────────

function findSearchIndexFiles(dir: string): Map<'root' | 'en', string> {
  const result = new Map<'root' | 'en', string>()
  const chunksDir = join(dir, 'assets', 'chunks')
  if (!existsSync(chunksDir)) return result
  for (const f of readdirSync(chunksDir)) {
    const m = f.match(/^@localSearchIndex(root|en)\.[^.]+\.js$/)
    if (m) result.set(m[1] as 'root' | 'en', join(chunksDir, f))
  }
  return result
}

type SerializedSearchIndex = {
  documentCount: number
  nextId: number
  documentIds: Record<string, string>
  fieldIds: Record<string, number>
  fieldLength: Record<string, number[]>
  averageFieldLength: number[]
  storedFields: Record<string, Record<string, unknown>>
  dirtCount: number
  index: Array<[string, Record<string, Record<string, number>>]>
  serializationVersion: number
}

function findSearchIndexExportStart(content: string): number {
  let match: RegExpExecArray | null
  let exportStart = -1
  const exportPattern = /;?\s*export\s*\{/g
  while ((match = exportPattern.exec(content)) !== null) {
    exportStart = match.index
  }
  return exportStart
}

function extractSearchIndex(indexPath: string): SerializedSearchIndex | null {
  const content = readFileSync(indexPath, 'utf-8')
  const assignment = content.match(/^const\s+\w+\s*=\s*/)
  const exportStart = findSearchIndexExportStart(content)
  if (!assignment || exportStart === -1) {
    log(`  ⚠ Could not parse: ${relative(PROJECT_ROOT, indexPath)}`)
    return null
  }
  let expr = content.slice(assignment[0].length, exportStart).trim()
  if (expr.endsWith(';')) expr = expr.slice(0, -1).trim()
  const jsonStr: string = new Function(`return (${expr})`)()
  return JSON.parse(jsonStr)
}

function mergeSerializedSearchIndexes(indexes: SerializedSearchIndex[]): SerializedSearchIndex {
  if (indexes.length === 0) throw new Error('No search indexes to merge')

  const fieldIds = indexes[0].fieldIds
  const fieldCount = Object.keys(fieldIds).length
  const merged: SerializedSearchIndex = {
    documentCount: 0,
    nextId: 0,
    documentIds: {},
    fieldIds,
    fieldLength: {},
    averageFieldLength: Array(fieldCount).fill(0),
    storedFields: {},
    dirtCount: 0,
    index: [],
    serializationVersion: indexes[0].serializationVersion,
  }

  const termIndex = new Map<string, Record<string, Record<string, number>>>()
  const fieldLengthSums = Array(fieldCount).fill(0)

  for (const data of indexes) {
    const localToGlobal = new Map<string, string>()
    const fieldMap = new Map<string, string>()

    for (const [fieldName, localFieldId] of Object.entries(data.fieldIds)) {
      const targetFieldId = fieldIds[fieldName]
      if (targetFieldId === undefined) {
        throw new Error(`Incompatible search field: ${fieldName}`)
      }
      fieldMap.set(String(localFieldId), String(targetFieldId))
    }

    for (const [localId, url] of Object.entries(data.documentIds)) {
      const globalId = String(merged.nextId++)
      localToGlobal.set(localId, globalId)
      merged.documentIds[globalId] = url
      merged.storedFields[globalId] = data.storedFields[localId] || {}
      const lengths = data.fieldLength[localId] || []
      merged.fieldLength[globalId] = Array(fieldCount).fill(0)
      for (const [localFieldId, targetFieldId] of fieldMap) {
        const len = lengths[Number(localFieldId)] || 0
        const targetIndex = Number(targetFieldId)
        merged.fieldLength[globalId][targetIndex] = len
        fieldLengthSums[targetIndex] += len
      }
    }

    merged.dirtCount += data.dirtCount || 0

    for (const [term, postings] of data.index) {
      const mergedPostings = termIndex.get(term) || {}
      for (const [localFieldId, docs] of Object.entries(postings)) {
        const targetFieldId = fieldMap.get(localFieldId)
        if (targetFieldId === undefined) continue
        const fieldPostings = mergedPostings[targetFieldId] || {}
        for (const [localId, frequency] of Object.entries(docs)) {
          const globalId = localToGlobal.get(localId)
          if (globalId === undefined) continue
          fieldPostings[globalId] = (fieldPostings[globalId] || 0) + frequency
        }
        mergedPostings[targetFieldId] = fieldPostings
      }
      termIndex.set(term, mergedPostings)
    }
  }

  merged.documentCount = Object.keys(merged.documentIds).length
  merged.averageFieldLength = fieldLengthSums.map((sum) => merged.documentCount > 0 ? sum / merged.documentCount : 0)
  merged.index = [...termIndex.entries()]
  return merged
}

function buildSearchIndexJs(index: SerializedSearchIndex): string {
  const json = JSON.stringify(index)
  // Double-stringify to get a properly escaped JS string literal (handles backticks, quotes, etc.)
  return `const e=${JSON.stringify(json)};export{e as default};`
}

async function mergeSearchIndexes(sources: SearchIndexSource[], finalDist: string) {
  logStep('Step 3/4: Merging search indexes')

  const indexesByLang: Record<'zh' | 'en', SerializedSearchIndex[]> = { zh: [], en: [] }
  const targetsByLang: Record<'zh' | 'en', Set<string>> = { zh: new Set(), en: new Set() }

  for (const source of sources) {
    for (const [locale, indexPath] of findSearchIndexFiles(source.dir)) {
      const lang = source.lang === 'mixed'
        ? (locale === 'en' ? 'en' : 'zh')
        : source.lang
      const index = extractSearchIndex(indexPath)
      if (!index) continue
      log(`  ${lang}: ${index.documentCount} docs from ${relative(PROJECT_ROOT, source.dir)} (${locale})`)
      indexesByLang[lang].push(index)

      const target = join(finalDist, 'assets', 'chunks', basename(indexPath))
      if (existsSync(target)) {
        targetsByLang[lang].add(target)
      } else {
        log(`  ⚠ ${lang}: target missing for ${basename(indexPath)}`)
      }
    }
  }

  for (const lang of ['zh', 'en'] as const) {
    const indexes = indexesByLang[lang]
    if (indexes.length === 0) { log(`  ${lang}: no indexes, skipping`); continue }
    const mergedIndex = mergeSerializedSearchIndexes(indexes)
    log(`  ${lang}: merging ${mergedIndex.documentCount} total docs...`)
    const js = buildSearchIndexJs(mergedIndex)
    const allTargets = [...targetsByLang[lang]]
    if (allTargets.length === 0) {
      log(`  ⚠ ${lang}: no target index files in final dist!`)
      continue
    }
    writeFileSync(allTargets[0], js)
    const canonicalName = basename(allTargets[0])
    const stub = `export{default}from"./${canonicalName}";`
    for (let i = 1; i < allTargets.length; i++) {
      writeFileSync(allTargets[i], stub)
    }
    const savedMB = ((js.length - stub.length) * (allTargets.length - 1) / 1024 / 1024).toFixed(1)
    log(`  ${lang}: ✓ 1 canonical + ${allTargets.length - 1} stubs (saved ${savedMB} MB)`)
  }
}

// ── Main ────────────────────────────────────────────────────

async function main() {
  logStep('Split Build — VitePress per-volume build')
  log(`  Project:     ${PROJECT_ROOT}`)
  log(`  Concurrency: ${CONCURRENCY}`)
  log(`  Force:       ${FORCE_REBUILD}`)
  log(`  Memory:      ${memMB()}`)
  const start = Date.now()

  // ── Prepare ─────────────────────────────────────────────
  ensureClean(BUILD_TMP)
  ensureClean(DIST_FINAL)
  mkdirSync(join(BUILD_TMP, 'output'), { recursive: true })

  const manifest = readManifest()
  const buildInputsHash = hashBuildInputs(PROJECT_ROOT)

  // ── Step 1: Build root ──────────────────────────────────
  logStep('Step 1/4: Building root site (index, tags)')

  const rootSrcDir = join(BUILD_TMP, 'root-src')
  mkdirSync(rootSrcDir, { recursive: true })
  for (const f of ['index.md', 'tags.md', 'bookmarks.md']) {
    const s = join(DOCUMENTS, f)
    if (existsSync(s)) cpSync(s, join(rootSrcDir, f))
  }
  // public/ 内的静态资源(favicon/logo/QQ 群二维码等)会被 VitePress 从 <srcDir>/public
  // 复制到产物根目录——这是 VitePress 唯一会搬运的 public 位置
  for (const asset of ['public', 'images', 'stylesheets', 'javascripts', 'robots.txt', 'Awesome-Embedded.png', 'Awesome-Embedded.ico']) {
    const s = join(DOCUMENTS, asset)
    if (existsSync(s)) cpSync(s, join(rootSrcDir, asset), statSync(s).isDirectory() ? { recursive: true } : undefined)
  }
  if (existsSync(join(DOCUMENTS, 'en'))) {
    mkdirSync(join(rootSrcDir, 'en'), { recursive: true })
    for (const f of ['index.md', 'tags.md', 'bookmarks.md']) {
      const s = join(DOCUMENTS, 'en', f)
      if (existsSync(s)) cpSync(s, join(rootSrcDir, 'en', f))
    }
  }

  const rootTmpSite = join(BUILD_TMP, 'site-root')
  mkdirSync(join(rootTmpSite, '.vitepress'), { recursive: true })
  writeFileSync(join(rootTmpSite, '.vitepress', 'config.ts'), generateRootConfig(rootTmpSite, rootSrcDir))
  symlinkDir(join(MAIN_VP, 'theme'), join(rootTmpSite, '.vitepress', 'theme'))
  symlinkDir(join(MAIN_VP, 'plugins'), join(rootTmpSite, '.vitepress', 'plugins'))

  const rootT0 = Date.now()
  await execFileAsync(process.execPath, [VITEPRESS_BIN, 'build', '.'], { cwd: rootTmpSite })
  const rootOutput = join(BUILD_TMP, 'output', 'root')
  if (existsSync(rootOutput)) cpSync(rootOutput, DIST_FINAL, { recursive: true })
  log(`  Root: ${((Date.now() - rootT0) / 1000).toFixed(1)}s`)

  // ── Step 2: Build volumes in parallel ────────────────────
  logStep('Step 2/4: Building volumes (parallel)')

  // Collect build tasks
  const tasks: BuildTask[] = []
  for (const vol of VOLUMES) {
    for (const lang of ['zh', 'en'] as const) {
      const volDocDir = lang === 'en' ? join(DOCUMENTS, 'en', vol.srcDir) : join(DOCUMENTS, vol.srcDir)
      if (!existsSync(volDocDir)){ 
        log(`  ${volDocDir}: source dir missing, skipping`)
        continue
      }
      tasks.push(prepareVolume(vol, lang, manifest, buildInputsHash))
    }
  }

  const cachedCount = tasks.filter(t => t.cached).length
  const buildCount = tasks.length - cachedCount
  log(`  Tasks: ${tasks.length} total, ${cachedCount} cached, ${buildCount} to build`)
  log(`  Concurrency: ${CONCURRENCY}\n`)

  const searchSources: SearchIndexSource[] = [{ dir: rootOutput, lang: 'mixed' }]
  const newManifest: Manifest = {}
  const volumeOutputs = new Map<string, string>()

  await runParallel(tasks, async (task) => {
    const volOutput = await buildVolume(task)
    volumeOutputs.set(task.id, volOutput)
  }, CONCURRENCY)

  // Merge only after every VitePress process has exited. Besides keeping the
  // final output deterministic, this avoids recursive Windows copies racing
  // with active volume builds on the same filesystem.
  for (const task of tasks) {
    const volOutput = volumeOutputs.get(task.id)
    if (!volOutput) throw new Error(`${task.id}: build output missing`)
    if (!task.cached) await saveVolumeToCache(task.id, volOutput)
    searchSources.push({ dir: volOutput, lang: task.lang })
    cpSync(volOutput, DIST_FINAL, { recursive: true })
    newManifest[task.id] = { hash: task.cacheKey, timestamp: new Date().toISOString() }
  }

  // ── Step 2.5: Legacy URL redirects ──────────────────────
  // 文档目录改名后，旧 URL 不应 404：按下方改名记录扫描新目录里的文章，
  // 在旧地址处生成 meta-refresh 跳转页，指到新地址。
  writeLegacyRedirects(DIST_FINAL)
  writeLegacyFileRedirects(DIST_FINAL)

  // ── Step 3: Merge search indexes ────────────────────────
  await mergeSearchIndexes(searchSources, DIST_FINAL)

  // ── Step 3.5: Unify hash maps and site data ─────────────
  await unifyCrossVolumeData(DIST_FINAL)

  // Make code examples available to interactive client-side components.
  if (existsSync(CODE_EXAMPLES)) {
    const examplesOutput = join(DIST_FINAL, 'code', 'examples')
    mkdirSync(join(DIST_FINAL, 'code'), { recursive: true })
    if (existsSync(examplesOutput)) rmSync(examplesOutput, { recursive: true })
    cpSync(CODE_EXAMPLES, examplesOutput, { recursive: true })
  }

  // 题目目录四件套同理(答题卡组件运行时 fetch),随后生成周列表 manifest
  // (生成器内部 parseQuizConfig 校验所有 quiz.json,坏配置让构建失败)
  if (existsSync(WEEKLY_PROBLEMS_CODE)) {
    const weeklyOutput = WEEKLY_DIST_ROOT
    mkdirSync(join(DIST_FINAL, 'code', 'volumn_codes'), { recursive: true })
    if (existsSync(weeklyOutput)) rmSync(weeklyOutput, { recursive: true })
    cpSync(WEEKLY_PROBLEMS_CODE, weeklyOutput, { recursive: true })
    const { generateWeeklyManifest } = await import('../site/.vitepress/config/weekly-manifest.ts')
    writeFileSync(join(weeklyOutput, 'manifest.json'), generateWeeklyManifest(PROJECT_ROOT))
  }

  // ── Step 4: Finalize ────────────────────────────────────
  logStep('Step 4/4: Finalizing')
  rmSync(BUILD_TMP, { recursive: true })
  writeManifest(newManifest)

  let outputFiles = 0
  function countFiles(d: string) { for (const e of readdirSync(d, { withFileTypes: true })) { if (e.isDirectory()) countFiles(join(d, e.name)); else outputFiles++ } }
  countFiles(DIST_FINAL)

  const elapsed = ((Date.now() - start) / 1000).toFixed(1)
  log(`\n  ═══ Build Summary ═══`)
  log(`  Status:   ✓ SUCCESS`)
  log(`  Time:     ${elapsed}s (${cachedCount} cached, ${buildCount} built)`)
  log(`  Output:   ${relative(PROJECT_ROOT, DIST_FINAL)} (${outputFiles} files)`)
  log(`  Memory:   ${memMB()}`)
  log(`  Tip:      Use --force for full rebuild, BUILD_CONCURRENCY=N to adjust parallelism`)
}

main().catch((err) => {
  log('\n  BUILD FAILED')
  console.error(err)
  process.exit(1)
})
