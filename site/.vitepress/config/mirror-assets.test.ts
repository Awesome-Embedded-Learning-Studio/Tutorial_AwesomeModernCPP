import assert from 'node:assert/strict'
import { join } from 'node:path'
import test from 'node:test'
import { sharedMediaPath } from './mirror-assets'

const docs = join(import.meta.dirname, '../../../documents')

test('English lessons use original screenshots unless a local version exists', () => {
  const shared = 'vol8-domains/gui-graphics/cpptui/images/terminal/scope.png'
  assert.equal(sharedMediaPath(docs, `en/${shared}`), shared)
  assert.equal(sharedMediaPath(docs, 'en/getting-started/images/vscode.png'), undefined)
})

test('media lookup never substitutes a missing article or leaves the volume tree', () => {
  for (const path of ['en/vol8-domains/index.md', 'en/../images/screenshots/01-home.png',
    'en/vol8-domains/missing.png', 'vol8-domains/gui-graphics/cpptui/images/terminal/scope.png']) {
    assert.equal(sharedMediaPath(docs, path), undefined)
  }
})
