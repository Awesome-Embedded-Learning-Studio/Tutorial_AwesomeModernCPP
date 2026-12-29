---
title: "6. TinyCounter: Widgets and Layout"
description: "Follow a click on the counter from press to release to get to know the widget tree, focus, pointer capture, and layout."
sidebar_order: 6
platform: host
tags: [host, cpp-modern, intermediate, 实战]
translation:
  source: documents/vol8-domains/gui-graphics/cpptui/06-widgets/index.md
  source_hash: dce04d47d2c0137d1ad172242395d6d3c8e45191d091237a17549da5844764cc
  translated_at: '2026-12-29T06:08:19+00:00'
  engine: anthropic
  token_count: 420
---

# 6. TinyCounter: Widgets and Layout

You want to put a button in a terminal. Wouldn't writing `[ Add one ]` do the trick? Mark out a clickable area around those words and increment the count when someone hits it. That's pretty much what we did for the channel switches. So why am I planning to write a whole `Button` this time? Let's look at [what we need to keep between redraws](./29-widget-state.md).

<ChapterNav variant="sub">
  <ChapterLink num="29" href="29-widget-state">If We Redraw Every Frame, Why Keep the Button Around</ChapterLink>
  <ChapterLink num="30" href="30-ownership">Who Owns the Buttons and Who Owns the Count</ChapterLink>
  <ChapterLink num="31" href="31-capture">Press Add one, Release over Reset</ChapterLink>
  <ChapterLink num="32" href="32-counter">Using TinyCounter with Tab and Enter</ChapterLink>
  <ChapterLink num="33" href="33-flex">One More Button: How Do We Divide the Remaining Width</ChapterLink>
  <ChapterLink num="34" href="34-clipping">Drawing Text Within Its Own Area</ChapterLink>
  <ChapterLink num="35" href="35-half-block">Drawing Two Lights in One Character, One Above the Other</ChapterLink>
  <ChapterLink num="36" href="36-slider">Release to Commit or Press Esc to Undo</ChapterLink>
</ChapterNav>

## Are two buttons enough

We'll pick up where the [TinyScope](../05-scope/index.md) project left off. Keep the logic analyzer headers handy. The keyboard tests still need them. Our new program is called TinyCounter and its job is much simpler than the logic analyzer's. To start with, it [looks after just one number](./30-ownership.md).

Two buttons are just right for seeing who gets the [press and the release](./31-capture.md). When we [move focus with Tab](./32-counter.md), though, there's a problem. Start on “Add one” and a step forward takes you to “Reset.” A step backward also takes you to “Reset.” If I got the directions backward, could you tell?

Let's [add an “Add ten” button](./33-flex.md) then. That means dividing up the width of the whole row again and dealing with [text that won't fit](./34-clipping.md). If you fancy a change of pace by then, you can borrow the canvas to [draw a little icon](./35-half-block.md). When we get back to the mouse, there's a [slider that lets you change a number even if you drag outside and release](./36-slider.md). It'll come in handy at our next stop, [TinyBoard](../07-board/index.md).

[Back to the CppTUI home page](../index.md)
