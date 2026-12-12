import assert from 'node:assert/strict'
import test from 'node:test'
import { fileURLToPath } from 'node:url'
import { resolveConfig, type DefaultTheme } from 'vitepress'
import { isTodoDraft } from './todo-drafts'

function sidebarLinks(items: DefaultTheme.SidebarItem[]): string[] {
  return items.flatMap(item => [
    ...(item.link ? [item.link] : []),
    ...sidebarLinks(item.items ?? []),
  ])
}

test('draft globs match basenames at any depth, only in todo', () => {
  for (const path of [
    'todo/outline.md',
    'todo/area/subarea/outline-new.md',
    'todo/area/lib-selection.md',
    'todo\\area\\config-libraries.md',
  ]) assert.equal(isTodoDraft(path), true, path)

  for (const path of [
    'todo/index.md',
    'todo/area/README.md',
    'todo/area/library-review.md',
    'todo/area/old-outline.md',
    'todo/area/outline/scope.md',
    'vol7-engineering/outline.md',
  ]) assert.equal(isTodoDraft(path), false, path)
})

test('dev discovers the TODO index and area READMEs without draft routes or sidebar links', async () => {
  const root = fileURLToPath(new URL('../../', import.meta.url))
  const config = await resolveConfig(root, 'serve')
  const pages = config.pages.filter(page => page.startsWith('todo/'))
  assert.ok(pages.includes('todo/index.md'))
  assert.ok(pages.includes('todo/vol7-engineering/README.md'))
  assert.equal(pages.some(isTodoDraft), false)

  const sidebar = config.site.themeConfig.sidebar['/todo/']
  assert.ok(Array.isArray(sidebar))
  const links = sidebarLinks(sidebar)
  const pageLinks = pages.map(page => `/${page.replace(/\/index\.md$/, '/').replace(/\.md$/, '')}`)
  assert.deepEqual(links.sort(), pageLinks.sort())
  assert.ok(sidebar.some(item => item.link === '/todo/vol7-engineering/README' && item.items?.length))
})
