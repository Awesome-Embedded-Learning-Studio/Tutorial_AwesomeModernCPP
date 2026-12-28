// node scripts/import_cppos.mjs ../micro-forge
// 从 micro-forge 的 cppos 验收目录更新网页镜像。站点构建不依赖交叉工具链。
import { execFileSync } from 'node:child_process'
import { createHash } from 'node:crypto'
import { copyFileSync, mkdirSync, readFileSync, readdirSync, writeFileSync } from 'node:fs'
import { join, resolve } from 'node:path'

const root = resolve(import.meta.dirname, '..')
const forge = resolve(process.argv[2] ?? '../micro-forge')
const output = join(root, 'documents/public/cppos')
const docs = join(root, 'documents/vol8-domains/operating-system/cppos')
const chapters = readdirSync(join(root, 'code/volumn_codes/vol8-labs/cppos')).filter(id => /^ch\d\d-/.test(id)).sort()
mkdirSync(output, { recursive: true })

function asset(name) {
  const bytes = readFileSync(join(output, name))
  const md5 = createHash('md5').update(bytes).digest('hex')
  // loupe 按 URL 缓存内核，更新内容后让浏览器重新下载。
  return { url: `/cppos/${name}?v=${md5}`, bytes: bytes.length, md5 }
}

copyFileSync(join(forge, 'build-wasm-rv64/engine-rv64.wasm'), join(output, 'engine-rv64.wasm'))
const presets = chapters.map(id => {
  const label = readFileSync(join(docs, id, 'index.md'), 'utf8').match(/^# (.+)$/m)?.[1]
  if (!label) throw new Error(`缺少 ${id} 的章节标题`)
  const name = `${id}.elf`
  execFileSync('llvm-strip', ['--strip-all', '-o', join(output, name), join(forge, 'build-cppos', id, 'kernel.elf')])
  return { id, label, elf: asset(name), serial: { lineEnding: 'lf' } }
})
writeFileSync(join(root, 'site/.vitepress/theme/components/cppos.json'),
  JSON.stringify({ engine: asset('engine-rv64.wasm'), presets }, null, 2) + '\n')
