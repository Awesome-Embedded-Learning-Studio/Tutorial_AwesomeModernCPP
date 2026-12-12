import assert from 'node:assert/strict'
import test from 'node:test'
import MarkdownIt from 'markdown-it'
import { todoCheckboxPlugin } from './todo-checkbox-plugin'

const md = new MarkdownIt().use(todoCheckboxPlugin)

test('TODO task markers display read-only checked and unchecked boxes', () => {
  const rendered = md.render('- [ ] 待做\n- [x] [证据](https://example.org/)\n', { relativePath: 'todo/sample.md' })
  assert.match(rendered, /<input type="checkbox" disabled aria-label="未完成"> 待做/)
  assert.match(rendered, /<input type="checkbox" disabled checked aria-label="已完成"> <a href="https:\/\/example\.org\/">证据<\/a>/)
})

test('non-list markers, escaped markers and other volumes are not changed', () => {
  const body = '[ ] prose\n\n- \\[x] escaped\n- [ ] task\n'
  const todo = md.render(body, { relativePath: 'todo/sample.md' })
  assert.match(todo, /<p>\[ \] prose<\/p>/)
  assert.match(todo, /<li>\[x\] escaped<\/li>/)
  assert.doesNotMatch(md.render(body, { relativePath: 'vol6-performance/sample.md' }), /<input/)
})
