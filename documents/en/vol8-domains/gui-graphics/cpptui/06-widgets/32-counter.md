---
title: "32 · Using TinyCounter with Tab and Enter"
chapter: 6
order: 32
description: "After we press the mouse and move away, who gets the next Enter? We'll put the buttons in keyboard focus order, then use a third button to tell Tab from Shift+Tab."
tags: [host, cpp-modern, intermediate, 实战]
difficulty: intermediate
platform: host
cpp_standard: [23]
prerequisites: ["31 · Press Add one, Release over Reset"]
related: ["33 · One More Button: How Do We Divide the Remaining Width"]
current_status:
  title: Work in progress
  detail: This early draft was written with an LLM. We’re sharing it now to get feedback.
  variant: polishing
translation:
  source: documents/vol8-domains/gui-graphics/cpptui/06-widgets/32-counter.md
  source_hash: d29abd4ee6d6c9d499c78d1fbf1590536491df601caf055d972dc731e94147bc
  translated_at: '2026-12-29T06:05:22+00:00'
  engine: anthropic
  token_count: 1372
---

# 32 · Using TinyCounter with Tab and Enter

Last time you [pressed Add one and released over Reset](./31-capture.md), neither button fired. I'd like to extend that experiment by one more action. Leave the mouse right where it is over “Reset” and hit Enter with your other hand.

Should the count go up by one or go back to zero?

The old program does nothing, of course. We haven't even wired up Enter yet. Click “Simulate Tab” below to move the little arrow to “Reset.” Now drag from “Add one” to “Reset,” release, and click “Simulate Enter.”

<CppTuiCapture inspect />

The count went up by one. Try again, but stop halfway through the drag and look at the widget tree below. `pressed` has already gone `false`, and “Add one” still has capture. Let go and capture is gone too, but the focus marker beside it stays put. I'd like the keyboard to keep working with the button you **pressed**, so we still need somewhere to send Enter.

## Mark the destination for the next Enter

You've seen `>` in [TinyScope](../05-scope/24-channels.md). Move the highlight to MOSI and the space bar controls MOSI. Let's replace that marker with a `▼`. Whichever button it points to, Enter calls that button's `action()`.

How about adding a `bool focused` to each `Button`, right beside `pressed`?

That would make drawing easy enough. But to move focus from “Add one” to “Reset,” I'd have to set the latter to `true` and remember to set the former to `false`. What if both light up? Where does Enter go then? Only one button in this row can have keyboard focus at a time, so I'll keep a single index, `focus`, for the whole counter, just as we did for the channel list.

