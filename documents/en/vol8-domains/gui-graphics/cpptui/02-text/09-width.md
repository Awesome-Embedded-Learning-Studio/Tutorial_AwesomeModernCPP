---
title: "09 · Why `A中B` Takes Five Bytes but Only Four Columns"
chapter: 2
order: 9
description: "Draw a vertical bar to the right of Chinese and English labels, try padding by byte count, code point count, and terminal columns, then see why a combining accent can throw the bar off by one cell."
tags: [host, cpp-modern, beginner, 实战]
difficulty: beginner
platform: host
cpp_standard: [23]
prerequisites: ["08 · Reading `雪` as a Single Code Point"]
related: ["10 · Does Adding an Accent Move the Cursor One More Cell"]
current_status:
  title: Work in progress
  detail: This early draft was written with an LLM. We’re sharing it now to get feedback.
  variant: polishing
translation:
  source: documents/vol8-domains/gui-graphics/cpptui/02-text/09-width.md
  source_hash: 447d62f1a9c2df3e9ff7f715cd77cd38670d4080af02fa75dd816bbe17df7384
  translated_at: '2026-12-29T06:09:50+00:00'
  engine: anthropic
  token_count: 1354
---

# 09 · Why `A中B` Takes Five Bytes but Only Four Columns

Now that we have [a function that reads `雪` as a single code point](./08-utf8.md), let's take another shot at lining up the checkboxes after `SCK` and `时钟` (Clock). This time, instead of counting bytes, we'll cross off one cell on our graph paper for every code point we read. Of the eight cells available, we'll fill whatever's left with spaces.

`SCK` has three code points, so add five spaces. `时钟` has two, so add six. Try it in your terminal. I've replaced the checkboxes with vertical bars to make it easy to compare the lines:

```bash
printf '12345678|\nSCK     |\n时钟      |\n'
```

If your terminal draws Chinese characters two cells wide, the bar on line three will land to the right of the ruler. [Last time, padding by byte count](../01-terminal/07-test-status.md) put it two cells too far left. All that work writing a decoder, and now we're off by two cells in the other direction!

## What to measure text in

Put `A中B` under the ruler and take a look:

```bash
printf '12345678|\nA中B    |\n'
printf 'A中B' | od -An -tx1
```

To find `B` in the string, you have to skip one byte for `A` and three for `中`. Where is `B` in the sequence of code points? Only two come before it. But on a terminal, starting in column one, `A` takes the first column, `中` spans the second and third, and `B` goes in the fourth. To get the bar into column nine, we still need four spaces after `B`.

