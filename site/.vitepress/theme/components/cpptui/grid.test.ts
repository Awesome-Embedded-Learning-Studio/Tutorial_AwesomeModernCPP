import { strict as assert } from 'node:assert'
import { test } from 'node:test'
import { changes, clock, glyphs, put } from './grid'

test('the CppTUI subset groups accents but does not normalize UTF-8', () => {
  assert.deepEqual(glyphs('e\u0301中'), [{ text: 'e\u0301', width: 1 }, { text: '中', width: 2 }])
  assert.deepEqual(glyphs('\u0301\t'), [{ text: '�', width: 1 }, { text: '�', width: 1 }])
  assert.deepEqual(glyphs('éＡ🙂').map(g => g.width), [1, 2, 2])
})

test('writing on a continuation clears the old glyph, but clipping never erases it', () => {
  assert.deepEqual(put(clock, 1, 'A', 0).map(c => c.text), [' ', 'A', '钟', ''])
  assert.deepEqual(put(clock, 1, '中', 36).map(c => c.width), [1, 2, 0, 1])
  assert.deepEqual(put(clock, 3, '中', 36), clock)
  assert.equal(clock.map(c => c.text).join(''), '时钟')
})

test('the delta omits continuation cells and keeps an explicit blank after narrowing', () => {
  assert.equal(changes(clock, false).bytes, 0)
  const changed = changes(put(clock, 0, '闹', 36), false)
  assert.equal(changed.bytes, 18)
  assert.deepEqual(changed.writes, [0])
  const narrow = changes(put(clock, 0, 'A', 0), false)
  assert.deepEqual(narrow.writes, [0, 1])
  assert.ok(narrow.output.includes('\x1b[1;2H\x1b[0m '))
})

test('the broken text-only comparison leaves the old ink on screen', () => {
  const red = put(clock, 0, '时', 31)
  assert.deepEqual(changes(red, true).screen, clock)
  assert.deepEqual(changes(red, false).screen, red)
  assert.equal(changes(red, false).bytes, 18)
})
