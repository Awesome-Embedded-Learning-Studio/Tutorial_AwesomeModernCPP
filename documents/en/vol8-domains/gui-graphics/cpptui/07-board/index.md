---
title: "7. TinyBoard: Forms and Windows"
description: "Build a development board configuration form in a terminal, edit the project name, browse the chip list, and drag the History window to see who gets the same keystroke in different places."
chapter: 7
order: 0
sidebar_order: 7
platform: host
tags: [host, cpp-modern, intermediate, 实战]
translation:
  source: documents/vol8-domains/gui-graphics/cpptui/07-board/index.md
  source_hash: 0d67e894cea95cbe9e28360c4662bea1bd622763bfaa43fdf2694e6b85ad02f2
  translated_at: '2026-12-29T06:13:41+00:00'
  engine: anthropic
  token_count: 489
---

# 7. TinyBoard: Forms and Windows

You name your project `QEMU`, and the configuration program quits the moment you type `Q`. Whose fault is that? When we [wrote the slider](../06-widgets/36-slider.md), I even went out of my way to remind you at the bottom that `Q` quits.

Let's make a development board configuration form and call it TinyBoard. You can follow along without a board. We'll use simulated data for the chips and peripherals. The finished version you saw on the [CppTUI home page](../index.md) has colors and more controls too. For now, let's get the form below working in our own `~/my-tui` project.

<ChapterNav variant="sub">
  <ChapterLink num="37" href="37-form">Laying Out a Configuration Form for TinyBoard</ChapterLink>
  <ChapterLink num="38" href="38-editing">Select One Chinese Character: Which Bytes Do We Replace</ChapterLink>
  <ChapterLink num="39" href="39-scrolling">Is the Selected Row Still There After We Scroll Away</ChapterLink>
  <ChapterLink num="40" href="40-modal">Why Can't We Click Buttons Outside the Confirmation Dialog</ChapterLink>
  <ChapterLink num="41" href="41-drag-window">Who Handles Esc When We Move or Resize a Window</ChapterLink>
  <ChapterLink num="42" href="42-snapshot">The Progress Bar Is Still Moving, but the Project Name Has Changed</ChapterLink>
  <ChapterLink num="43" href="43-whitespace">Which Lines Can We Remove from the Form</ChapterLink>
</ChapterNav>

## While the progress bar is still moving

Open a terminal at least 68 columns wide by 24 rows high. You can start by [moving the slider onto the form](./37-form.md). Once [the project name is editable](./38-editing.md), try typing `QEMU` again. Now you can even move the mouse over to [browse the chip list](./39-scrolling.md) without missing a character.

Once [the confirmation dialog pops up](./40-modal.md), you can't edit that same spot anymore. Open History instead and you can. You can even [drag the window over the project name](./41-drag-window.md). Each of those two articles has a little window on the page so you can try it without a terminal open.

What I'd most like you to try, though, is [those few seconds just after you confirm](./42-snapshot.md). Change the project name while the progress bar is still moving. Once it finishes, type one more `q`. Only if you can keep typing and History still has the name you confirmed earlier has the form remembered what you asked it to do. Finally, [try a few layouts](./43-whitespace.md) and see which horizontal lines we can do without and which one we have to keep for dragging with the mouse.

We've filled in a sampling rate, but we haven't had any samples yet. Next we'll write [TinyMonitor](../08-monitor/index.md) and get the terminal moving on its own. When no one's pressing a key, how does the dashboard know when to draw the next point?
