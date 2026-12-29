---
title: "3. The Canvas and Differential Rendering"
description: "From `时钟` in four columns to four SPI waveforms, see how a canvas remembers where text goes and how we can get the terminal to change just one character."
sidebar_order: 3
platform: host
tags: [host, cpp-modern, intermediate, 实战]
translation:
  source: documents/vol8-domains/gui-graphics/cpptui/03-canvas/index.md
  source_hash: 8939287834b085cd4ec631d0c56eceec90978fb3313e518b62e5f9c3e103ecf8
  translated_at: '2026-12-29T06:18:26+00:00'
  engine: anthropic
  token_count: 353
---

# 3. The Canvas and Differential Rendering

Last time, when we [laid out the readings](../02-text/12-alignment.md), I gave `时钟` (Clock) eight columns. Now I'd like to draw a vertical line over the readings that passes right through the right half of `时`. There's a problem. When we put that line of text together, nobody told me which byte was called “the right half.”

<ChapterNav variant="sub">
  <ChapterLink num="13" href="13-cells">Writing an A over the Right Half of `时`</ChapterLink>
  <ChapterLink num="14" href="14-full-frame">Drawing the Entire Canvas in the Terminal</ChapterLink>
  <ChapterLink num="15" href="15-delta">Do We Need to Send the Same Picture Twice</ChapterLink>
  <ChapterLink num="16" href="16-repaint">Repainting After Color Changes, Wide Character Replacements, and Resizing</ChapterLink>
  <ChapterLink num="17" href="17-signals">Drawing Four Simulated Waveforms in a Terminal</ChapterLink>
</ChapterNav>

Let's make the vertical line a little shorter for now and stand an `A` in for it. In `~/my-tui`, we'll draw four cells for `时钟` and see how many neighboring characters we have to touch to [overwrite one cell](./13-cells.md). Once you can read those four cells back from memory, we'll [have the terminal draw what they contain](./14-full-frame.md).

I've deliberately had the program draw twice. Just looking at the screen, you'd be hard-pressed to tell how many times it drew. But [count the bytes we send](./15-delta.md) and you'll see how much extra we write by drawing the same picture again. Once we've saved that work, try [changing only the color or replacing a Chinese character with a letter](./16-repaint.md) to see whether we've also skipped anything we should have drawn.

As for that vertical line, when we [draw SPI waveforms](./17-signals.md) we'll need one every time the clock changes level. Once they're on screen, you'll probably want to press a key to turn one channel off. For that we'll need [the terminal to pass the keystroke to the program](../04-events/index.md).

[Back to CppTUI](../index.md)
