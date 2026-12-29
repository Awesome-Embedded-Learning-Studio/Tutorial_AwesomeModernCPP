---
title: "14 · Drawing the Entire Canvas in the Terminal"
chapter: 3
order: 14
description: "The two characters in `时钟` take six UTF-8 bytes. Why does drawing them once take thirty-six? Find each character's position and color in the control sequences and see how many bytes a continuation cell costs."
tags: [host, cpp-modern, intermediate, 实战]
difficulty: intermediate
platform: host
cpp_standard: [23]
prerequisites: ["13 · Writing an A over the Right Half of `时`"]
related: ["15 · Do We Need to Send the Same Picture Twice"]
current_status:
  title: Work in progress
  detail: This early draft was written with an LLM. We’re sharing it now to get feedback.
  variant: polishing
translation:
  source: documents/vol8-domains/gui-graphics/cpptui/03-canvas/14-full-frame.md
  source_hash: 0b44e58717c527daede207ade22db6de144282cd7dca1a744ab55aa7ffd62bfa
  translated_at: '2026-12-29T06:12:58+00:00'
  engine: anthropic
  token_count: 1376
---

# 14 · Drawing the Entire Canvas in the Terminal

Could you change [the `时钟` (Clock) on our canvas](./13-cells.md) to cyan? We haven't used the fourth argument to `put` yet. Pass 36 and run the program again. If you're still printing with `plain()` as we did last time, did the color change?

I wish it would. But take a look at `plain()`. All it takes from each cell is `text`. It never even reads `ink`. How's the terminal supposed to guess?

We could add color instructions to `plain()`, of course. But then if you saved the channel table to a file and opened it in an editor that didn't understand control sequences, you'd see a lot of odd symbols mixed in with the text. I'd like to keep that clean text and write another function, `draw`, specifically to display the same canvas in a terminal. We call the layer that turns the picture in memory into something a display device can use the **renderer**.

## Where `钟` goes after we draw `时`

The easiest thing would be to hand `时钟` to the terminal in one go and let it write from left to right. I'd like to make life easier for us later, so even if all we need to draw is `钟`, we can jump straight to its position and write it on its own. Remember the instruction for [moving the cursor to row three, column five](../01-terminal/05-cursor-position.md)?

On the canvas, `钟` is at `(2, 0)`, column then row, counting from 0. The terminal's Cursor Position instruction (CUP) puts the row first and counts both from 1. So we write `\x1b[1;3H` to get there, immediately follow it with `\x1b[36m` to select cyan as the foreground color, then write `钟`. Each `\x1b` here stands for one ESC byte.

