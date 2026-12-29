---
title: "47 · Drawing Eight Dots in One Braille Character"
chapter: 8
order: 47
description: "Starting with a vertical line, we'll work out Braille dot numbers, a mask, and UTF-8 bytes, add a Dots layer for plotting individual points on the character canvas, then use a half-cell pattern to catch a mistake in the dot table."
tags: [host, cpp-modern, intermediate, 实战]
difficulty: intermediate
platform: host
cpp_standard: [23]
prerequisites: ["46 · Why the Same Samples Look Different on Two Charts"]
related: ["48 · Where to Break the Line When Samples Go Missing"]
current_status:
  title: Work in progress
  detail: This early draft was written with an LLM. We’re sharing it now to get feedback.
  variant: polishing
translation:
  source: documents/vol8-domains/gui-graphics/cpptui/08-monitor/47-braille.md
  source_hash: 794bb1d154422b5fb46a95eca4669c71bbb99f13335e97e98bcf092277a891f0
  translated_at: '2026-12-29T06:16:17+00:00'
  engine: anthropic
  token_count: 1596
---

# 47 · Drawing Eight Dots in One Braille Character

`⡇` and `⢸`. Copy those two characters into your terminal and take a look. With a suitable font, you should see two short vertical lines, one on the left and one on the right. I'd like to draw them in the same cell to get `⣿`.

If you remember the code for [writing text to the canvas](../03-canvas/13-cells.md), you probably know where the trouble lies. Write twice at the same coordinates and as soon as the second character arrives, the first gets erased. When we draw a polyline, we might have to plot a point at the top left of a cell and later another at the bottom right. To keep both in the end, who should remember what we've drawn so far?

## How we put together that vertical line on the left

