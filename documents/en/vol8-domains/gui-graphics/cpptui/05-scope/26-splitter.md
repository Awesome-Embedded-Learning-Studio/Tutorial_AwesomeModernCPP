---
title: "26 · Where the Divider Goes When You Press Esc Mid-Drag"
chapter: 5
order: 26
description: "Drag the divider across the traces and compare pressing Esc before and after release. Shrink the window and widen it again to see why we need to remember a position that's no longer visible."
tags: [host, cpp-modern, intermediate, 实战]
difficulty: intermediate
platform: host
cpp_standard: [23]
prerequisites: ["25 · Clicking a Channel Name or the Divider"]
related: ["27 · Changing TinyScope's Colors"]
current_status:
  title: Work in progress
  detail: This early draft was written with an LLM. We’re sharing it now to get feedback.
  variant: polishing
translation:
  source: documents/vol8-domains/gui-graphics/cpptui/05-scope/26-splitter.md
  source_hash: 4732819fa4474701a909865fcb6cc0fb4dbebd24ef3fec931e5c7026b41887a4
  translated_at: '2026-12-29T06:16:34+00:00'
  engine: anthropic
  token_count: 1598
---

# 26 · Where the Divider Goes When You Press Esc Mid-Drag

Drag the divider below a little to the left to make more room for the waveforms. As the pointer moves over the channel names, watch those channels. Did any of them switch off as you dragged past?

<CppTuiScope />

Last time, when we [worked out what a click hit](./25-hit-test.md), being to the left of the line and on the right row was enough to find a switch. Now if the mouse moves from the divider into the left pane, the divider should follow. But if you press inside the left pane and drag across the line, I certainly don't want the line to start following you halfway across.

The current pointer position alone can't distinguish those two gestures. We need to know where the press started.

## Do we really need the coordinates of the press

