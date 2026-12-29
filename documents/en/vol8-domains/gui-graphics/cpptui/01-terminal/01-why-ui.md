---
title: "01 · Why Talk About GUIs When We're Writing a Terminal Program"
description: "Copy a clickable switch into a terminal and see what survives. Then we'll go back to the days of selecting files with a mouse and work out how far to take our UI framework."
chapter: 1
order: 1
tags: [host, cpp-modern, beginner, 入门]
difficulty: beginner
platform: host
cpp_standard: [23]
related: ["02 · From an Empty Directory to One Line of Channel Status"]
translation:
  source: documents/vol8-domains/gui-graphics/cpptui/01-terminal/01-why-ui.md
  source_hash: 7aff7f4e58aab5cad1e82d3d1bbf02a16942fe6f4fad2a9adf3589f994120f67
  translated_at: '2026-12-29T06:04:38+00:00'
  engine: anthropic
  token_count: 1254
---

# 01 · Why Talk About GUIs When We're Writing a Terminal Program

Here's a switch I made for you.

```text
[x] MOSI 发送
```

Can't click it? Don't blame your browser. All I did was type a left bracket, a lowercase x, and a right bracket.

Yet if you go back to [that logic analyzer](../index.md) and click the very same characters, a perfectly good waveform on the right vanishes. I've taken a screenshot of the terminal below. Find MOSI and try clicking the `x` to its left.

![A logic analyzer in the terminal, with a check mark to the left of MOSI and a yellow waveform to the right](../images/terminal/scope.png)

Well, you may have enlarged the picture. The waveform's still there.

I'm rather fond of this screenshot. It preserves the position of the `x`, the color of the waveform on the right, even which row has a little arrow beside it. The one thing it couldn't capture is what the program should do the next time you click. That's a good place to start building a UI framework.

## When clicking a filename was worth writing a program for

To rename a file in a terminal, you can type both the old and new names as arguments to `mv`. If the name is long, you're probably like me, already reaching for Tab after a few letters. In a file manager, you select the file with the mouse and ask to rename it, and there's the old name, already filled in.

Hang on. We haven't told it the old filename yet.

Actually, we have. You pointed at a row on the screen. The program knows which file it put there, so it can translate that click into “This is the one I want to rename.” If you'd just sorted by date and the program drew the new order but still looked up files in the old order, you probably wouldn't use that file manager for long.

Take a look at the Computer History Museum's collection on the Xerox Alto, particularly the image labeled **Alto Neptune file manager screen**. When you think of early graphical user interfaces (GUIs), you might look for a desktop and folder icons. Yet this file manager used neatly laid-out text. You selected files and commands with the mouse, without an icon in sight. It's fun to compare it with the Bravo editor and Smalltalk's overlapping windows on the same page. <RefLink :id="1" preview="The museum groups the Neptune file manager, the Bravo editor, and the Smalltalk interface together in one exhibit." />

Our program will let you point at things on the screen, too, but we'll draw them a little differently. A desktop GUI program can ask the graphics system to draw a fine line and lay out text using the actual font metrics. We'll send the terminal a string of bytes telling it which row and column to move the cursor to, then ask it to draw a few characters. Which pixel the two strokes of that `x` cross on is up to the terminal's font, not us. We usually call this kind of interface a TUI (text user interface).

## Given a pair of coordinates, which channel should we turn off

Copy the little panel on the left of the logic analyzer onto a piece of paper. For now, give each channel one row and number the rows from 0.

```text
0     通道  4/4
1     [x] SCK  时钟
2     [x] MOSI 发送
3     [x] MISO 接收
4     [x] CS   片选
```

If I tell you the mouse button went down inside the brackets on row 2, you know to turn off MOSI. What if you move your finger right to `发送` (Transmit)? Farther right on the same row is the waveform. Should clicking it turn the channel off, too?

That's our call. I'd like the text to be clickable. That tiny `x` is hard to aim at in a terminal, and the rest of the row on the left isn't doing anything else. Let's leave the waveform alone for now. Later, we might want to click it to read a value at a particular instant. So when we draw, we need to know where the channel names end and the waveforms begin. When the mouse button goes down, we need that same dividing line to tell which side was pressed. Translating coordinates into the object to act on is called **hit testing**.

Now turn off the channel in the first row. Should the rows below move up?

I left them where they were. If we took the switch away, too, where would you turn the channel back on? So the row stays on the left, the check mark goes away, and `通道已关闭` (Channel off) takes the place of the waveform on the right. The `4/4` in the title needs updating, too. You've flipped just one switch, and already we have three places to redraw. When we get to the [canvas](../03-canvas/13-cells.md), you'll see why I'd rather draw the whole picture in memory first.

In this little example we're already doing work a GUI framework has to do. In an ordinary desktop window, we could draw a big round check indicator and make the dividing line just one pixel wide. We'd still have to decide whether clicking `发送` counts as clicking the switch.

## Why not build the UI framework first

I'd like to try it the other way around. Let's build that logic analyzer, even if all it can do at first is print one line in the terminal. Once it's interactive, I'll give you a rather unreasonable assignment: in the very same project, replace the logic analyzer with [a counter that only does Add one and Reset](../06-widgets/30-ownership.md).

Then you'll see which bits of code have gotten a little too attached to the analyzer. Say we turn off MOSI as soon as we receive a space. Switch to the counter, and there isn't even a MOSI to turn off. But if a piece of code just recognizes a press of the space bar from the terminal and hands it to the current application, we can keep that code unchanged. We'll meet that same space bar again when we add switches to the [board configurator](../07-board/37-form.md) and pause sampling on the [dashboard](../08-monitor/49-monitor.md).

That's also why I picked the terminal for this experiment. Drawing a button takes a pair of brackets, leaving us plenty of time to think about [what happens if you press it and drag outside](../06-widgets/31-capture.md). If you'd rather start with pixels and work out for yourself which dots make up a diagonal line, there's always [visor](../../visor/index.md) next door.

Now cover up all but the first row on that sheet of paper. We'll start with [an empty directory and one line of channel status](./02-first-line.md).

<ReferenceCard title="Take a look at that early file manager">
  <ReferenceItem :id="1" author="Computer History Museum" title="Xerox Alto" chapter="A Visual Approach · Alto Neptune file manager screen" url="https://www.computerhistory.org/revolution/story/347" />
</ReferenceCard>
