import assert from 'node:assert/strict'
import { execFileSync } from 'node:child_process'
import { mkdtempSync, mkdirSync, rmSync, writeFileSync } from 'node:fs'
import { tmpdir } from 'node:os'
import { dirname, join } from 'node:path'
import test, { type TestContext } from 'node:test'
import { hashBuildInputs, hashVolumeInputs } from '../build-cache'
import { planBuild, selectTasks } from '../build-plan'

test('site matrix covers each uncached volume exactly once and always builds root', () => {
  const tasks = Array.from({ length: 41 }, (_, i) => ({ id: `vol${i}`, cached: i % 3 === 0 }))
  const [root, ...parts] = planBuild(tasks)
  assert.deepEqual(root, { name: 'root', ids: 'root' })
  assert.equal(parts.length, 8)
  assert.equal(new Set(parts.map(p => p.name)).size, parts.length)
  const scheduled = parts.flatMap(p => selectTasks(tasks, p.ids).map(t => t.id))
  assert.deepEqual(scheduled.sort(), tasks.filter(t => !t.cached).map(t => t.id).sort())
  assert.deepEqual(planBuild(tasks.filter(t => t.cached)), [root])
  assert.equal(planBuild(tasks.slice(0, 2)).length, 2)
  assert.throws(() => selectTasks(tasks, 'vol1,vol1'))
  assert.throws(() => selectTasks(tasks, 'unknown'))
})

const volumes = ['vol1-fundamentals', 'vol2-modern-features', 'compilation', 'community', 'weekly-problems']

function fixture(t: TestContext, withGit = true) {
  const root = mkdtempSync(join(tmpdir(), 'build-cache-'))
  t.after(() => rmSync(root, { recursive: true, force: true }))
  const write = (path: string, content: string) => {
    const full = join(root, path)
    mkdirSync(dirname(full), { recursive: true })
    writeFileSync(full, content)
  }
  const git = (...args: string[]) => execFileSync('git', args, {
    cwd: root, encoding: 'utf8', stdio: ['ignore', 'pipe', 'pipe'],
  }).trim()
  const commit = (message: string) => {
    git('add', '.')
    git('commit', '-qm', message)
  }

  for (const dir of volumes) {
    for (const prefix of ['documents', 'documents/en']) {
      write(`${prefix}/${dir}/index.md`, `# ${dir}\n`)
      write(`${prefix}/${dir}/article.md`, '# Article\n\nOriginal text.\n')
    }
  }
  write('site/.vitepress/config/shared.ts', 'export const shared = {}\n')
  write('site/.vitepress/theme/style.css', 'body { color: black }\n')
  write('scripts/build.ts', '// build entry\n')
  write('scripts/build-cache.ts', '// cache implementation\n')
  write('scripts/build_asm_playground.ts', '// assemble assets\n')
  write('scripts/tags.json', '{}\n')
  write('package.json', '{}\n')
  write('pnpm-lock.yaml', 'lockfileVersion: 9\n')

  if (withGit) {
    git('init', '-q')
    git('config', 'user.name', 'Cache Fixture')
    git('config', 'user.email', 'cache@example.test')
    git('config', 'commit.gpgsign', 'false')
    git('config', 'core.autocrlf', 'false')
    git('config', 'core.hooksPath', join(root, 'no-hooks'))
    commit('Initial documents')
  }
  return { root, write, git, commit }
}

function keys(root: string): Record<string, string> {
  const shared = hashBuildInputs(root)
  return Object.fromEntries(volumes.flatMap(dir => ['zh', 'en'].map(lang => [
    `${dir}/${lang}`, `${shared}-${hashVolumeInputs(root, dir, lang as 'zh' | 'en')}`,
  ])))
}

function assertChanged(before: Record<string, string>, after: Record<string, string>, expected: string[]) {
  assert.deepEqual(Object.keys(before).filter(key => before[key] !== after[key]).sort(), expected.sort())
}

test('a document edit and commit rebuild its language pair while unrelated volumes keep their keys', t => {
  const { root, write, commit } = fixture(t)
  const shared = hashBuildInputs(root)
  const before = keys(root)
  write('documents/vol1-fundamentals/article.md', '# Article\n\nCorrected text.\n')
  const changed = ['vol1-fundamentals/zh', 'vol1-fundamentals/en']
  assertChanged(before, keys(root), changed)
  commit('Correct one article')
  assert.equal(hashBuildInputs(root), shared)
  assertChanged(before, keys(root), changed)
})

test('amending attribution or dates without changing Markdown invalidates only the affected volume', t => {
  const { root, write, commit, git } = fixture(t)
  write('documents/vol1-fundamentals/article.md', '# Revision\n')
  commit('Revise one article')
  const before = keys(root)
  const tree = git('rev-parse', 'HEAD^{tree}')
  git('commit', '--amend', '-qm', 'Correct attribution', '--author=Revision <revision@example.test>', '--date=2026-01-02T00:00:00Z')
  assert.equal(git('rev-parse', 'HEAD^{tree}'), tree)
  assertChanged(before, keys(root), ['vol1-fundamentals/zh', 'vol1-fundamentals/en'])
})

test('an English-only edit does not invalidate its Chinese source or other volumes', t => {
  const { root, write, commit } = fixture(t)
  const before = keys(root)
  write('documents/en/vol1-fundamentals/article.md', '# Improved translation\n')
  commit('Improve translation')
  assertChanged(before, keys(root), ['vol1-fundamentals/en'])
})