There's only one divider. If the press hits it, we'll keep sending it motion and release events even after the pointer has wandered elsewhere. In a GUI this is called **mouse capture**. Browsers have a [pointer capture API](https://developer.mozilla.org/en-US/docs/Web/API/Element/setPointerCapture) for directing subsequent events from a pointer to a particular element. Our program can only distribute events it actually receives. It can't insist that the terminal tell it about every movement outside the window.

It looks as though a `bool dragging` would do. Except I'd like to give you a chance to change your mind. You drag a few cells to the right, decide the traces are getting cramped, and press Esc. The program has to give those columns back. If every move writes the new position to `split`, who remembers the old `split` when Esc arrives?

Let's save a copy, then. But think carefully about what to save. The **mouse column** at the moment of the press, or the previous value of `split`?

## One line on screen, two positions

Look back at `scope.hpp`. We draw the line at `divider(size)`. The waveform starts two columns to its right, and `wave` needs at least 16 columns for 16 half cycles. So the rightmost position for the line is `size.cols - 18`. We also reserve at least 9 columns on the left. Column numbers below start at 0.

Suppose you drag the line to `x = 24` in a 48-column window and release. Now shrink the window to 36 columns. The farthest right the line can go is `36 - 18 = 18`. `divider` works out where we can draw it this time. `split` still holds the 24 you chose.

Press on the divider at `x = 18`, drag two cells to the left, and press Esc to cancel. In the current window the line can only appear at 18 whether we restore 18 or 24. Widen it back to 48 columns and the difference shows up. If we saved the column where the mouse went down, the line will stay at 18 for good.

I want canceling the drag to bring back the width you originally chose. We can even dispense with `dragging` now. If `start` holds the old `split`, we're dragging. Only when it's empty do we look for a new drag to start. We use the [test for a value in `std::optional`](https://en.cppreference.com/w/cpp/utility/optional/operator_bool.html), available since C++17. Our project uses C++23.

## Hit-test once on press, calculate again on release

Back in `~/my-tui`, make a directory for the UI components we'll reuse:

```bash
mkdir -p ui
```

Create `ui/splitter.hpp` inside it. From `ui` we need to go up one directory to find the `click.hpp` we wrote last time.

```cpp
#pragma once
#include "../click.hpp"

struct DragScope : ClickScope {
    std::optional<int> start;

    bool update(const tui::Event& e, tui::Size size) {
        if (e.kind == tui::Event::resize || e.text == "\x1b") {
            if (start) split = *start;
            start.reset();
            return true;
        }
        if (size.cols >= 27 && size.rows >= 14) {
            if (e.text == "\x1b[D" || e.text == "\x1b[C") {
                split = divider(size) + (e.text == "\x1b[D" ? -1 : 1);
                split = divider(size);
            }
            if (e.kind == tui::Event::pointer) {
                auto m = e.mouse;
                if (m.action == tui::Pointer::down && m.x == divider(size) && m.y >= 1 && m.y < 13)
                    start = split;
                if (start) {
                    split = std::clamp(m.x, 9, size.cols - 18);
                    if (m.action == tui::Pointer::up) start.reset();
                    return true;
                }
            }
        }
        return ClickScope::update(e, size);
    }
};
```

Read down from `start = split`. We use `m.x == divider(size)` to find the line where it's actually drawn, and we only do that on press. The `if (start)` immediately below runs even for that first press. From then on, while the drag is active, we update the position using the x-coordinate we receive. In the example above, `start` holds 24 and `split` has already changed to 18 on the press itself.

The release report has coordinates too. Who says the final motion report landed exactly where you let go? We use [`std::clamp`](https://en.cppreference.com/w/cpp/algorithm/clamp.html) to keep this x-coordinate within bounds, write `split`, and only then clear `start`. After that there's nothing left for Esc to restore.

If a standalone Esc arrives before you let go, the first branch writes `*start` back. I also treat a resize during the drag as cancellation. That branch comes before the size check, so it still runs if the new window is only big enough for a message.

::: warning Which events does this capture cover?
`if (start)` is inside the pointer branch. During a drag even a wheel report can change the position based on its `m.x`. If you want the wheel and the drag to be independent, exclude `wheel_up` and `wheel_down` before updating the position. On the keyboard side, Up, Down, and Space can still reach `ClickScope` during capture. Esc undoes only the divider movement. It won't turn the channels you switched off back on.
:::

## Why the arrow keys ask divider twice

If a mouse is inconvenient, you can use ← and →. Imagine you've already narrowed the window to 36 columns. You see the line at 18. Press ← once and it should go to 17. Subtract one from the 24 in `split`, though, and you get 23, which still draws at 18. You'd have to press the key several times before anything moved!

That's why the first statement starts from `divider(size)`. We step from the visible position and ask `divider` again in the second statement to bring any overshoot back inside the boundary. Since you've actively chosen a new position, we update `split` too.

To use this version, replace `main.cpp` in the project root with:

```cpp
#include "ui/splitter.hpp"

int main(int argc, char** argv) {
    DragScope scope;
    return tui::run(scope, argc, argv);
}
```

```bash
cmake -S . -B build
cmake --build build --parallel 2
ctest --test-dir build --output-on-failure
```

```text
100% tests passed out of 2
```

Get a frame with `./build/tui --plain 48 14`. The line still starts at `x = 17`, the 18th column from the left.

Now run `./build/tui`. In a 48-by-14 pseudoterminal, I pressed at the 18th column from the left, dragged to the 25th, and released. Pressing Esc afterward didn't move the line. The second time, I dragged back from the 25th column to the 21st, held the button down, and pressed Esc. The line went back to the 25th column. Clicking a channel name still toggled it as usual.

![After the first release the divider has moved from column 18 to column 25, squeezing the four traces to the right](../images/terminal/split.png)

You can now try the experiment we worked through on paper. With the divider still in the 25th column, shrink the window to 36 columns. Drag, press Esc, release, and widen it back to 48. To see what happens if you save the wrong position, quit, temporarily change `start = split` to `start = m.x`, rebuild, and repeat from the beginning. Restore the original afterward.

What if a one-column line is too hard to grab? Temporarily change `m.x == divider(size)` to `m.x >= divider(size)`. Now you can grab it from the middle of a waveform. But before you've moved a finger, the line jumps to where you pressed. On the desktop, a [Qt splitter](https://doc.qt.io/qt-6/qsplitter.html#handleWidth-prop) extends the grab area a little on either side of a very narrow handle. To do that here, we could save the offset from the line at press time and subtract it while dragging to avoid the jump. Keep the `==` version for now. Next, we'll [change the colors of the channel names and traces together](./27-themes.md).

Compare with [`ui/splitter.hpp`](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch05-scope/ui/splitter.hpp) and [`examples/lesson25.cpp`](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch05-scope/examples/lesson25.cpp).
