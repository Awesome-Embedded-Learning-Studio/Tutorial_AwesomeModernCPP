---
title: "25 · Clicking a Channel Name or the Divider"
chapter: 5
order: 25
description: "Should a click in the blank space below MOSI count? Work backward from the drawing coordinates to find the hit areas, leaving one column for the divider."
tags: [host, cpp-modern, intermediate, 实战]
difficulty: intermediate
platform: host
cpp_standard: [23]
prerequisites: ["24 · Why the Channel Stays Off When the Highlight Moves Away"]
related: ["26 · Where the Divider Goes When You Press Esc Mid-Drag"]
current_status:
  title: Work in progress
  detail: This early draft was written with an LLM. We’re sharing it now to get feedback.
  variant: polishing
translation:
  source: documents/vol8-domains/gui-graphics/cpptui/05-scope/25-hit-test.md
  source_hash: 0f9911c7e01e387de204ab031cd0409e814bc62ed619f033a0952cf94cfde777
  translated_at: '2026-12-29T06:16:34+00:00'
  engine: anthropic
  token_count: 1286
---

# 25 · Clicking a Channel Name or the Divider

Find two spaces on [the logic analyzer we just drew](./24-channels.md). One is immediately to the left of the vertical line and the other immediately to its right. Pick the row labeled MOSI.

![The previous TinyScope screen: space after each channel name, a divider, then one more blank column before the trace](../images/terminal/scope.png)

Ask `Canvas::at` for the text in those two cells and you'll get `" "` both times. Now I want a click on the left space to turn off MOSI and a click on the right one to leave it alone. Where would you look for the difference between those two spaces?

## Ask the canvas or the code that drew it

When we drew MOSI, we knew exactly which row it started on and how much room it had. Once `frame` finishes, the canvas has the text, width, and color. There's no member of `Cell` to tell us who wrote there. Those two spaces might never have been written to at all.

In a GUI, **hit testing** asks which object should receive an action at a given position. On a web page you can ask the browser which element you'd hit at a point in the viewport with [`document.elementFromPoint(x, y)`](https://www.w3.org/TR/cssom-view-1/#dom-document-elementfrompoint). We don't have overlapping windows yet, so we can just work backward through the layout we used for drawing.

When we [decoded mouse reports](../04-events/21-mouse.md), `pointer` already subtracted 1 from both the column and row sent by the terminal. As in `Canvas::put`, we'll count from zero, with `(0, 0)` at the top left.

In the 48-column picture, `divider(size)` gives us 17. We draw `│` at `x = 17` and start the waveform at `x = 19`. I want you to be able to click anywhere in the left pane rather than aim at that tiny `[x]` every time. So `x = 16` still belongs to the channel name, `x = 17` is reserved for the divider, and `x = 18`, though empty, already belongs to the waveform pane.

That's the horizontal axis. What about the vertical one?

| Channel | Row where `frame` writes the name | Clickable rows in the left pane |
| --- | --- | --- |
| SCK | 1 | 1、2、3 |
| MOSI | 4 | 4、5、6 |
| MISO | 7 | 7、8、9 |
| CS | 10 | 10、11、12 |

Suppose you click `(16, 6)`. Subtract the one row occupied by the status line and you have 5. Each channel gets three rows. One complete group of three fits into 5, so you're on MOSI at index 1. Move down just one more row and `(7 - 1) / 3` gives 2. We used `1 + i * 3` to find the row when drawing. Clicking takes us in the other direction.

## Move focus on mouse-down, too

Create [`click.hpp`](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch05-scope/click.hpp) in `~/my-tui`. `Scope` already knows how to draw and how to handle Space and the arrow keys. We'll give `ClickScope` first look at each event and leave the rest to `Scope::update`.

```cpp
#pragma once
#include "scope.hpp"

struct ClickScope : Scope {
    bool update(const tui::Event& e, tui::Size size) {
        const auto& m = e.mouse;
        if (e.kind == tui::Event::pointer && m.action == tui::Pointer::down && size.cols >= 27 &&
            size.rows >= 14 && m.x < divider(size) && m.y >= 1 && m.y < 13) {
            focus = (m.y - 1) / 3;
            enabled[focus] = !enabled[focus];
            return true;
        }
        return Scope::update(e, size);
    }
};
```

There's a small decision to make. Say you navigate to SCK with the keyboard, click MOSI, then press Space. Which one should Space toggle? If I clicked the wrong channel, I'd like to press Space to turn it back on without finding MOSI again. So we change `focus` first, then toggle the channel it points to.

We also chose `Pointer::down`. The channel switches as soon as you press. Dragging across other rows won't toggle them, and releasing won't toggle the channel a second time. The trade-off is that the action takes effect before you lift your finger. When we write [a button that lets you change your mind](../06-widgets/31-capture.md), we'll revisit when an action should take effect.

::: warning Can you click a channel when the window is too small to draw it?
Shrink the window to 26 columns. `Scope::frame` draws only a request to enlarge it. But `(5, 4)` is still a valid coordinate. Without `size.cols >= 27 && size.rows >= 14`, you could click the empty space below the message, enlarge the window, and find that MOSI had mysteriously switched off. This version restricts only the mouse here. The arrow keys and Space passed on to `Scope::update` can still change the state.
:::

Look at `return true` again. The outer [input loop](../04-events/22-loop.md) uses it to decide whether to keep running. It's `dirty = true` inside that loop that requests a redraw. Even a click on an unresponsive bit of empty space might cause another frame to be drawn. The renderer compares it with the previous one, finds no difference, and writes nothing to the terminal.

## Try those two spaces with the mouse

Replace `main.cpp` with the following so `tui::run` uses `ClickScope`. This [entry point](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch05-scope/examples/lesson24.cpp) is in the reference project's `examples` directory.

```cpp
#include "click.hpp"

int main(int argc, char** argv) {
    ClickScope scope;
    return tui::run(scope, argc, argv);
}
```

Run these commands from the project root:

```bash
cmake -S . -B build
cmake --build build --parallel 2
ctest --test-dir build --output-on-failure
```

```text
100% tests passed out of 2
```

Run `./build/tui --plain 48 14`. Apart from color, the text and lines are right where they were in the opening picture. If that picture could tell us whether the space on the left was clickable, we could've spared ourselves all the tests above. Set the terminal to 48 columns and at least 14 rows and run `./build/tui`.

In my pseudoterminal replay I pressed ↓ and Space to turn off MOSI, then clicked its name area. `[ ]` turned back into `[x]`, and the count returned to `4/4`. Next I clicked twice in the column just left of the divider on SCK. Its waveform disappeared and reappeared. One column to the right, on the line itself, the switch stayed put. Same for the waveform pane farther right. You can also move down two rows from the MOSI label and try the last blank row in its group in the table.

Press Q to quit, change `<` to `<=` in `m.x < divider(size)`, rebuild, and click the vertical line again. If a channel goes off, you know just which column that extra equals sign gave to the channel. Restore `<` and rebuild afterward.

I saved that whole column for the line on purpose. Next time, when you press on the [divider and drag it to the right](./26-splitter.md), the pointer will leave the line as soon as you move. If we keep asking “Are you still on the line?” on every move, I doubt the poor thing will get to move even one step.
