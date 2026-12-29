---
title: "1. The Terminal, the Cursor, and Our First Status Line"
description: "Start with a line of text at the top left of the logic analyzer, trace it down to the bytes the terminal receives, then put the title and readings where we want them."
sidebar_order: 1
platform: host
tags: [host, cpp-modern, beginner, 实战]
translation:
  source: documents/vol8-domains/gui-graphics/cpptui/01-terminal/index.md
  source_hash: e7483820b638ba41118e412c176d3a065ae6e9f25ffc0cc70250ba31dd014baa
  translated_at: '2026-12-29T06:18:26+00:00'
  engine: anthropic
  token_count: 467
---

# 1. The Terminal, the Cursor, and Our First Status Line

On the logic analyzer you saw on the [CppTUI home page](../index.md), turn off one waveform and `通道  4/4` (Channels 4/4) at the top left becomes `通道  3/4`. I'd like you to notice something. Where did the original `4` go? Usually when we print another line in a terminal, the previous one is still there.

<ChapterNav variant="sub">
  <ChapterLink num="01" href="01-why-ui">Why Talk About GUIs When We're Writing a Terminal Program</ChapterLink>
  <ChapterLink num="02" href="02-first-line">From an Empty Directory to One Line of Channel Status</ChapterLink>
  <ChapterLink num="03" href="03-shell-terminal">After You Press Enter, Who Runs the Program and Who Displays the Text</ChapterLink>
  <ChapterLink num="04" href="04-carriage-return">Why Updating a Number in Place with Carriage Return Leaves Two Extra Characters</ChapterLink>
  <ChapterLink num="05" href="05-cursor-position">Move the Cursor to Row Three, Column Five</ChapterLink>
  <ChapterLink num="06" href="06-monochrome">Telling Titles from Readings at a Glance Without Color</ChapterLink>
  <ChapterLink num="07" href="07-test-status">Write a Test for the Status Line and Watch It Fail</ChapterLink>
</ChapterNav>

## Hang on, where do you want that line to go

Once we've [talked about what GUIs and terminal interfaces have in common](./01-why-ui.md), we'll set the logic analyzer aside and [write just the line at the top left](./02-first-line.md) in `~/my-tui`. You can follow along with a Linux environment that can compile C++23. The tools are listed in the [lab setup](../index.md#实验环境).

Run the same program with `| od -An -tx1` at the end of the command and the Chinese characters disappear. Once you've seen [how this line reaches the terminal](./03-shell-terminal.md), we'll add a [carriage return](./04-carriage-return.md) and try to overwrite the old number. When the new number is shorter than the old one, you'll see why I went looking through a terminal manual from decades ago.

Once we can put text in [row three, column five](./05-cursor-position.md), I'd like you to think about why we'd put it there in particular. We'll [lay out the channels on graph paper](./06-monochrome.md), then [ask CTest to check the reading the program reports](./07-test-status.md). Oddly enough, even if the test passes, replacing `SCK` with its Chinese name can still throw the checkbox on the right out of line. We'll take that problem with us into [Bytes, Graphemes, and Chinese Text Layout](../02-text/index.md).