test('unrelated commits leave every volume reusable', t => {
  const { root, write, commit, git } = fixture(t)
  const before = keys(root)
  write('README.md', '# New release\n')
  commit('Prepare release')
  assertChanged(before, keys(root), [])
  git('commit', '--allow-empty', '-qm', 'Unrelated empty commit')
  assertChanged(before, keys(root), [])
})

test('English tracks source credits, volume metadata and shared assets', t => {
  const { root, write } = fixture(t)
  let before = keys(root)
  for (const [path, content] of [
    ['documents/vol1-fundamentals/article.md', '---\ncontributors: []\n---\n# Article\n'],
    ['documents/vol1-fundamentals/index.md', '# Updated sidebar title\n'],
    ['documents/vol1-fundamentals/diagram.svg', '<svg xmlns="http://www.w3.org/2000/svg"/>\n'],
  ]) {
    write(path, content)
    const after = keys(root)
    assertChanged(before, after, ['vol1-fundamentals/zh', 'vol1-fundamentals/en'])
    before = after
  }
})

test('source community metadata and the compilation subtree also invalidate their English counterparts', t => {
  const { root, write } = fixture(t)
  const before = keys(root)
  write('documents/community/incoming/new.md', '---\ncommunity_category: engineering\ncontributors: []\n---\n# New article\n')
  write('documents/compilation/compilation-linking-2-reuse-concept/source.md', '# Shared compilation source\n')
  assertChanged(before, keys(root), ['community/zh', 'community/en', 'compilation/zh', 'compilation/en'])
})

test('weekly quiz metadata and solution authors invalidate weekly pages without affecting other volumes', t => {
  const { root, write } = fixture(t)
  const before = keys(root)
  write('code/volumn_codes/weekly-problems/week-01/problem/quiz.json', '{"title":"Quiz"}\n')
  const quiz = keys(root)
  assertChanged(before, quiz, ['weekly-problems/zh'])
  write('code/volumn_codes/weekly-problems/week-01/problem/solution/alice/answer.md', '# Answer\n')
  const answer = keys(root)
  assertChanged(quiz, answer, ['weekly-problems/zh'])
  write('code/volumn_codes/weekly-problems/week-01/problem/solution/alice/solution.cpp', '// Updated runtime source\n')
  assertChanged(answer, keys(root), [])
})

test('shared rendering, dependency and build changes invalidate every volume', t => {
  const { root, write } = fixture(t)
  let before = keys(root)
  for (const path of [
    'site/.vitepress/theme/style.css', 'site/.vitepress/config/shared.ts',
    'site/.vitepress/plugins/plugin.ts', 'documents/images/screenshots/home.png',
    'package.json', 'pnpm-lock.yaml',
    'scripts/build.ts', 'scripts/build-cache.ts', 'scripts/build_asm_playground.ts', 'scripts/tags.json',
  ]) {
    write(path, `changed: ${path}\n`)
    const after = keys(root)
    assertChanged(before, after, Object.keys(before))
    before = after
  }
})

test('generated output, dev caches and site tests do not invalidate shared rendering inputs', t => {
  const { root, write, commit } = fixture(t)
  const before = keys(root)
  for (const path of [
    'site/.vitepress/cache/deps/generated.js', 'site/.vitepress/dist/index.html',
    'site/.vitepress/.build-cache/manifest.json', 'site/.vitepress/.search-cache/bundle.json',
    'site/.vitepress/config/shared.test.ts', 'site/.vitepress/theme/README.md',
  ]) write(path, 'Generated or non-rendering content\n')
  commit('Update non-rendering files')
  assertChanged(before, keys(root), [])
})

test('fresh checkouts preserve cache keys and deeper history refreshes affected metadata', t => {
  const { root, write, commit } = fixture(t)
  write('documents/vol1-fundamentals/article.md', '# Latest revision\n')
  commit('Revise article')
  const full = keys(root)
  const cloneParent = mkdtempSync(join(tmpdir(), 'build-cache-clone-'))
  t.after(() => rmSync(cloneParent, { recursive: true, force: true }))
  const clone = join(cloneParent, 'checkout')
  execFileSync('git', ['clone', '--quiet', '--no-local', '--depth=1', root, clone], { stdio: 'pipe' })
  const shallow = keys(clone)
  assert.equal(hashBuildInputs(clone), hashBuildInputs(root))
  assert.notEqual(shallow['vol1-fundamentals/zh'], full['vol1-fundamentals/zh'])
  execFileSync('git', ['fetch', '--quiet', '--unshallow'], { cwd: clone, stdio: 'pipe' })
  assert.deepEqual(keys(clone), full)
})

test('source archives build without Git history and still detect content changes', t => {
  const { root, write } = fixture(t, false)
  const before = keys(root)
  assert.deepEqual(keys(root), before)
  write('documents/vol1-fundamentals/article.md', '# Archive revision\n')
  assertChanged(before, keys(root), ['vol1-fundamentals/zh', 'vol1-fundamentals/en'])
})

test('a broken Git repository fails loudly instead of silently accepting stale metadata', t => {
  const { root, write } = fixture(t, false)
  write('.git', 'broken gitfile\n')
  assert.throws(() => hashVolumeInputs(root, 'vol1-fundamentals', 'zh'), /git log/)
})
