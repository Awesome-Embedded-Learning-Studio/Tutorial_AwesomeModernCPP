---
title: "16 · Repainting After Color Changes, Wide Character Replacements, and Resizing"
chapter: 3
order: 16
description: "Instructions of the same length can draw a character in two different colors. Look directly for color selection, space padding, and screen clearing to tell the contents of the canvas apart from the picture in the terminal."
tags: [host, cpp-modern, intermediate, 实战]
difficulty: intermediate
platform: host
cpp_standard: [23]
prerequisites: ["15 · Do We Need to Send the Same Picture Twice"]
related: ["17 · Drawing Four Simulated Waveforms in a Terminal"]
current_status:
  title: Work in progress
  detail: This early draft was written with an LLM. We’re sharing it now to get feedback.
  variant: polishing
translation:
  source: documents/vol8-domains/gui-graphics/cpptui/03-canvas/16-repaint.md
  source_hash: 98efaf8044d688b1d5f99116b7fb47901bfde2ac5547964d6413b22974ea4b01
  translated_at: '2026-12-29T06:12:58+00:00'
  engine: anthropic
  token_count: 1202
---

# 16 · Repainting After Color Changes, Wide Character Replacements, and Resizing

Draw the `时` in `时钟` (Clock) in yellow and let me check your work. You show me [the length we calculated last time](./15-delta.md), 18 bytes. Take another look at `plain()` and it says `时钟`, too. All good?

Not quite. Quietly swap 33 for yellow with 31 for red and the instructions are just as long, with exactly the same text printed. I'll need to look at the number you actually put in that string you sent the terminal.

## A blank cell we have to go out of our way to draw

Before we start, go back to [our four-column canvas](./15-delta.md) and replace a wide character with a narrow one. Notice that this time the `A` goes over the **left half** of `时`, exactly one column away from [our first overwrite](./13-cells.md). Do you think writing just an `A` to the terminal is enough?

Looking only at the new picture, there's nothing between `A` and `钟`, so it seems safe to skip that spot. But in the old picture it was the continuation cell of `时`. Now we want a space in its own right. The new canvas stores `" "` with width 1, so we can no longer skip it as a continuation cell. I'd rather not count on every terminal happening to handle the right half for me when I overwrite a wide character. If the canvas says there's a space here, let's write that space, too.

Moving a window on the desktop poses a similar problem. If you redraw only where the window moved to, who fills in the desktop it used to cover? In GUI terminology, an **invalidated region** is an area where the old picture is no longer usable and the program needs to redraw it. A [Qt paint event](https://doc.qt.io/qt-6/qpaintevent.html), for example, carries the region requested for repainting. Here it took a comparison of two complete canvases to discover that this space belongs in the update, too.

## Look directly in the instructions

Keep the whole-`Cell` comparison in `~/my-tui/base/paint.hpp` and replace only `main.cpp`. I've deliberately ignored the return value of the first `draw`. Think about what would happen if we dropped that call altogether. Would finding yellow later still show that the renderer recognizes a change in color?

```cpp
#include "base/paint.hpp"
#include <iostream>

int main() {
    tui::Canvas c(4, 1);
    tui::Renderer renderer;
    c.put(0, 0, "时钟", 36);
    renderer.draw(c);
    c.put(0, 0, "时", 33);
    auto tint = renderer.draw(c);
    c.put(0, 0, "A");
    auto narrow = renderer.draw(c);
    auto resize = renderer.draw(tui::Canvas(3, 1));
    if (!tint.contains("\x1b[33m") || !narrow.contains("\x1b[1;2H\x1b[0m ")) return 1;
    if (c.plain() != "A 钟\n" || !resize.starts_with("\x1b[2J")) return 1;
    std::cout << c.plain() << "color, blank, resize ok\n";
}
```

Remove the first `draw` and the yellow `时` is the first picture the renderer sees. It'll clear the screen and draw everything. Even if you change the comparison between the old and new cells to look only at text, this check will pass. We draw in cyan first precisely so that color is the only difference the second time.

Now look at the argument to `narrow.contains`. There's a very inconspicuous space just before the closing quote. `\x1b[1;2H` tells the cursor to go to row 1, column 2 of the terminal and `\x1b[0m` resets the display attributes. So far we haven't written a single character. That final space is the character we're looking for. We also check `c.plain()` for `A 钟\n`, just in case we found the space in the instructions but `钟` moved on the canvas.

## What we can reuse when the window gets one column narrower

I've taken a shortcut here. For `resize`, we hand the renderer a blank canvas three columns wide rather than actually dragging the edge of a terminal window. Before, columns 2 and 3 held `钟` between them. Now column 3 is gone. Even if a few coordinates on the left still match, the new canvas can't tell us where the terminal wrapped the old lines. So whenever the width or height changes, we'll treat the entire display as invalidated, clear it, and redraw. `starts_with` checks for that initial clear-screen instruction.

As for why `钟` still shows up in the printed output, look carefully at which two canvases `renderer.draw(tui::Canvas(3, 1))` and `c.plain()` use. Now run this in `~/my-tui`:

```bash
cmake -S . -B build
cmake --build build --parallel 2
ctest --test-dir build --output-on-failure
```

<details>
<summary>Build output for the main program and the existing status line and text width tests</summary>

```text
[ 83%] Built target tui
```

```text
100% tests passed out of 2
```

</details>

Only the following command runs the four checks we just wrote:

```bash
./build/tui
```

![One blank cell separates A and `钟`, and the second line reads color, blank, resize ok](../images/terminal/erase.png)

Now change 33 in `c.put(0, 0, "时", 33)` to 31. Leave the check for `\x1b[33m` below it alone. Rebuild and run `./build/tui`. Even `A 钟` has disappeared. Type `echo $?` immediately afterward and you'll get an exit status of 1. The program returned at the `tint` check before it ever reached the print statement. Change 31 back to 33, recompile and run, and check that both lines of output are back.

::: warning Finding the instruction doesn't check how the terminal executes it
This program wrote only plain text and the check results to standard output. It neither sent those control sequences to the terminal nor checked the actual cursor position. If we later combine adjacent characters into one write, the picture may still be right while the test that looks for a complete positioning sequence needs updating.
:::

To try it with the terminal as well, run a separate experiment. Alternate between drawing `时` and `A` for sixty frames in all. For each frame, write out the return value of `draw` and flush the output. Pause a little between frames to give yourself time to watch. Then try changing the dimensions you pass to `Canvas` by hand. Stretching the terminal alone won't do it. Our program doesn't even ask how big the window is yet.

Watch the cursor while you're at it. It follows the last character we wrote. The final `\x1b[0m` didn't move it. If we want the cursor to end up in an input field later, we'll have to wait until the frame is drawn and send a separate positioning instruction.

The reference project's [`examples/lesson15.cpp`](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch03-canvas/examples/lesson15.cpp) keeps the instruction checks above. We've been using these two Chinese characters long enough. It's time to get that clock moving for real. Next we'll [draw it as the clock signal on an SPI bus](./17-signals.md).
