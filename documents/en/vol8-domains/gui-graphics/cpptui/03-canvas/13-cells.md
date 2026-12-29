---
title: "13 · Writing an A over the Right Half of `时`"
chapter: 3
order: 13
description: "Write `时钟` on a four-column canvas, then put an A in the second column. Follow an extra column back to the way we overwrite wide characters and decide how the canvas should clip text."
tags: [host, cpp-modern, intermediate, 实战]
difficulty: intermediate
platform: host
cpp_standard: [23]
prerequisites: ["12 · Keeping the Unit in Place as the Number Grows"]
related: ["14 · Drawing the Entire Canvas in the Terminal"]
current_status:
  title: Work in progress
  detail: This early draft was written with an LLM. We’re sharing it now to get feedback.
  variant: polishing
translation:
  source: documents/vol8-domains/gui-graphics/cpptui/03-canvas/13-cells.md
  source_hash: ea4a59bb63618fcacdbb1c05ca9dbb1d95d792501a38fc9b458878afd1849729
  translated_at: '2026-12-29T06:12:58+00:00'
  engine: anthropic
  token_count: 1781
---

# 13 · Writing an A over the Right Half of `时`

Take a look at [the readings we laid out last time](../02-text/12-alignment.md). The second line starts with `时钟` (Clock). If I ask you to replace the second character with `A`, that's easy. You end up with `时A`.

But what if I ask you to put the `A` in the **second column**?

Counting from 0, the second column has an x-coordinate of 1. Count UTF-8 bytes and index 1 falls in the middle of the encoding of `时`. Take one glyph at a time with [the `next_glyph` we wrote earlier](../02-text/10-clusters.md) and index 1 lands on `钟` instead. The place we want to write is the right-hand cell of the two occupied by `时`.

Who would ever edit text that way, you might ask. I certainly wouldn't when writing an article. But suppose a small window pops up over this line of readings and the left edge of its frame lands right in the second column. Are you going to draw the frame around that character?

## Try drawing in memory first

Here's how I'd like to draw this window. Draw the readings underneath first, then put the frame on top. Erase any wide character the frame touches in its entirety and leave the others where they are. That way the function drawing the readings doesn't even have to know there's a pop-up coming.