When we [drew little bars with block characters](46-scale.md), each character could take just one of eight heights. This time we'll borrow Unicode's Braille patterns. Turn to [Chapter 21 of the Unicode Standard](https://www.unicode.org/versions/Unicode17.0.0/core-spec/chapter-21/) and it starts with Braille. What's encoded here is the pattern of dots. How to read the same set of dots in different languages is another matter.

Six-dot Braille has three positions on each side. Eight-dot Braille adds a row at the bottom, keeping the original numbers for the first six dots. So after counting dots 1 through 3, we have to go back up to the top right for 4.

```text
(1) (4)
(2) (5)
(3) (6)
(7) (8)
```

Look up `⡇` in the [official code chart](https://www.unicode.org/charts/PDF/U2800.pdf). Its name contains `DOTS-1237`, exactly that vertical line on the left. To build the pattern, we can reserve one bit for each of the eight dots, with the low bit corresponding to dot 1 and the high bit to dot 8. Wherever a bit is 1, that dot is lit. The number we use to keep track of the lit dots is called a **mask**.

Now add the values for dots 1, 2, 3, and 7. We get `1 + 2 + 4 + 64 = 71`, or `0x47` in hexadecimal. Braille patterns run from U+2800 through U+28FF. Add `0x47` to the start and we get U+2847. Check the chart again and sure enough, it's `⡇`.

## From a point in the plot to a character on the canvas

I'd like whoever's drawing the line to have to give us only coordinates. Say we start at `(0, 0)` in the top left and move across to `(3, 6)`. That's a point in the plot. Which character on the canvas does it fall in?

Each character holds two dots across and four down. The column `3 / 2` and row `6 / 4` both come out to 1, so we're at the second character in the second row of the plot. And within that character? Horizontally we have `3 % 2 = 1` left over, vertically `6 % 4 = 2`. That's the third row in the right column, dot 6. Subtract one from the dot number and we get bit 5 of the mask.

Subtract one from every entry in the dot number table above and we get the table below for looking up bit positions by row and column. Let's put the plot position, dimensions, and masks together in `~/my-tui/plot/dots.hpp`. Leave the existing `base/canvas.hpp` alone. We can reach it by a relative path without changing the project configuration.

```cpp
#pragma once
#include "../base/canvas.hpp"

namespace tui {
class Dots {
    Canvas& canvas_;
    int x_, y_, w_, h_;
    std::vector<unsigned char> masks_;

public:
    Dots(Canvas& c, int x, int y, int w, int h) : canvas_(c), x_(x), y_(y), w_(w), h_(h) {
        if (w < 1 || h < 1 || x < 0 || y < 0 || x > c.cols() - w || y > c.rows() - h)
            throw std::invalid_argument("plot area");
        masks_.resize(w * h);
    }
    int width() const { return w_ * 2; }
    int height() const { return h_ * 4; }
    void point(int x, int y) {
        if (x < 0 || y < 0 || x >= width() || y >= height()) return;
        constexpr int bits[4][2] = {{0, 3}, {1, 4}, {2, 5}, {6, 7}};
        auto& mask = masks_[(y / 4) * w_ + x / 2];
        mask |= 1U << bits[y % 4][x % 2];
        unsigned u = 0x2800 + mask;
        std::string text{char(0xe0 | (u >> 12)), char(0x80 | ((u >> 6) & 63)),
                         char(0x80 | (u & 63))};
        canvas_.put(x_ + x / 2, y_ + y / 4, text, 36);
    }
};
}  // namespace tui
```

See how `point` still overwrites the old character every time? Before it does, though, it finds that character's own `mask`, adds the new dot with bitwise OR assignment `|=`, then replaces the old character with **the complete pattern after combining the dots**. The canvas doesn't need to know whether we've just given it four dots or five. Whoever's drawing the line needn't know there are four miniature plots on the right either, because `width()` and `height()` already give the number of dots available in this plotting area.

There are two ways to go out of bounds here and I've deliberately given them different outcomes. If the rectangle set aside for `Dots` doesn't even fit on the canvas, we need to go back to whoever laid it out, so construction reports `plot area`. Once we've allocated the area, if a point on a line falls outside the rectangle, `point` skips it and leaves the neighboring text alone. That's point-by-point clipping at its simplest.

## Which three bytes the terminal receives

`0x2800 + mask` gives us a Unicode code point. For the conversion to UTF-8, compare [Section 3 of RFC 3629](https://www.rfc-editor.org/rfc/rfc3629.html#section-3). The Braille range uses the three-byte form, `1110xxxx 10xxxxxx 10xxxxxx`. So the code takes six bits at a time from right to left, masking off the rest with `63`, or `111111` in binary, leaving four bits at the far left.

For U+2847 from earlier, the three groups are `0x2`, `0x21`, and `0x07`. Add the prefix for each byte and what we send is `E2 A1 87`. We've written just the one form needed to encode Braille patterns. Don't go replacing a general-purpose UTF-8 encoder with these three lines.

## All eight dots lit, but the test still misses a spot

Replace `main.cpp` with the program below. The canvas is only one character big. The first pass draws just the left side, then we fill in the right too. Notice that I've gone out of my way to draw the bottom-right dot a second time.

```cpp
#include "plot/dots.hpp"
#include <iostream>

int main() {
    tui::Canvas c(1, 1);
    tui::Dots dots(c, 0, 0, 1, 1);
    for (int y = 0; y < 4; ++y) dots.point(0, y);
    std::cout << c.plain();
    for (int y = 0; y < 4; ++y) dots.point(1, y);
    dots.point(1, 3);
    std::cout << c.plain();
    return c.plain() == "⣿\n" ? 0 : 1;
}
```

Rebuild in `~/my-tui`:

```bash
cmake -S . -B build
cmake --build build --parallel 2
./build/tui
```

![The first character below the command lights only the four dots on the left. The second lights all eight](../images/terminal/braille.png)

Don't count the two lines together. The first line has only the four dots on the left, `⡇`. It's the next line down that has `⣿` with all eight dots lit.

::: warning Where to look first if the font can't draw it
If you get boxes, run `./build/tui | od -An -tx1` and check whether the first line has the bytes `e2 a1 87` we calculated above followed by a newline, `0a`. If the bytes match, check whether the terminal font has those glyphs and whether each occupies one column when displayed. The eight dots here are part of the glyph. I can't make every font space them equally closely.
:::

Temporarily change `mask |=` to `mask ^=`, rebuild, and run. The second line becomes `⡿`, and `echo $?` immediately afterward gives 1. Compare the C++23 [bitwise logic operations](https://en.cppreference.com/w/cpp/language/operator_arithmetic.html). XOR the same bit twice and the second operation switches off the bottom-right dot the first lit up. It's perfectly normal for two line segments to share an endpoint. Surely we don't want a missing dot every time they meet? Change it back to `|=`.

Now let's deliberately make a more entertaining mistake. Change `bits` to number the positions from left to right, row by row, then rebuild and run:

```cpp
constexpr int bits[4][2] = {{0, 1}, {2, 3}, {4, 5}, {6, 7}};
```

The exit code can still be 0! All eight bits are set at the end. How could you tell from `⣿` alone what order they were set in? On the first line, though, the four dots in the left column now use bits 0, 2, 4, and 6. Together that's `0x55`, which draws `⡕`. To catch this mistake too, add `if (c.plain() != "⡇\n") return 2;` just after the first output, then restore the original bit table and rebuild.

Now that we have `Dots`, next time we'll draw a stretch of a current trace on a canvas 17 columns wide by 4 rows high. We'll deliberately leave out a reading in the middle to see [whether the two neighboring segments take it upon themselves to join up](48-gaps.md).

Compare with the source: [`examples/lesson45.cpp`](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch08-monitor/examples/lesson45.cpp), [`plot/dots.hpp`](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch08-monitor/plot/dots.hpp).
