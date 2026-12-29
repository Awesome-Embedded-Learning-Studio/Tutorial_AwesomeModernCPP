---
title: "15 · Do We Need to Send the Same Picture Twice"
chapter: 3
order: 15
description: "When `时钟` becomes `闹钟`, which cell does the terminal need to rewrite? Compare two frames to account for 36, 0, and 18 bytes and see when the renderer can trust the previous frame."
tags: [host, cpp-modern, intermediate, 实战]
difficulty: intermediate
platform: host
cpp_standard: [23]
prerequisites: ["14 · Drawing the Entire Canvas in the Terminal"]
related: ["16 · Repainting After Color Changes, Wide Character Replacements, and Resizing"]
current_status:
  title: Work in progress
  detail: This early draft was written with an LLM. We’re sharing it now to get feedback.
  variant: polishing
translation:
  source: documents/vol8-domains/gui-graphics/cpptui/03-canvas/15-delta.md
  source_hash: e15c9d98267000e7b9a0b3f8d8a9ff4163cba643a3deb2fcd9eb97f8ac87458c
  translated_at: '2026-12-29T06:12:58+00:00'
  engine: anthropic
  token_count: 1497
---

# 15 · Do We Need to Send the Same Picture Twice

I have a particularly easy way to save [the 36 bytes of last time's second frame](./14-full-frame.md). Just delete the second call to `draw`. If we know we haven't changed a thing, why draw it again?

But what if I now ask you to change `时钟` (clock) to `闹钟` (alarm clock)?

We can't delete that call this time. But what did `钟` ever do to deserve being erased and written all over again?

## Who knows that `钟` hasn't changed

The programmer knows, of course. But last time's `draw` only gets a canvas that says `闹钟`. You might previously have drawn `时钟`, or maybe `闹铃` (alarm bell), or perhaps you've never drawn anything at all. Show it the same canvas in all three cases and there's different work to do each time. If we want `draw` to decide for itself which characters it can skip, we at least have to tell it what it drew last time.

In the demo below, choose the unchanged picture once, then replace `时` with `闹`. For now, just look at the two canvases, guess which columns need fresh instructions, and compare your guesses with the highlighted cells.

<CppTuiCanvas />

`闹` clearly takes two cells. Why send instructions for just one? Column 1 of the new canvas is a continuation cell. Writing `闹` on the left already fills that position. As for `钟` farther along, there's a perfectly good `钟` in the terminal already. We can skip both positions, but for different reasons.

Comparing the picture we want to draw with the one we believe is already on display and sending the terminal only what needs to change is what we mean here by **differential rendering**. Section 1.3 of [the early BSD curses paper](https://docs-archive.freebsd.org/44doc/psd/19.curses/paper.html) discusses how to avoid unnecessary updates. If you've used modern [ncurses](https://invisible-island.net/ncurses/man/curs_refresh.3x.html), you can call `wnoutrefresh` on several windows to put their contents on the same virtual screen, then call `doupdate` just once to compare and update after they're all done drawing.

That has an interesting consequence. Suppose a clock changes underneath a dialog that completely covers it. The code drawing the clock can change the text as usual. Once the dialog has covered the text and we've compared the two final pictures, the terminal doesn't need to know anything happened underneath.

## What to compare against the first time we draw

In `~/my-tui`, replace all of `base/paint.hpp`. The former free function is now a member of `Renderer`. From now on, keep using the same `Renderer` whenever you draw to the same terminal.

```cpp
#pragma once
#include "canvas.hpp"
#include <format>
#include <optional>

namespace tui {
class Renderer {
    std::optional<Canvas> previous_;

public:
    std::string draw(Canvas now) {
        bool full =
            !previous_ || previous_->cols() != now.cols() || previous_->rows() != now.rows();
        std::string out = full ? "\x1b[2J" : "";
        for (int y = 0; y < now.rows(); ++y) {
            for (int x = 0; x < now.cols(); ++x) {
                const auto& cell = now.at(x, y);
                if (cell.width == 0) continue;
                if (!full && cell == previous_->at(x, y)) continue;
                out += std::format("\x1b[{};{}H\x1b[{}m", y + 1, x + 1, cell.ink);
                out += cell.text;
            }
        }
        previous_ = std::move(now);
        if (!out.empty()) out += "\x1b[0m";
        return out;
    }
};
}  // namespace tui
```

I didn't want to pass off a blank canvas as the previous frame, right from the start. Imagine that the terminal still has compiler messages in it when the program starts, and the first canvas happens to be completely blank. Compare two blank canvases and the program is perfectly happy to write nothing at all. Those compiler messages are still there!

So `previous_` uses [C++17's `std::optional`](https://en.cppreference.com/w/cpp/header/optional.html) to mean “we have a canvas, or we don't have one yet.” With no previous frame, `full` is true and we clear the screen and draw as before. Even if there is a previous frame, I'd rather start over if the row or column count has changed. We'll try that branch in the next article.

Only if the dimensions match do we get to that `==`. We're finally using [the defaulted comparison we wrote for `Cell`](./13-cells.md). We skip a cell only if its text, width, and color all match. Look farther down and you'll see an extra condition on the style reset, too. If we always appended `\x1b[0m`, those 0 bytes you were hoping for would turn into 4.

## Send just `闹` this time

Replace `main.cpp` with the following. For now we won't write the color and positioning instructions to the terminal. We'll just look at the lengths of the strings `draw` generates. That way you can match my numbers even if your terminal doesn't recognize the instructions.

```cpp
#include "base/paint.hpp"
#include <iostream>

int main() {
    tui::Canvas c(4, 1);
    tui::Renderer renderer;
    c.put(0, 0, "时钟", 36);
    auto first = renderer.draw(c);
    auto second = renderer.draw(c);
    c.put(0, 0, "闹", 36);
    auto third = renderer.draw(c);
    std::cout << first.size() << ' ' << second.size() << ' ' << third.size() << '\n';
    return second.empty() && !third.empty() ? 0 : 1;
}
```

Compile as C++23 in `~/my-tui`. The code checking whether we drew too much the second time or missed anything the third time is at the end of `main`. Don't forget the last command.

```bash
cmake -S . -B build
cmake --build build --parallel 2
ctest --test-dir build --output-on-failure
./build/tui
```

<details>
<summary>Excerpts from the first three commands. The two existing tests don't check the renderer yet</summary>

```text
[ 83%] Built target tui
```

```text
100% tests passed out of 2
```

</details>

![Running the differential rendering example: three calls to draw produce 36, 0, and 18 bytes respectively](../images/terminal/delta.png)

The first two numbers are just what we wanted. Work out the third one on its own. Why is it exactly half of 36? Positioning takes 6 bytes, cyan takes 5, `闹` takes 3, and the final reset adds 4, giving us exactly 18. That's just a coincidence. Switch to the letter `A` and you can't estimate it by taking half anymore.

::: warning Don't print third to the screen on its own
Look at where `previous_ = std::move(now)` runs. The renderer has already recorded the target picture before `draw` returns. This experiment only prints lengths, so the terminal never received `时钟` at all. To see `闹钟`, write `first`, `second`, and `third` in order. In a real program, if other output overwrites the display in between, or a frame never makes it to the terminal, you need to make the renderer forget the old picture. For example, switch to a fresh `Renderer` so the next update starts with the entire screen.
:::

## Why removing the check doesn't take us back to 36

If you think all the savings come from that `continue` in the loop, try commenting out the line in `base/paint.hpp` that compares the old and new cells. Leave the other check, the one that skips continuation cells, in place.

```cpp
// if (!full && cell == previous_->at(x, y)) continue;
```

Rebuild, run `./build/tui`, then type `echo $?`. The output is now `36 32 32` and the exit status is 1 because `second.empty()` failed. Why are we still 4 bytes short? You changed the inside of the loop, but `full` outside it hasn't changed. Neither of the last two frames clears the screen, so the missing bytes are exactly `\x1b[2J`. Restore the check, rebuild and run, and confirm you're back to `36 0 18`.

Can we say now that redrawing an unchanged picture takes no time? Open a window 88 columns wide and 26 rows high and the loop still visits 2,288 positions, and we have to store a previous canvas. If every cell changes, we'll do all those comparisons and write just as many characters as the version with comparisons disabled. Whether we spend more time comparing than we save on output is something this program, which only prints lengths, hasn't measured.

I've left you a way to change just the color, too. After the third `draw`, add `c.put(0, 0, "闹", 31);` and print `renderer.draw(c).size()` separately. The original comparison gives 18. Change it to compare only the two cells' `text` and you get 0. You can also select the text-only comparison in the demo above to see what goes wrong on screen when we save those bytes this time. In the next article we'll [look for the color instruction directly](./16-repaint.md) instead of guessing colors from lengths.

The reference project's [`base/paint.hpp`](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch03-canvas/base/paint.hpp) and [`examples/lesson14.cpp`](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch03-canvas/examples/lesson14.cpp) keep the version that compares the entire cell.