Desktop GUIs also keep a picture in memory temporarily and send it to the display once it's ready. Qt 6's [QBackingStore](https://doc.qt.io/qt-6/qbackingstore.html), for example, sets aside a drawing area for a window and can update just a specified region of the window from it. In a terminal, we can say which character to write at which row and column, but we can't color just the few pixels on the right of `时`. Let's work with what the terminal can do. We'll keep a table in memory with one cell per column and call it `Canvas`.

Create `base/canvas.hpp` in `~/my-tui` and write the following sections one after another. We're still using C++23 on Linux. I'll start with a single cell. See whether you think a space and an empty string are interchangeable.

```cpp
#pragma once
#include "text.hpp"
#include <stdexcept>
#include <utility>
#include <vector>

namespace tui {
struct Cell {
    std::string text = " ";
    int width = 1;
    int ink = 0;
    bool operator==(const Cell&) const = default;
};
```

We store the whole of `时` in column 0 and set its width to 2. If we store another `时` in column 1, reading across gives us `时时`. What about putting a space there? `时` already takes two columns on its own. Add a space and `钟` has to shift to the right.

So we leave `text` empty in column 1 and set `width` to 0 to mean “the character on the left is using this cell.” We'll call it a **continuation cell**. An actual blank, on the other hand, stores a space with a width of 1, exactly the initial values in `Cell`. We reserve `ink` for color and use 0 for now. The `= default` at the end is a [defaulted comparison, available since C++20](https://en.cppreference.com/w/cpp/language/default_comparisons.html). When we compare two cells later, even the color will count.

## Anyone can read a cell. Should they be able to change just one

![Overwriting a wide character: writing A in column 1 restores a space in column 0 and leaves `钟` in column 2 untouched](../images/lesson12-cells.png)

Take a pen and change the continuation cell in column 1 of the diagram to `A`. Leave the `时` on its left alone for now. Read the text of all four cells together and you get `时A钟`. Well, there's a trick! We've fitted five columns of text on a four-column canvas.

I'm not going to give callers the power to edit cells directly. To write text, they have to go through the canvas so it has a chance to erase the old characters completely. Continue inside the `namespace tui` we opened earlier:

```cpp
class Canvas {
    int cols_, rows_;
    std::vector<Cell> cells_;

    void erase(std::size_t i) {
        if (cells_[i].width == 0) --i;
        if (cells_[i].width == 2) cells_[i + 1] = {};
        cells_[i] = {};
    }

public:
    Canvas(int cols, int rows) : cols_(cols), rows_(rows) {
        if (cols < 1 || rows < 1 || cols > 512 || rows > 512)
            throw std::invalid_argument("canvas dimensions");
        cells_.resize(cols * rows);
    }

    int cols() const { return cols_; }
    int rows() const { return rows_; }
    const Cell& at(int x, int y) const {
        if (x < 0 || y < 0 || x >= cols_ || y >= rows_) throw std::out_of_range("canvas position");
        return cells_[y * cols_ + x];
    }
```

It's easier to follow `erase` if you pass in 1. Seeing a width of 0, it steps back from the continuation cell to column 0. The character there takes two cells, so both column 1 and column 0 go back to ordinary spaces. `erase` changes its own index. The code that calls it in a moment still remembers that the `A` belongs in column 1.

We can step left here because the canvas itself guarantees that the cell to the left of a continuation cell is the start of a wide character. If `at` let you edit cells at will, you could put a width of 0 at the start of a row. Where would that `--i` take us then? That's why `at` only returns a read-only reference and throws `std::out_of_range` even for a read at an invalid position.

The rows in `cells_` sit end to end. With four columns per row, for instance, row 2, column 1 (both zero-based) comes after two full rows and one more cell, at index `2 * 4 + 1`. The constructor restricts both dimensions to the range 1 through 512. Anything outside that range gets a `std::invalid_argument` before we try to allocate cells using that size.

## If there's no room on the right, does the old text survive

This time leave the original `时钟` in place and try to write the two-cell character `中` in the rightmost cell. The new character won't fit. If we erase `钟` before checking the width, haven't we lost a character for nothing? Look at `break` and `erase` below. Which comes first?

```cpp
    void put(int x, int y, std::string_view s, int ink = 0, int room = 512) {
        if (x < 0 || y < 0 || y >= rows_) return;
        while (x < cols_ && !s.empty() && room > 0) {
            auto glyph = next_glyph(s);
            if (glyph.width > room || x + glyph.width > cols_) break;
            const auto i = y * cols_ + x;
            erase(i);
            if (glyph.width == 2) {
                erase(i + 1);
                cells_[i + 1] = {"", 0, ink};
            }
            cells_[i] = {std::move(glyph.text), glyph.width, ink};
            x += glyph.width;
            room -= glyph.width;
        }
    }
```

Each time `next_glyph` takes a piece of text, `x` moves right by the number of columns it occupies. Of course we have to stop at the right edge. But sometimes there's plenty of screen left and a name in the left panel is already about to cover a reading on the right. So the caller can also pass `room` to limit how many columns of new text this call may write. The default of 512 columns covers even our widest row. Whichever limit we reach first, we stop before the first character that won't fit and keep what we've written so far.

::: warning This isn't clipping to an arbitrary rectangle yet
If the starting point is outside the canvas, `put` skips the entire string, even if the latter part would extend inside. One other detail is easy to miss: `room` limits the width of the new text. When we write an `A` over the right half of `时`, we still have to erase the cell to the left, even with a `room` of just 1.
:::

Look back at `erase(i + 1)`. If `erase(i)` can already erase two cells, why call it again? Try putting `中` in column 1 of `时钟`. Its left side touches `时` and its right side touches `钟`. This time we have to erase two whole characters.

One more piece and we can see the result. Join the `text` of each cell row by row. Continuation cells naturally contribute nothing. Remember to close the class and the namespace here.

```cpp
    std::string plain() const {
        std::string result;
        for (int y = 0; y < rows_; ++y) {
            for (int x = 0; x < cols_; ++x) result += at(x, y).text;
            result += '\n';
        }
        return result;
    }
};
}  // namespace tui
```

## Can a four-column canvas print five columns of text

Replace `~/my-tui/main.cpp` with the following. I've deliberately read `plain()` again after the second print so you won't have to count spaces on the terminal.

```cpp
#include "base/canvas.hpp"
#include <iostream>

int main() {
    tui::Canvas c(4, 1);
    c.put(0, 0, "时钟");
    std::cout << c.plain();
    c.put(1, 0, "A");
    std::cout << c.plain();
    return c.plain() == " A钟\n" ? 0 : 1;
}
```

Back in `~/my-tui`, the existing build configuration is all we need:

```bash
cmake -S . -B build
cmake --build build --parallel 2
ctest --test-dir build --output-on-failure
```

Notice the test names (paths omitted here):

```text
1/2 Test #1: status.line ......................   Passed    0.00 sec
2/2 Test #2: text.width .......................   Passed    0.00 sec

100% tests passed out of 2
```

One checks the status line, the other text width. Nobody's checked overwriting yet. You have to run `tui` for the check we just wrote to count.

```bash
./build/tui
```

![The first line reads `时钟`. On the second, A appears in the right half of `时` while `钟` stays in place](../images/terminal/continuation.png)

The two `钟` characters line up vertically, and there's one blank cell at the start of the second line. Type `echo $?` immediately afterward. A 0 means even the newline at the end matched.

Now comment out `if (cells_[i].width == 0) --i;` in `base/canvas.hpp`, the line that steps left on finding a continuation cell. Save and run:

```bash
cmake --build build --parallel 2
./build/tui
echo $?
```

Sure enough, the second line becomes `时A钟`, with an exit status of 1. We didn't change a single line in `plain()`. It read the same four cells as before and still managed to print five columns of text. Restore that line, rebuild, and check that the exit status is back to 0.

Remember our plan to squeeze `中` into the rightmost cell? Add `c.put(3, 0, "中");` after writing the `A` but before the second print. If `钟` disappears this time, go back and check which comes first, `erase` or the width check.

When we printed twice just now, the second line appeared below the first. That's handy for checking results, but who wants a pop-up to push the original window up a line? Next we need to [have the terminal draw this canvas right where it was](./14-full-frame.md).

If you missed a brace while writing the header in pieces, compare your code with the complete [`base/canvas.hpp`](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch03-canvas/base/canvas.hpp) and [`examples/lesson12.cpp`](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch03-canvas/examples/lesson12.cpp).