We also need to agree on how to get from one button to the next. Let's have Tab go forward through `row.children` in order and Shift+Tab go backward. We're borrowing from [this discussion of focus order in keyboard interface design](https://www.w3.org/WAI/ARIA/apg/practices/keyboard-interface/). For now the whole program has just one row of buttons, so we wrap around at either end. If we later put an input field beside it and Tab still goes round and round this row forever, keyboard users will have no way out.

Create `tiny_counter.hpp` in `~/my-tui`. Keep `click_counter.hpp` and `ui/press.hpp` from last time.

```cpp
#pragma once
#include "click_counter.hpp"

struct TinyCounter : ClickCounter {
    std::size_t focus = 0;

    bool update(const tui::Event& e, tui::Size s) {
        auto n = row.children.size();
        if (e.text == "\t") focus = (focus + 1) % n;
        if (e.text == "\x1b[Z") focus = (focus + n - 1) % n;
        if (e.text == "\r") row.children[focus]->action();
        if (e.kind == tui::Event::pointer && e.mouse.action == tui::Pointer::down) {
            for (std::size_t i = 0; i < n; ++i) {
                if (row.children[i]->box.contains(e.mouse.x, e.mouse.y)) focus = i;
            }
        }
        return ClickCounter::update(e, s);
    }
    tui::Canvas frame(tui::Size s) const {
        auto c = Counter::frame(s);
        auto r = row.children[focus]->box;
        c.put(r.x, r.y - 1, "▼", 36, r.w);
        c.put(1, 6, "Tab 选择   Enter 确认");
        return c;
    }
};
```

Here we recognize keys by the byte strings the [decoder](../04-events/20-decoder.md) hands us. `"\t"` is Tab, `"\x1b[Z"` is Shift+Tab with this terminal setup, and `"\r"` is Enter. For the line that goes backward, try substituting 0 for `focus` in particular. `(0 + n - 1) % n` lands exactly on the last button.

On a mouse press, the program tries each button's rectangle and moves `focus` to the one it hits. It hasn't run the action yet. Look a little further down. Why do we still have to pass the press along unchanged to `ClickCounter::update`? Because `Press`, which we wrote last time to remember which button is waiting for a release, needs to see the press too. Put a `return true` right after changing `focus` and the arrow will move all right, but the press and release will no longer pair up.

For now the two buttons don't overlap, so both searches find the same button. If we stacked them, `Press` would stop at the first match, but the loop above would keep going and leave us with the index of the last match. At that point we'd be better off doing a single hit test and giving the same result to both focus and capture. We'd need to take the drawing order into account too.

::: warning Should an empty row have focus
This code assumes there's always a button in `row.children` and `focus` is always valid. If you plan to remove buttons dynamically, avoiding a remainder operation with `n` equal to 0 is only part of the job. Enter still accesses `children[focus]` and drawing the arrow still needs `box`. When the last button goes, we can represent “no current focus” explicitly and assign focus again when a button becomes available.
:::

## The count stayed put, but focus moved

Switch the entry point in `main.cpp` to `TinyCounter`:

```cpp
#include "tiny_counter.hpp"

int main(int argc, char** argv) {
    TinyCounter counter;
    return tui::run(counter, argc, argv);
}
```

From the project root, grab a frame of the initial display:

```bash
cmake -S . -B build
cmake --build build --parallel 2
./build/tui --plain 52 8
```

Initially `▼` sits above “Add one.” It uses the column of the button's top-left corner and moves up one row, neatly borrowing the blank line between the count and the buttons.

Run `./build/tui`. To see clearly whether the mouse changes focus, let's put focus on the other side first. Press Tab to move `▼` to “Reset,” then tap `a` a few times. The count climbs, but the arrow is still over “Reset.” That's because `a` calls the “Add one” action directly, bypassing the lines that move focus.

![After Tab and three presses of a, the terminal shows a count of 3 with the cyan focus arrow still above Reset](../images/terminal/focus.png)

Now try the gesture from the start. Press “Add one” and `▼` moves over to it. Hold and drag to the right. “Add one” loses its reverse video but keeps the arrow. Release over “Reset” and the number stays put. Finally, hit Enter and the count goes up by one. Only when you press Tab and Enter again does Reset get its turn.

Press Q to return to the command line. You can rerun the status line and text width tests with `ctest --test-dir build --output-on-failure`. Both pass, but there's something else you'll have to try separately.

## What if Shift+Tab goes forward too

Start on “Add one,” take one step forward, and you're on “Reset.” Restart, take one step backward from “Add one,” and you wrap around to the end, which is still “Reset.” Well, I could have written exactly the same code for both directions and you'd never spot it, no matter how many times you tried this.

Let's temporarily insert a line after `TinyCounter counter;` in `main.cpp` to put a button that does nothing at the end of the row:

```cpp
counter.row.add({23, 3, 10, 1}, "试试", [] {});
```

Rebuild, set the terminal to 52 columns, and run it. From “Add one,” Shift+Tab should now take you to `试试` (“Try it”). Tab should bring you back to “Add one,” and only the next Tab should take you to “Reset.” If Shift+Tab does nothing at all, check whether the sequence your terminal sends is the `"\x1b[Z"` we recognize here.

You can keep the third button. Next time, when we [turn it into “Add ten”](./33-flex.md), we'll move the code that adds buttons out of `main.cpp` and into the counter, then insert the button in the middle. Think about our old trick of calling the action at index 1 when you press `z`. Will that still reset the count?

Compare with the source: [`tiny_counter.hpp`](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch06-widgets/tiny_counter.hpp), [`examples/lesson30.cpp`](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch06-widgets/examples/lesson30.cpp).
