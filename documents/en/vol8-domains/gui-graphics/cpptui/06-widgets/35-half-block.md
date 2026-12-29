---
title: "35 · Drawing Two Lights in One Character, One Above the Other"
chapter: 6
order: 35
description: "We'll fit an 8×6 bitmap icon into three rows, combine adjacent rows with half blocks, then use an asymmetric pattern to check whether we've reversed left and right."
tags: [host, cpp-modern, intermediate, 实战]
difficulty: intermediate
platform: host
cpp_standard: [23]
prerequisites: ["34 · Drawing Text Within Its Own Area"]
related: ["36 · Release to Commit or Press Esc to Undo"]
current_status:
  title: Work in progress
  detail: This early draft was written with an LLM. We’re sharing it now to get feedback.
  variant: polishing
translation:
  source: documents/vol8-domains/gui-graphics/cpptui/06-widgets/35-half-block.md
  source_hash: 4283711ecf9f5b00c5604897ca8e2a76a6ff873230c55b89b57e3410e6f25cfd
  translated_at: '2026-12-29T06:08:19+00:00'
  engine: anthropic
  token_count: 1389
---

# 35 · Drawing Two Lights in One Character, One Above the Other

[Last time](./34-clipping.md) we were worrying about whether an extra column on a button was enough to fit one more Chinese character. This time I've got a little picture eight columns wide and six rows high. Can you help me draw it in just three rows? Don't leave out a single lit dot.

```text
..#..#..
.######.
########
##.##.##
.######.
..#..#..
```

If you've drawn bitmap glyphs for a small microcontroller display before, this will probably look familiar. Each `#` lights a pixel and `.` leaves it blank. The first row is `00100100` in binary or `0x24` in hexadecimal. If we draw one dot per terminal cell, we need six rows no matter how hard we try to economize.

Hang on, take a look at these three characters: `▀▄█`.

## Two dots in a column, top and bottom

