---
title: "41 · Who Handles Esc When We Move or Resize a Window"
chapter: 7
order: 41
description: "Try Esc while dragging the History window. We'll work out its position and size from a single press, then see what a release, an undo, and a terminal resize each leave behind."
tags: [host, cpp-modern, intermediate, 实战]
difficulty: intermediate
platform: host
cpp_standard: [23]
prerequisites: ["40 · Why Can't We Click Buttons Outside the Confirmation Dialog"]
related: ["42 · The Progress Bar Is Still Moving, but the Project Name Has Changed"]
current_status:
  title: Work in progress
  detail: This early draft was written with an LLM. We’re sharing it now to get feedback.
  variant: polishing
translation:
  source: documents/vol8-domains/gui-graphics/cpptui/07-board/41-drag-window.md
  source_hash: 5f13d7a831a6199ba5f420e4461c846df89c42b56dc46ee8125cba9c8482b607
  translated_at: '2026-12-29T06:13:41+00:00'
  engine: anthropic
  token_count: 1719
---

# 41 · Who Handles Esc When We Move or Resize a Window

Could you move the “View history” window a little toward the bottom left for me so we can see what's underneath? Just grab the title bar and move it out of the way. Don't let go yet. Press Esc once.

<CppTuiWindows scene="drag" />

Now release the mouse and press Esc a second time. If you don't have a mouse handy, you can also use “Move” and the direction buttons below the demo to move a few steps, then click “Esc.”

The first time, the window went back. Only the second time did it close.

