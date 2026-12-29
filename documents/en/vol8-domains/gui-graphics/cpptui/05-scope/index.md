---
title: "5. TinyScope: Channels and Waveforms"
description: "Move the highlight from MOSI back to SCK. Why didn't the trace come back? We'll add keyboard input, channel switches, and a divider to our logic analyzer."
sidebar_order: 5
platform: host
tags: [host, cpp-modern, intermediate, 实战]
translation:
  source: documents/vol8-domains/gui-graphics/cpptui/05-scope/index.md
  source_hash: 635124047072b219dd7f9c3b9095d5d9923ce0ba82b28ceb050280c05ab2f8f6
  translated_at: '2026-12-29T06:16:34+00:00'
  engine: anthropic
  token_count: 415
---

# 5. TinyScope: Channels and Waveforms

Remember the first line we printed, `通道  3/4`? Suppose I paste it into a message and ask you to turn the disabled channel back on. Which one would you pick?

Nobody can tell from that line alone. Now we have [four simulated waveforms](../03-canvas/17-signals.md) and just enough room next to them for four switches. Let's use them to build TinyScope, a small logic analyzer for selecting signals in the terminal. The program includes the simulated data, so you don't need a development board.

<ChapterNav variant="sub">
  <ChapterLink num="24" href="24-channels">Why the Channel Stays Off When the Highlight Moves Away</ChapterLink>
  <ChapterLink num="25" href="25-hit-test">Clicking a Channel Name or the Divider</ChapterLink>
  <ChapterLink num="26" href="26-splitter">Where the Divider Goes When You Press Esc Mid-Drag</ChapterLink>
  <ChapterLink num="27" href="27-themes">Changing TinyScope's Colors</ChapterLink>
  <ChapterLink num="28" href="28-keyboard">Using the Logic Analyzer Without Color or a Mouse</ChapterLink>
</ChapterNav>

## Can you drag that vertical line with the mouse

You can in the finished program on the [CppTUI home page](../index.md). In the version we'll write, you can't even click a channel name at first. Pick up where we left off with [a project that can preview a frame](../04-events/23-preview.md) and let the arrow keys and Space [control the four switches](./24-channels.md). When we get to [clicking channels](./25-hit-test.md), I've deliberately reserved the column that contains the vertical line.

[Drag the divider](./26-splitter.md) to narrow the left pane and the space that used to fit `MOSI 发送` may only hold MOSI. At least the label and trace still match in color. But what if someone [switches themes](./27-themes.md) and all four traces look the same? We'll finish by [using only the keyboard](./28-keyboard.md) and putting those keystrokes into a test. Can it detect a missing arrow?

TinyScope's four switches all do the same thing. In [TinyCounter](../06-widgets/index.md) we'll have just two similar-looking buttons. One increments the number, and the other has to reset it to zero.