In the [Unicode Block Elements chart](https://www.unicode.org/charts/PDF/U2580.pdf), `U+2580` is the upper half block `▀`, `U+2584` the lower half block `▄`, and `U+2588` the full block `█`. I've left one out. What if neither half of the cell lights up? Just type a space.

Put the first two rows of the picture together and read a column at a time from the far left. The first column is blank top and bottom, the second lights up only at the bottom, and the third lights up in both halves. Before you've even finished reading, we have the characters for our first three cells: a space, `▄`, and `█`.

| Upper dot `top` | Lower dot `bottom` | `top + 2 * bottom` | Character sent to the canvas |
| --- | --- | --- | --- |
| 0 | 0 | 0 | Space |
| 1 | 0 | 1 | `▀` |
| 0 | 1 | 2 | `▄` |
| 1 | 1 | 3 | `█` |

There are two numbering schemes here and they're easy to get tangled up in. When reading a row of the original picture, we go from the most significant bit to the least, with the high bit on the left. Within a single cell, though, I use the low bit for the upper dot and the second bit for the lower dot. This time we're building an index into a lookup table. You could just as well use the second bit for the upper dot if you swapped the two half blocks in the table too.

Create `ui/icon.hpp` in `~/my-tui`. Put all six rows of the picture above in `rows`, then fill `blocks` with the rightmost column of the table:

```cpp
#pragma once
#include "../base/canvas.hpp"
#include <array>

namespace tui {
inline void icon(Canvas& c, int x, int y, int ink) {
    constexpr std::array<unsigned, 6> rows{0x24, 0x7e, 0xff, 0xdb, 0x7e, 0x24};
    constexpr std::string_view blocks[] = {" ", "▀", "▄", "█"};
    for (int pair = 0; pair < 3; ++pair) {
        for (int col = 0; col < 8; ++col) {
            auto mask = 0x80U >> col;
            int top = (rows[2 * pair] & mask) != 0;
            int bottom = (rows[2 * pair + 1] & mask) != 0;
            c.put(x + col, y + pair, blocks[top + 2 * bottom], ink);
        }
    }
}
}  // namespace tui
```

Try the pair in the middle of the original picture with two holes in it. `pair` is 1, the upper row is `0xff`, and the lower one is `0xdb`. For the third dot from the left, `col` is 2 and the corresponding `mask` is `0x20`. The bit is set in the upper row and clear in the lower one, so we should draw `▀`. Look for it in the second row in a moment.

Our picture had 48 dots we could switch on and off independently. Now it takes just 24 terminal cells on the canvas. We haven't lost control over a single light so far, but we don't have quite as much freedom with the colors of the two lights. Look at the last argument to `c.put`. There's just one `ink` for the whole cell. When both dots are lit, `█` can paint both halves only in the same foreground color.

## What if we want green on top and red below

Temporarily replace `main.cpp` in the project root with this little program. Keep all the counter headers. We don't have to wait for keystrokes today. We can draw the picture and exit.

```cpp
#include "ui/icon.hpp"
#include <iostream>

int main() {
    tui::Canvas c(19, 3);
    tui::icon(c, 0, 0, 36);
    tui::icon(c, 11, 0, 0);
    std::cout << c.plain();
    std::cout << "\x1b[32;41m▀\x1b[0m\n";
}
```

Run this in the project directory. This entry point doesn't call `tui::run`, so there's no need for `--plain`.

```bash
cmake -S . -B build
cmake --build build --parallel 2
./build/tui
```

The first three lines are the icons printed by `c.plain()`. Did you find the third cell from the left in the second row of the icon? Look a little further down. There's also a tiny colored cell at the bottom left.

![Both icons use the same light-colored block characters. The half block written separately on the fourth line is green on top and red below](../images/terminal/half-block.png)

We passed 36 on the left and 0 on the right, so why do the icons look identical? We took the plain text path and didn't even bring in the [renderer](../03-canvas/14-full-frame.md). `plain()` didn't carry the cells' `ink` through to the output. For the fourth line, though, I bypassed the canvas and sent the terminal a style command myself. In a terminal that supports these colors, you should see a cell that's green on top and red below.

This time we're using `▀`. According to the [xterm documentation for SGR](https://invisible-island.net/xterm/ctlseqs/ctlseqs.html), 32 sets the foreground to green and 41 sets the background to red. The glyph fills the upper half of the cell, leaving the background visible in the lower half. After writing that cell we reset the style with 0 so the command line doesn't change color too.

Run `./build/tui | od -An -tx1` and work backward from the end. The final `0a` is a newline, the preceding `1b 5b 30 6d` resets the style, and just before that, `e2 96 80` is the UTF-8 encoding of `▀`. The sequence that sets its colors is `1b 5b 33 32 3b 34 31 6d`. Look at that. Just to give one character two colors, the control sequence in front takes 8 bytes on its own. We've saved rows on the screen, but the output byte count is a separate calculation.

::: warning If you plan to use two-color icons with the differential renderer
Don't just stuff the bytes that set the background into `Cell::text`. The canvas still needs to know how many columns the cell occupies, and we must be able to detect a change between frames even when only the background changes. I'd add a background color to the style, let the renderer emit the control sequences, and make sure ordinary text afterward can switch back to its own background. If the font leaves space around block characters, you may see fine gaps on the actual screen too. You can investigate those separately from cell positions in the plain text.
:::

## A picture that looks the same backward

Replace `0x80U >> col` with `0x01U << col`, rebuild, and run it. We're clearly reading dots from the right this time, so why does the picture still look the same? Read those six lines at the start from right to left. Every line reads the same as it does from left to right. The picture I picked for the demo really isn't much good for checking horizontal direction.

Change just the `0x24` in the first row to `0x80` so only the far-left dot lights up. Draw it once with the original mask and once with the new one, and you'll see that light move from one side to the other. To check the vertical order, change the first two rows to `0xa0` and `0x60`. With the original mask, the first three cells should read `▀▄█`. Now change just the index to `2 * top + bottom`. The first two characters swap places, but the bottom row hasn't jumped to the top.

Restore the original bitmap, mask, and index when you're done, then run `ctest --test-dir build --output-on-failure`. The status line and text width tests pass as usual, but if I wanted the computer to check this picture too, I'd keep that asymmetric set of dots we just tried.

We fit six rows of dots into three because a single character can represent several different patterns. Next we'll try to [select 101 values on a slider just 21 cells wide](./36-slider.md). Think we can squeeze them in?

Compare with the source: [`ui/icon.hpp`](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch06-widgets/ui/icon.hpp), [`examples/lesson33.cpp`](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch06-widgets/examples/lesson33.cpp).