You can look up Cursor Position and Erase in Display (ED) in [Chapter 3 of the VT100 User Guide](https://vt100.net/docs/vt100-ug/chapter3.html). For cyan you'll need [xterm's table of SGR display attributes](https://invisible-island.net/xterm/ctlseqs/ctlseqs.html). Don't go hunting for color 36 in the old VT100 manual.

## Draw the character to the left of `钟`, too

Add `paint.hpp` to `~/my-tui/base`, alongside `canvas.hpp`. This time we'll start by clearing the screen every time we draw a frame (one complete picture), regardless of what's already in the terminal.

```cpp
#pragma once
#include "canvas.hpp"
#include <format>

namespace tui {
inline std::string draw(const Canvas& now) {
    std::string out = "\x1b[2J";
    for (int y = 0; y < now.rows(); ++y) {
        for (int x = 0; x < now.cols(); ++x) {
            const auto& cell = now.at(x, y);
            if (cell.width == 0) continue;
            out += std::format("\x1b[{};{}H\x1b[{}m", y + 1, x + 1, cell.ink);
            out += cell.text;
        }
    }
    return out + "\x1b[0m";
}
}  // namespace tui
```

Plug `x = 2`, `y = 0`, and `ink = 36` into [`std::format`, introduced in C++20](https://en.cppreference.com/w/cpp/utility/format/format.html), and the three `{}` placeholders give us exactly the two instructions above. We're still compiling the project as C++23. Like the free functions we wrote earlier, this one is defined in a header and marked `inline` so multiple source files can include the same definition.

I'd rather send an extra color instruction here. Suppose `时` is cyan and `钟` should use the default color. If we send nothing at all when `ink` is 0, the cyan we just selected is still in effect, and `钟` turns cyan, too. As written, plugging in 0 sends `\x1b[0m`, which restores the default display attributes. We send it again at the end so it won't affect the next command you type.

Only for a continuation cell with width 0 does the renderer skip even moving to the position. The character to its left already drew over that space. If you think it can't hurt to go through the loop anyway since `text` is empty, we'll measure that very thing in a moment.

::: warning Clearing the screen and moving the cursor home are separate instructions
`\x1b[2J` erases the entire visible display area, even the content outside our four-column canvas. It doesn't send the cursor to the top left. The first cell starts in the top left because the loop sends `\x1b[1;1H`. Try this in a terminal where you don't mind clearing the screen.
:::

## Yet there's only one line of text on screen

Replace `~/my-tui/main.cpp` with the following. Notice that calling `draw` doesn't write anything to the terminal yet. Only at `std::cout << first << second` do both sets of instructions go to standard output together.

```cpp
#include "base/paint.hpp"
#include <iostream>

int main() {
    tui::Canvas c(4, 1);
    c.put(0, 0, "时钟", 36);
    auto first = tui::draw(c);
    auto second = tui::draw(c);
    std::cout << first << second << '\n';
    std::cout << first.size() << ' ' << second.size() << '\n';
}
```

Configure the project in `~/my-tui` and run the existing `status_test` and `text_test`, too:

```bash
cmake -S . -B build
cmake --build build --parallel 2
ctest --test-dir build --output-on-failure
```

<details>
<summary>Excerpts from configuration, compilation, and test output (timings and progress may vary)</summary>

```text
-- Configuring done (0.2s)
-- Generating done (0.0s)
```

```text
[ 83%] Built target tui
```

```text
1/2 Test #1: status.line ......................   Passed    0.00 sec
2/2 Test #2: text.width .......................   Passed    0.00 sec

100% tests passed out of 2
```

</details>

Now run the main program. Once you've pressed Enter, can you still see the `./build/tui` command you just typed?

```bash
./build/tui
```

![Just one cyan `时钟` remains at the top left of the terminal. The two 36s below are the byte counts of the two frames](../images/terminal/full-frame.png)

The clear-screen instruction erased even the command we just typed. Both frames draw in the same place, so only one cyan `时钟` remains on screen. The line `36 36` underneath, though, records both lengths.

`时钟` takes just 6 bytes in UTF-8. Where did the other 30 go? Try `./build/tui | od -An -tx1`. This time the terminal won't clear, and `od` will show the original control bytes, too. Count only the first frame. Leave out the newline used to print the numbers at the end.

Clearing the screen takes 4 bytes and the final reset takes another 4. The remaining 22 bytes split evenly between `时` and `钟`. For each character, positioning takes 6 bytes and selecting cyan takes 5. Switch to two-digit coordinates and the positioning string will get a little longer still.

## How many bytes an empty string can add to a frame

Comment out `if (cell.width == 0) continue;` in `draw`, the line that skips continuation cells. Rebuild with `cmake --build build --parallel 2` and run `./build/tui` again. The numbers have changed:

```text
58 58
```

The empty string really didn't add a single byte. But when the loop got to the continuation cell for `时`, the cursor still made a trip to row 1, column 2, and we selected cyan all over again. Each of the two continuation cells cost an extra 11 bytes, turning 36 into 58. In the original text hardcopy captured with GNU Screen, the only visible characters were still `时` and `钟`. From the text alone you couldn't tell which two extra sets of instructions we'd sent.

Put the check that skips continuation cells back and rebuild. You can also try `Canvas c(10, 3)` with a few lines of text. Remember to include the ordinary spaces in cells you haven't filled when you do the arithmetic.

To keep both versions of the renderer side by side, the reference project saves your `base/paint.hpp` as [`examples/full_frame.hpp`](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch03-canvas/examples/full_frame.hpp), with [`examples/lesson13.cpp`](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch03-canvas/examples/lesson13.cpp) as its entry point. You don't need to rename yours.

Still, something bothers me. We got `时钟` onto the screen just fine the first time. [Could we do away with that second 36 altogether](./15-delta.md)?