If you've written a GUI, you've probably seen something like this. In Qt, say you've drawn a piece of text and want to draw another immediately after it. Can you just add the length of the first string to the x-coordinate? [Qt 6's QFontMetrics](https://doc.qt.io/qt-6.8/qfontmetrics.html) provides `horizontalAdvance` specifically to tell you how far right the next drawing position moves after that text. It also provides `boundingRect`, which measures a rectangle enclosing the drawn text. Think of a space. It leaves no visible mark, yet the next character still has to move right. That makes it easy to see the difference between the two questions.

We want to know where the next character goes, too, only we're measuring in terminal columns. `A中B` uses four. That leaves one problem: how does the program know to give `中` two columns?

## Start with a very small table

Unicode has a property called East Asian Width. You can read about its origins in [UAX #11, East Asian Width](https://www.unicode.org/reports/tr11/). When working with East Asian text, we often run into the distinction between fullwidth and halfwidth forms. Put `A` and `Ａ` side by side. We read them as the same letter, but the latter is a different code point, U+FF21, and is often allotted two cells in a layout.

Before you try to turn that annex into a column width table for every terminal, read its note about modern terminal emulators. This property alone doesn't give us layout rules for all terminals. The width of some characters depends on the environment, and for others it depends on their neighbors.

I've decided to keep our table small enough to take in at a glance. The common Chinese characters in our channel names fall between U+4E00 and U+9FFF. Fullwidth letters, digits, and a set of punctuation marks fall between U+FF01 and U+FF60. Give both ranges two columns. For now we'll also give two columns to the large block of symbols from U+1F300 through U+1FAFF. We'll try a smiley from that range shortly. Count everything else as one column for now.

In `~/my-tui`, create `base/width.hpp` alongside `utf8.hpp`:

```cpp
#pragma once
#include "utf8.hpp"

namespace tui {
inline int columns(char32_t c) {
    if (c >= 0x4e00 && c <= 0x9fff) return 2;
    if (c >= 0xff01 && c <= 0xff60) return 2;
    if (c >= 0x1f300 && c <= 0x1faff) return 2;
    return 1;
}

inline std::size_t simple_width(std::string_view s) {
    std::size_t width = 0;
    while (!s.empty()) {
        auto [value, bytes] = decode(s);
        width += columns(value);
        s.remove_prefix(bytes);
    }
    return width;
}
}  // namespace tui
```

Watch `width` and `bytes` in the loop. On the iteration that reads `中`, `width` goes up by 2 but the start of `s` has to advance 3 bytes. Pass 2 to `remove_prefix` and the next thing you read will be the last continuation byte of `中`.

::: warning We've left plenty of gaps in this table on purpose
Those three ranges are this little program's estimate of width. They don't even include common Japanese kana. Nor does the third range check each symbol individually to decide whether it should be displayed as emoji. Try your own name, by all means, but don't use the result to declare that your terminal got it wrong.
:::

## Do the checkboxes finally have the same amount of room

Replace `main.cpp` with the version below. Leave the existing project configuration and `status_test.cpp`, which checks the status line separately, alone.

```cpp
#include <iostream>
#include <string>

#include "base/width.hpp"

int main() {
    for (std::string_view s : {"A中B", "SCK", "时钟", "e\u0301"}) {
        auto w = tui::simple_width(s);
        std::cout << s << std::string(w < 8 ? 8 - w : 0, ' ') << "| bytes=" << s.size()
                  << " columns=" << w << '\n';
    }
}
```

If `w` is less than eight columns, pad the difference with spaces. If the text already fills eight columns or more, skip the padding for now and print the text as usual. That way we can see both the program's width estimate and where the bar ends up when we use that estimate for layout. Run this from the project root:

```bash
cmake -S . -B build
cmake --build build --parallel 2
ctest --test-dir build --output-on-failure
./build/tui
```

![The bars after `A中B`, `SCK`, and `时钟` line up, but the bar on the combining-accent line comes one cell early even though the program reports a width of 2](../images/terminal/column-width.png)

Compare the positions of the bars in your own terminal. `时钟` and `A中B` differ by one byte but get the same number of spaces. `SCK` takes one column less, so the program adds one more space. This time `时钟` and `SCK` finally have a chance to line up.

Try adding `"ＡＢ"` to the list of strings. Note that these are fullwidth letters. With the current table you'll get four columns. Comment out the fullwidth range check in `columns` and rebuild. Now the program counts only two columns. The terminal doesn't know you've edited a header. If it still gives each of those letters two columns, the two extra spaces will push the bar to the right. Restore that check when you're done.

As for the `100% tests passed out of 1` that CTest reported, remember what it checked? It never even ran this loop. The evidence is on the last line: `e\u0301` is reported as taking two columns, but on a terminal that draws the accent above the `e`, the bar arrives one cell earlier than on the first three lines.

That's why I named the function `simple_width`. If you like, you could add a condition to `columns` that always gives the accent zero columns. But put it at the very beginning of the text, without even an `e` in front of it, and whose head are you going to draw it over? Let's [put an accent on a letter](./10-clusters.md) and try again.

You'll find [the column width table](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch02-text/base/width.hpp) and [the program that draws the bars](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch02-text/examples/lesson08.cpp) in the repository.
