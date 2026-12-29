---
title: "12 · Keeping the Unit in Place as the Number Grows"
chapter: 2
order: 12
description: "Set aside a column for a changing frequency reading, compare right alignment with decimal alignment, and try fitting text that's wider than the space we've reserved."
tags: [host, cpp-modern, beginner, 实战]
difficulty: beginner
platform: host
cpp_standard: [23]
prerequisites: ["11 · Check Column Widths in Your Own Terminal"]
related: ["13 · Writing an A over the Right Half of `时`"]
current_status:
  title: Work in progress
  detail: This early draft was written with an LLM. We’re sharing it now to get feedback.
  variant: polishing
translation:
  source: documents/vol8-domains/gui-graphics/cpptui/02-text/12-alignment.md
  source_hash: 276513801a214e9a64f0549b5f9537af957009f1e025495e0e63b1d6b0ea88f8
  translated_at: '2026-12-29T06:09:50+00:00'
  engine: anthropic
  token_count: 1456
---

# 12 · Keeping the Unit in Place as the Number Grows

```text
SCK 9.5 Hz
时钟 19.5 Hz
备用 100.0 Hz
```

Could you tell me the frequency on the second line? With so little text, I expect you found it at a glance. But what if the reading on that same line keeps jumping between `9.5` and `100.0`? You want to watch the frequency change. Having the `Hz` beside it slide back and forth, even though it never changes, is a bit distracting.

Last time we [checked column widths with a vertical bar](./11-width-probe.md), we fixed the position of the bar. Let's fix the starting column of `Hz` first, then work backward to see where we can put the number before it.

## Count left from the `H`

Number the columns on paper starting at 1. I'll put the `H` in column 16 and leave a space in column 15 to separate the number from the unit. One more column to the left, column 14, is just right for the last digit after the decimal point. Now the `5` in `9.5` and the final `0` in `100.0` fall in the same column.

Columns 9 through 14 give us six cells. The shorter `9.5` takes only three, so pad it with three spaces on the left. The longer `100.0` takes five, so it gets just one space on the left. Reserve the first eight cells for the channel name and write it from left to right. Even if you change the name to something a little longer in Chinese, its start will still line up with the channel names below.

Hang on. Do we need to write two sets of code for this? For both the channel name and the reading, we need to answer the same question: once we subtract the width of the text from the space assigned to it, how many cells are left? Once we know that number, the only difference is which side gets the spaces.

## Allotting cells to a piece of text

In `~/my-tui`, create `base/align.hpp` next to `text.hpp`. The `width` function we wrote last time tells us just how many columns a piece of text takes.

```cpp
#pragma once
#include "text.hpp"

namespace tui {
inline std::string field(std::string_view text, std::size_t space, bool right) {
    auto used = width(text);
    std::string pad(space > used ? space - used : 0, ' ');
    return right ? pad + std::string(text) : std::string(text) + pad;
}
}  // namespace tui
```

In `field`, `space` is the number of columns reserved. If `right` is true, we put the spaces before the text. Try it with `时钟` (Clock). The two Chinese characters take four cells, leaving four of the eight free. Use `text.size()` instead and you're right back to [those two misaligned checkboxes](../01-terminal/07-test-status.md).

