---
title: "9. Another Program with the Same Framework"
description: "Use a keystroke to see which part the terminal handles and which part belongs to a widget, then give the configurator a history chart and write a standalone viewer for your own build tasks."
chapter: 9
order: 0
sidebar_order: 9
platform: host
tags: [host, cpp-modern, intermediate, 实战]
difficulty: intermediate
cpp_standard: [23]
translation:
  source: documents/vol8-domains/gui-graphics/cpptui/09-integration/index.md
  source_hash: 1efc781f8533619e7e39e0e212bd35929b23e5cac1e0a9115fcb7aa8432da998
  translated_at: '2026-12-29T06:25:32+00:00'
  engine: anthropic
  token_count: 429
---

# 9. Another Program with the Same Framework

Close the [dashboard](../08-monitor/50-narrow.md), return to the command line, and type a `Q`. A moment ago it could make the whole program exit. Now it just adds a letter before the cursor. I'd like to borrow your terminal to see what our program did on its way out.

<ChapterNav variant="sub">
  <ChapterLink num="51" href="51-restore">Checking the Screen and Input After Exit with a Pseudoterminal</ChapterLink>
  <ChapterLink num="52" href="52-portable">Feeding Keystrokes from Different Systems to the Same UI Code</ChapterLink>
  <ChapterLink num="53" href="53-replay">Turning an Interaction into a Repeatable Test</ChapterLink>
  <ChapterLink num="54" href="54-reuse">Borrowing the Dashboard's Drawing Code for the Configurator</ChapterLink>
  <ChapterLink num="55" href="55-task-viewer">Writing a Build Task Viewer with Our Own Framework</ChapterLink>
  <ChapterLink num="56" href="56-beyond-terminal">How Close Is Our Framework to Everyday Use</ChapterLink>
</ChapterNav>

We'll keep working in `~/my-tui`. The first time we [ask a program to press a key for us](./51-restore.md), we'll have to open a terminal just for it. But when we want to check whether focus moved back to SCK after we turned off MOSI, we won't need a terminal at all. The part we skip in between is exactly what we'll have to think about when [reading the keyboard on another system](./52-portable.md). You can also go straight to [TinyScope and record some actions](./53-replay.md). Try leaving off the last key and see whether the program notices.

After writing several interfaces, I'm curious to see what happens if we borrow bits from one program for another. We can take the little chart on the right of the dashboard and use it to [plot recent sampling frequencies in the configurator](./54-reuse.md) without even changing the drawing function. But if we start a separate [build task viewer](./55-task-viewer.md) and give it a “Hide completed tasks” switch, why does the selection suddenly jump to another task? Let's take that task table and [see what Qt, Dear ImGui, and LVGL can each do for us](./56-beyond-terminal.md).

For pictures of the earlier programs and the reference project, head back to the [CppTUI project guide](../index.md).