Try that in [last time's program](./40-modal.md) and it closes on the very first press. Back then, all the program knew was that you had History open. Now it also needs to know that you've started doing something to that window and haven't finished yet.

## Grab a character in the middle of the title and the window shouldn't jump

Put the top-left corner of the window at `(18, 5)`. If the pointer is at `(30, 5)` when you press, you've grabbed a spot 12 columns in from the left. Next the pointer moves to `(34, 7)`. The first time I show you this calculation, you might wonder what's to calculate. Four columns right and two rows down, so of course the top-left corner goes to `(22, 7)`.

But what if we used the mouse coordinates directly as the window coordinates? Press in column 30 and the left edge immediately shoots from column 18 to column 30. The mouse hasn't moved a cell and the window has already traveled 12 columns. If we save both the pointer and window positions on press, we don't have to guess which character in the title you grabbed.

In `~/my-tui`, create `windows.hpp` next to `dialogs.hpp`. `before` saves the entire rectangle at the instant of the press, and `x` and `y` save the pointer position at that same instant. We keep the whole rectangle because the `+` in the bottom-right corner needs it too.

```cpp
#pragma once
#include "dialogs.hpp"

struct Windows : Dialogs {
    struct Drag {
        tui::Rect before;
        int x, y;
        bool resize;
    };
    std::optional<Drag> drag;
```

We're using the same approach as for the slider. [Since C++17 we can test a `std::optional` directly for a value](https://en.cppreference.com/w/cpp/utility/optional/operator_bool.html). In our C++23 project, an empty `drag` means no drag is in progress. Only when it holds a value do we check `resize` to see whether we're moving the window or changing its size.

## Who still gets mouse events once we leave the title bar

You pressed in row 5 and the very next mouse report is already in row 7. At this point the original title is still in row 5. If we required the pointer to hit the title on every move, we'd never get out of that row.

So we need to check what you grabbed only on the initial press. After that, we give the drag already in progress first crack at moves and the release. This is the very same problem as [pointer capture for buttons](../06-widgets/31-capture.md). The little window on the web page actually uses the browser's [setPointerCapture](https://developer.mozilla.org/en-US/docs/Web/API/Element/setPointerCapture) so the original element keeps receiving events after the pointer leaves the title. The terminal program handles a different leg of the journey. Once it gets the coordinates, it decides for itself which widget to send them to.

Add the following `update`. I've put undo before mouse handling. In a moment, try tracing the two early returns.

```cpp
    bool update(const tui::Event& e, tui::Size s) {
        using namespace tui;
        accepted = false;
        if (e.kind == Event::resize) {
            window = {18, 5, 36, 8};
            drag.reset();
        }
        if (drag && e.text == "\x1b") {
            window = drag->before;
            drag.reset();
            return true;
        }
        if (layer == history && e.kind == Event::pointer && fits(s)) {
            auto p = e.mouse;
            auto [x, y, w, h] = window;
            if (p.action == Pointer::down && window.contains(p.x, p.y)) {
                bool corner = p.x == x + w - 1 && p.y == y + h - 1;
                if (corner || p.y == y) drag = Drag{window, p.x, p.y, corner};
            }
            if (drag) {
                auto b = drag->before;
                int dx = p.x - drag->x, dy = p.y - drag->y;
                if (drag->resize) {
                    window.w = std::clamp(b.w + dx, 24, s.cols - b.x);
                    window.h = std::clamp(b.h + dy, 6, s.rows - b.y);
                } else {
                    window.x = std::clamp(b.x + dx, 0, s.cols - b.w);
                    window.y = std::clamp(b.y + dy, 0, s.rows - b.h);
                }
                if (p.action == Pointer::up) drag.reset();
                return true;
            }
        }
        return Dialogs::update(e, s);
    }
};
```

There's a handy little detail here. We can enter `if (drag)` immediately after the press. At that point `dx` and `dy` both work out to 0, so naturally the window doesn't jump. At the other end, the release event carries a position too. We do one last calculation with it before clearing `drag`. Even if we miss a few move reports along the way, as long as the starting point and the coordinates in this report are the same, we get the same rectangle.

## Reach the right edge, then move back one cell

We're still in a terminal 68 columns wide by 24 rows high, with a window 36 columns wide by 8 rows high. Moving the window leaves its dimensions unchanged, so the furthest its top-left corner can go is `(32, 16)`. One more column and we'd have a column out of reach on the right. Drag the title bar all the way to the right and you can keep moving the pointer even after the window stops.

Now move back just one column. Does the window come back with you?

If the x-coordinate calculated from the starting point has reached 35, [`std::clamp`](https://en.cppreference.com/w/cpp/algorithm/clamp.html) holds the window at 32. Move back one column and the calculation still gives 34, so of course the window stays at 32. Only once you've backtracked through the extra columns does it follow you again. That's a consequence of calculating from where we first grabbed it. Another approach is to add only the pointer's displacement since the previous event each time, discarding any excess at the edge. Then moving back a single column moves the window right away. The price is that the pointer's position relative to the window changes. Either works. I want to be able to drag the window back by the same character I grabbed, so I've picked the first approach.

Resizing takes a different calculation. The cell with the `+` at the bottom right is at `(18 + 36 - 1, 5 + 8 - 1)`, or `(53, 12)`. Don't forget those two subtractions by one. Press here and the top-left corner stays put. We can stretch the width from 24 columns to `68 - 18 = 50` and the height from 6 rows to `24 - 5 = 19`. Move the window to the top left before pulling and the maximum size changes.

There's a `+` at the bottom right of the confirmation dialog too. Can we drag it? Look at the `layer == history` check around the outside. This version draws the same corner marker on both windows, but only History actually supports dragging. I'd remove the `+` from the confirmation dialog so people don't click it in vain. For now, I'll leave it for comparison.

## After a release, Esc shouldn't move the window back

We can keep `Dialogs::frame` as it is. It reads `window` every time it draws the window. Replace `main.cpp` with these lines:

```cpp
#include "windows.hpp"

int main(int argc, char** argv) {
    Windows form;
    return tui::run(form, argc, argv);
}
```

```bash
cmake -S . -B build
cmake --build build --parallel 2
./build/tui --plain 68 24
./build/tui
```

You can still find `已选 F103C8` (F103C8 selected) and `[预览]        [记录]` (Preview and History) in the first plain text frame. There's no window open yet, so asking that frame to check dragging is a bit much. In interactive mode, click “History” and repeat the opening gesture. Press Esc mid-drag and `Windows::update` writes `before` back, clears `drag`, and returns right there. The next Esc can't take that route, so it reaches `Dialogs::update` to close the window. Tab during a drag still goes through to the form underneath. Capturing the pointer doesn't mean taking all the keyboard events with it.

Open History again. Following the calculation above, I pressed at `(30, 5)`, dragged to `(34, 7)`, and released. Look at the words “View history.” They're now exactly level with “Target chip,” but the start of the title hasn't jumped under the pointer.

![The History window has moved four columns right and two rows down. Its title starts at coordinates 22, 7, and the resize marker remains at the bottom right](../images/terminal/window.png)

This time we've already released, so one Esc closes the window. Reopen it and it's still where you let go. If you open Preview now, you'll find the confirmation dialog has moved over too. Both windows share the same `window`. For each to remember its own position, we'd have to keep a rectangle for each one.

::: warning Don't check whether a drag ended by watching whether the window follows the mouse after release
Temporarily comment out the `Pointer::up` line that clears `drag` and rebuild. The project uses a mouse mode that reports movement while a button is held down. After release the terminal may not send ordinary move messages at all. Try pressing Esc after releasing. If the window goes back to its old position and stays open, the program still thinks you're dragging. Restore the line and try again. The first Esc after release should close the window.
:::

There's another way to end a drag. Shrink the terminal itself a little. `Event::resize` makes `Windows` restore the rectangle to `(18, 5)`, 36 columns by 8 rows, before passing the event to `Dialogs` to close the window. This saves us the trouble of repositioning the window, but it also forgets that spot you so carefully picked. To keep it, we'd have to recalculate the available range for the new dimensions.

We can move the window out of the way now, but I hope you're fond of the words “No history yet.” No matter how many times you confirm, they refuse to budge. Next, let's [change the project name immediately after confirming](./42-snapshot.md) and see which name ought to go in there.

Compare with the source: [dragging windows and undoing a drag](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch07-board/windows.hpp), [program entry point](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch07-board/examples/lesson39.cpp).
