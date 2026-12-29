---
title: "4. Terminal Sessions and the Event Loop"
description: "Start with an A we can receive without pressing Enter, pass keystrokes and mouse reports to the interface, then see how to redraw as the window changes size even when nobody's typing."
sidebar_order: 4
platform: host
tags: [host, cpp-modern, intermediate, 实战]
translation:
  source: documents/vol8-domains/gui-graphics/cpptui/04-events/index.md
  source_hash: bfb74c2f8eeaa18b54485dc46d7c8e649984638af4e91f70c49388b7a903b038
  translated_at: '2026-12-29T06:18:26+00:00'
  engine: anthropic
  token_count: 379
---

# 4. Terminal Sessions and the Event Loop

Press the space bar on [that waveform display](../03-canvas/17-signals.md) and a space appears in the terminal, but MOSI doesn't turn on. Look to the left. The command prompt is already back. The program exited ages ago. Who's still there waiting for you?

<ChapterNav variant="sub">
  <ChapterLink num="18" href="18-input-mode">Can a Program Receive Keystrokes Without Waiting for Enter</ChapterLink>
  <ChapterLink num="19" href="19-session">Who Restores the Terminal When the Program Exits</ChapterLink>
  <ChapterLink num="20" href="20-decoder">Reading One `中` in Three Calls</ChapterLink>
  <ChapterLink num="21" href="21-mouse">Which Canvas Cell Did the Mouse Click</ChapterLink>
  <ChapterLink num="22" href="22-loop">What the Program Does When Nobody Presses a Key</ChapterLink>
  <ChapterLink num="23" href="23-preview">Saving a Single Frame of the Interface as Plain Text</ChapterLink>
</ChapterNav>

Let's have the program stick around for three more seconds and see [whether an A makes it through](./18-input-mode.md). To save ourselves the trouble of pressing Enter, we'll need to change the Linux terminal settings. I don't want to open a new window every time I try the program, so we'll also look at [who restores those settings on an early return](./19-session.md).

Getting the bytes is only the beginning. A single [`中`](./20-decoder.md) can take three reads, and arrow keys and [mouse reports](./21-mouse.md) start out looking exactly alike. Once we can tell them apart, we'll write a little panel to count how many times you press Enter. Leave it alone for a bit. Don't touch the keyboard, just drag the edge of the window and see [when the program gets a chance to update the dimensions](./22-loop.md).

Once we've persuaded the panel to keep us company in the terminal indefinitely, I'll ask it to [draw just one frame and exit](./23-preview.md). That way, when we write [TinyScope](../05-scope/index.md) later, even if the terminal at hand is too small, we can save a picture at the size we want and look it over at leisure.

[Back to CppTUI](../index.md)
