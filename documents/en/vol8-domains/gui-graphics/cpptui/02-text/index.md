---
title: "2. Bytes, Graphemes, and Chinese Text Layout"
description: "Start with two misaligned checkboxes, work out UTF-8 by hand, group combining accents with their letters, then check column widths with a series of vertical bars in the terminal."
sidebar_order: 2
platform: host
tags: [host, cpp-modern, beginner, 实战]
translation:
  source: documents/vol8-domains/gui-graphics/cpptui/02-text/index.md
  source_hash: f2bd9c8a065f6e66770d41e58d0b63fff43cda97a8344d911feede497fbe257c
  translated_at: '2026-12-29T06:18:26+00:00'
  engine: anthropic
  token_count: 401
---

# 2. Bytes, Graphemes, and Chinese Text Layout

When we [wrote a test for the channel status](../01-terminal/07-test-status.md), I gave both names eight bytes. The checkbox after `SCK` ended up two cells farther right than the one after `时钟` (Clock). What if we just add an extra space for each Chinese character? Try it. It does line up these two rows, at least.

But when the program gets a `0xe6` from the string, how does it know how many bytes follow it and whether they make up a Chinese character?

<ChapterNav variant="sub">
  <ChapterLink num="08" href="08-utf8">Reading `雪` as a Single Code Point</ChapterLink>
  <ChapterLink num="09" href="09-width">Why `A中B` Takes Five Bytes but Only Four Columns</ChapterLink>
  <ChapterLink num="10" href="10-clusters">Does Adding an Accent Move the Cursor One More Cell</ChapterLink>
  <ChapterLink num="11" href="11-width-probe">Check Column Widths in Your Own Terminal</ChapterLink>
  <ChapterLink num="12" href="12-alignment">Keeping the Unit in Place as the Number Grows</ChapterLink>
</ChapterNav>

## Find a position for the next character

Keep the program and tests you wrote in `~/my-tui`. We'll start with [the encoding of `雪`](./08-utf8.md) and keep the code that can recognize one character in the `base` directory. Once it reads [the `中` between two English letters](./09-width.md), it's up to the layout code to decide which column the letter on the right should start in.

I've also got two identical-looking `é` characters ready for you. If all you did was pad Chinese characters with spaces, [these two letters](./10-clusters.md) will give you trouble. Once we've lined them up as well, we'll [draw a series of vertical bars](./11-width-probe.md) and see whether your usual terminal agrees with the widths our program calculated.

Back at the [CppTUI](../index.md) logic analyzer, besides the channel names we need room for [readings that grow longer and the units beside them](./12-alignment.md). What if we want to change just one cell in this table and it happens to contain only half a Chinese character? That's when we'll need a [canvas](../03-canvas/index.md).
