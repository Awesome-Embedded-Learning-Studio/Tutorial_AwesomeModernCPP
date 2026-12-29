---
title: "39 · Is the Selected Row Still There After We Scroll Away"
chapter: 7
order: 39
description: "Five chips, just three rows in view. We'll use two notches of the scroll wheel and one press of Down to work out the visible range, convert mouse coordinates, and keep the selection in view."
tags: [host, cpp-modern, intermediate, 实战]
difficulty: intermediate
platform: host
cpp_standard: [23]
prerequisites: ["38 · Select One Chinese Character: Which Bytes Do We Replace"]
related: ["40 · Why Can't We Click Buttons Outside the Confirmation Dialog"]
current_status:
  title: Work in progress
  detail: This early draft was written with an LLM. We’re sharing it now to get feedback.
  variant: polishing
translation:
  source: documents/vol8-domains/gui-graphics/cpptui/07-board/39-scrolling.md
  source_hash: ee12fae4170a0da11218ec625c360cd33e190ddc3651347f379d283b2ce5250b
  translated_at: '2026-12-29T06:11:22+00:00'
  engine: anthropic
  token_count: 1728
---

# 39 · Is the Selected Row Still There After We Scroll Away

Suppose you have an F103C8 board and want to browse the model list to see whether TinyBoard supports the F411CE. When you're done browsing, what do you want the target chip in the configuration to be?

The F103C8, of course. I haven't changed boards.

Try it on the [form we just wrote](./38-editing.md), though. The chip field shows only `chips[chip]`. The only way to find out what other models there are is to switch through them one by one with the up and down arrows. By the time you see F411CE, that's what the form says you've picked. Today let's make room for a scrollable list three rows high. We'll keep all five models and deliberately give them two rows too few so we have somewhere to try the scroll wheel when we're done.

## Three rows in the list and none of them selected

When we first open the form, the list shows F103C8, F103RB, and F407VE in order, with a `>` in front of the first row. I put the mouse over the list and scrolled down two notches. See if you can find that `>`, then read what's written below the list.

![Scrolled to the bottom, the three rows show F407VE, F407ZG, and F411CE with no selection marker. The line below still says F103C8 is selected](../images/terminal/scroll.png)

All three rows are full. Where's the `>`? It's still with F103C8. We've just scrolled that row off the top.

In a GUI, the small area that shows the content is called a **viewport**. Our model list has five rows and the viewport is three rows high. Scrolling changes where the viewport starts looking. Let's call the index of the first visible item `top`. Our original `chip` still remembers which chip the project has selected. Even when `>` leaves the viewport, the “Selected” line below can ask `chip` directly. I'm happy to spend an extra line on it so you don't have to scroll all the way back up to check.

And `focus`? It remembers which widget gets the keyboard. When focus is in the [project name](./38-editing.md), you can move the mouse over the list, scroll a bit, and go right back to typing. As long as you haven't clicked, the keyboard still belongs to the editor. Keep where the mouse points, what you're editing, and what the project has selected separate, and it's much easier to decide which number to change this time.

## That same spot said F103C8 a moment ago

Our five items have indices 0 through 4. We draw `top`, `top + 1`, and `top + 2` together, so the last screenful can start no later than 2. Each wheel-down report increments `top` by one until it reaches 2. Going up works the same way, stopping at 0.

Now scroll to the bottom and click the first row. The canvas row number is 8, exactly as it was before scrolling. If we used `8 - 8` directly as the index, we'd be back to selecting F103C8. We have to subtract 8, the viewport's starting row on the canvas, to get row 0 within the viewport, then add the 2 in `top` to find the F407VE in front of us.

Drawing does the reverse. For an item at index `j` in the model list, as long as it's in `[top, top + 3)`, we draw it at row `8 + j - top`. Try plugging in the same item and working back again. Wherever we draw it, clicking there has to find it again. If you add a search field above the list later, remember to move both of those 8s with it.

## One press of Down and the list scrolls up

Here's a slightly odd maneuver. You haven't clicked F407VE, so the original F103C8 is still selected, and the list has focus. After scrolling to the bottom, press the down arrow once.

The arrow key should pick up from the selected item, so `chip` goes from 0 to 1 and it's F103RB's turn. But the screen shows indices 2, 3, and 4. If I change only `chip`, you won't see the new `>`. If I always put the newly selected model in the first row, the whole list has to move even when that model was sitting quite happily in the second row.