That `space > used` line deserves a second look. Suppose we gave `时钟` just three cells. Mathematically, `3 - 4` is minus one. Both variables here are `std::size_t`. In our Linux C++23 environment, subtracting them directly yields a very large number under the [rules of unsigned integer arithmetic](https://en.cppreference.com/w/cpp/language/operator_arithmetic.html#Overflows). Pass that to the [string constructor](https://en.cppreference.com/w/cpp/string/basic_string/basic_string.html) as the number of spaces and the program will have something to say about it. Since there's no room to add spaces anyway, we'll only subtract when we have room to spare.

Replace `main.cpp` in the project root with this program. We'll print the same data twice. The first half gives us the three lines from the start of the article, and the second lets `field` lay them out. I've deliberately written the values as strings to fix the format at one decimal place for now. We'll change that separately in a moment.

```cpp
#include <iostream>

#include "base/align.hpp"

int main() {
    struct Reading {
        const char* label;
        const char* value;
    };
    Reading rows[] = {{"SCK", "9.5"}, {"时钟", "19.5"}, {"备用", "100.0"}};
    for (const auto& row : rows) {
        std::cout << row.label << ' ' << row.value << " Hz\n";
    }
    std::cout << '\n';
    for (const auto& row : rows) {
        std::cout << tui::field(row.label, 8, false) << tui::field(row.value, 6, true) << " Hz\n";
    }
}
```

`base` already passes its header search path to `tui`, so we don't need to change `CMakeLists.txt` this time. Run these commands in `~/my-tui`:

```bash
cmake -S . -B build
cmake --build build --parallel 2
ctest --test-dir build --output-on-failure
./build/tui
```

If you've been following along, here's the line to look for in the CTest report:

```text
100% tests passed out of 2
```

`status.line` and `text.width` are still checking the old status line and text measurements. To see today's new `field` at work, look at the output of the last command:

![The same window shows 9.5, 19.5, and 100.0 Hz twice. At the top the unit moves with the number. At the bottom the three decimal points line up, as do the three Hz labels](../images/terminal/alignment.png)

Pick any `H` in the second group and look up or down its column, then do the same with the decimal points. With two cells per Chinese character and one per digit or punctuation mark, the `H` is in column 16 and the decimal point is right in column 13.

::: details If you lose your place while counting, try this diagram
![The same readings concatenated directly and laid out in columns, with the three decimal point positions marked on the right](../images/lesson11-alignment.png)
:::

## Did we write any code to line up decimal points

I've read `field` backward and forward and can't even find the character `'.'`. Try changing the first reading from `"9.5"` to `"9.50"`, then rebuild and run:

```bash
cmake --build build --parallel 2
./build/tui
```

This time `Hz` stays put, but the decimal point in `9.50` moves one cell to the left. All `field` promised was to line up the rightmost characters. The decimal points lined up before only because every line happened to have one digit after the point.

That's also why I like having `field` take a string. If the instrument is supposed to report frequency to the nearest tenth of a hertz, let the code that converts numbers to text consistently keep one decimal place. What if the precision varies and we can't just drop that trailing zero? Give the parts on either side of the decimal point separate columns. Align the integer part to the right and the fractional part to the left, with one fixed column between them for the decimal point. There's little point in fiddling with the width table used by `field` for that.

If you prefer centered readings, you could also write a `center` function that puts half the spare space on the left and the rest on the right. Restore `9.50` to `9.5` first and try it on all three lines. I'd save centering for titles and keep readings right-aligned, because when we compare two frequencies, their ones digits fall in the same column.

## What if `100.0` gets only two cells

Change the label width from 8 to 10, then restore it to 8 and change just the value width from 6 to 8. Both changes add two columns and move the `H` two cells to the right. Now try the reverse. Shrink the two widths to 3 and 2, then rebuild and run again.

You'll find `100.0` still has all five of its original characters. `field` simply stops adding spaces, and the unit beside it has to move over to make room. So much for the positions we fixed on paper.

::: warning A reserved width doesn't stop text from spilling over
`field` sets the minimum number of cells to occupy. It neither clips text nor replaces control characters with displayable text. Our labels and readings here are plain text supplied by the program itself. To confine outside text to a button, we'll have to check the bounds as we draw. If we hit a wide character, we'll also have to decide what to do with a single remaining cell.
:::

Restore the widths to 8 and 6. Compare your code with [the text padding function](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch02-text/base/align.hpp) and [the program that prints the readings](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch02-text/main.cpp) in the repository, then take another look at `时钟` at the start of the second line.

If we want to change just the second cell from the left, concatenating strings on either side won't be enough anymore. That cell lands right in the right half of `时`. So [if we write an A here, what happens to the original `时`](../03-canvas/13-cells.md)?