Can we scroll only when it's out of sight and stop just as soon as it comes into view? Qt's list view gives this request a very straightforward name, [EnsureVisible](https://doc.qt.io/qt-6/qabstractitemview.html#ScrollHint-enum). All our rows are the same height, so we can just work backward. To show `chip`, the first row of the viewport can't start past it and the last row has to reach it:

```text
top <= chip <= top + capacity - 1
chip - capacity + 1 <= top <= chip
```

Substitute `chip = 1` and `capacity = 3` in the second line and the values of `top` that satisfy the visibility requirement run from −1 to 1. The old value 2 is too large. Moving back to the nearest allowed value, 1, is enough. So you pressed Down, but the viewport went up from 2 to 1. Press Down again and you select F407VE. It's already in the viewport, so this time the list can stay put.

## Putting those three rows back into TinyBoard

Create `list_form.hpp` in `~/my-tui`. We worked out two ranges above. See if you can tell which pair of limits each of the two calls to [`std::clamp`, introduced in C++17](https://en.cppreference.com/w/cpp/algorithm/clamp.html), uses. The project still uses C++23.

```cpp
#pragma once
#include "edit_form.hpp"

struct ListForm : EditForm {
    static constexpr int capacity = 3;
    int top = 0;

    bool update(const tui::Event& e, tui::Size s) {
        using namespace tui;
        auto m = e.mouse;
        if (fits(s) && e.kind == Event::pointer && Rect{2, 8, 14, capacity}.contains(m.x, m.y)) {
            int step = (m.action == Pointer::wheel_down) - (m.action == Pointer::wheel_up);
            if (step != 0) {
                top = std::clamp(top + step, 0, int(chips.size()) - capacity);
                return true;
            }
            if (m.action == Pointer::down) {
                focus = device;
                chip = top + m.y - 8;
                return true;
            }
        }
        bool keep = EditForm::update(e, s);
        if (focus == device && (e.text == "\x1b[A" || e.text == "\x1b[B")) {
            top = std::clamp(top, chip - capacity + 1, chip);
        }
        return keep;
    }
    tui::Canvas frame(tui::Size s) const {
        auto c = EditForm::frame(s);
        if (!fits(s)) return c;
        for (int i = 0; i < capacity; ++i) {
            auto label = (chip == top + i ? "> " : "  ") + chips[top + i];
            c.put(2, 8 + i, label, focus == device && chip == top + i ? 7 : 0);
        }
        c.put(2, 12, "已选 " + chips[chip]);
        return c;
    }
};
```

`Rect{2, 8, 14, capacity}` gives the list a hit area wider than the model names themselves. Click the blank space to the right of the text and you can still select that row. The wheel changes only `top`. A press changes focus and selection together. The arrow key handling is already in `Form`, so we have to wait for `EditForm::update` to return with the new `chip` before calculating the second range. Try swapping those two statements and the list will be one event late remembering to show you the new selection.

There was a −1 in that range. Can `top` go negative? It starts at 0 and the wheel only lets it move between 0 and 2. If an arrow key decreases it, the lowest it will go is `chip`, which is at least 0. If the key increases it, the highest it will go is `chip - 2`, which for these five models is at most 2. A valid starting position stays valid after this step.

::: warning Tempted to shrink the model list to two items? Don't run it just yet
This code assumes at least three items. With just two left, the wheel code would compute an upper bound of −1, smaller than the lower bound of 0. That doesn't meet the requirements of `std::clamp`, and drawing would still try to read the third item. For a filterable list, when it's nonempty we'd use the smaller of the capacity and the item count as the number of visible rows and shrink the hit area accordingly. An empty list needs separate drawing code because we don't even have a `chips[chip]` then.
:::

Replace `main.cpp` with these lines and keep the existing build configuration.

```cpp
#include "list_form.hpp"

int main(int argc, char** argv) {
    ListForm form;
    return tui::run(form, argc, argv);
}
```

```bash
cmake -S . -B build
cmake --build build --parallel 2
./build/tui --plain 68 24
./build/tui
```

You can still see `> F103C8` on the left of the plain text output. In interactive mode, put the mouse over the models, scroll down to the position in the opening screenshot, then press Down once. Here's a side-by-side comparison of two sequences replayed in a Linux pseudoterminal, each starting fresh from the initial state:

| Action | Models visible from top to bottom | “Selected” line |
| --- | --- | --- |
| Scroll down two notches | F407VE, F407ZG, F411CE | F103C8 |
| Then press ↓ | F103RB, F407VE, F407ZG | F103RB |
| Restart, scroll down two notches, click the first row | F407VE, F407ZG, F411CE | F407VE |
| Then press ↓ | F407VE, F407ZG, F411CE | F407ZG |

Tab again to move focus to USART. You can still see `>` in the list, but reverse video follows focus to the right column. To isolate the effect of following the keyboard selection, temporarily remove the last line that constrains `top`, rebuild, and repeat the first two steps in the table. Once “Selected” reads F103RB but you can't find it on screen, restore that line. Leave the range check in the wheel branch in place.

Interestingly, in the project we've been writing ourselves all along, the only tests we've registered with CTest so far are `status.line` and `text.width`. Here's the summary from that run:

```console
$ ctest --test-dir build --output-on-failure
100% tests passed out of 2
```

Even if you deliberately remove the code that follows the keyboard selection, those two tests for the status line and text width never ask the list for `top` once. The reference project in the repository also has preview and keyboard tests, so the count will differ. When we write [input replay tests](../09-integration/53-replay.md) later, those two key presses in the table will come in handy.

Next we'll have the Preview button at the bottom bring up a [confirmation dialog](./40-modal.md). A moment ago you could scroll the list while editing the name. When you're confirming the configuration, if the mouse is still over the list, can you scroll it?

Compare with the source: [three-row viewport](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch07-board/list_form.hpp), [program entry point](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch07-board/examples/lesson37.cpp).
