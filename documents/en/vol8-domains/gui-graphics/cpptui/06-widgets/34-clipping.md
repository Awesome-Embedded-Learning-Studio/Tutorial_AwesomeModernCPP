---
title: "34 · Drawing Text Within Its Own Area"
chapter: 6
order: 34
description: "We'll put an eight-column label in a 24-column button. A click on empty space can still add ten, but where do we stop drawing when there's only room for half a Chinese character?"
tags: [host, cpp-modern, intermediate, 实战]
difficulty: intermediate
platform: host
cpp_standard: [23]
prerequisites: ["33 · One More Button: How Do We Divide the Remaining Width"]
related: ["35 · Drawing Two Lights in One Character, One Above the Other"]
current_status:
  title: Work in progress
  detail: This early draft was written with an LLM. We’re sharing it now to get feedback.
  variant: polishing
translation:
  source: documents/vol8-domains/gui-graphics/cpptui/06-widgets/34-clipping.md
  source_hash: b428f0cdc77667025fe18e1b000ab1638587f03f72109157ac6d91c073c353e5
  translated_at: '2026-12-29T06:08:19+00:00'
  engine: anthropic
  token_count: 1560
---

# 34 · Drawing Text Within Its Own Area

In the [three sections we laid out last time](./33-flex.md), you clicked that big patch of empty space to the right of “Add ten.” You missed the text entirely, yet the count went up by ten. Once we move “Add ten” to the center, we'll have some empty space on the left too. Think the cells where “Add ten” used to be will still work?

If you've ever laid out buttons on a desktop, you probably wouldn't hesitate. A button has a background with the text printed right in the center. Whether you click beside the text or near the border, you've clicked the button. Our terminal program draws only `[ 加十 ]`, but the area the mouse recognizes is much wider than those few characters. Today we'll move the text to the center and use the mouse to feel out just how big the button is.

## Give me an area and I'll write inside it

Open the window to 52 columns. Layout gives “Add ten” the rectangle `{14, 3, 24, 1}` in zero-based coordinates. The two square brackets and two spaces take up 4 columns. The label `加十` takes another 4 according to our [column width table](../02-text/09-width.md). That's 8 columns in all, with `(24 - 8) / 2 = 8` blank columns on either side, so the opening bracket should go at `x = 22`.

But I don't want the button to have to work out that 14 itself. If we move the row of buttons to the bottom-right corner of the window someday, are we supposed to go back to the text drawing code and redo all the coordinates? Let's take the top-left corner of the rectangle as our origin. Then all we have to say inside it is “row 0, leave 8 columns free on the left.” Positions measured from our own origin like this are **local coordinates**.

Create `ui/painter.hpp` in `~/my-tui` and have `Painter` take the canvas and the rectangle assigned by layout. For now we need just one drawing operation: center a single line of text.

```cpp
#pragma once
#include "buttons.hpp"

namespace tui {
struct Painter {
    Canvas& canvas;
    Rect area;
    void centered(int line, std::string_view text, int ink = 0) {
        if (line < 0 || line >= area.h || area.w <= 0) return;
        auto used = width(text);
        int pad = used < static_cast<std::size_t>(area.w) ? (area.w - int(used)) / 2 : 0;
        canvas.put(area.x + pad, area.y + line, text, ink, area.w - pad);
    }
};
}  // namespace tui
```

Plug in the numbers from above and `area.x + pad` is exactly 22, while `area.y + line` is 3. What if you ask it to write on row 1? This button has only one row, and we count from 0. The opening check makes it return immediately, leaving whatever was on the canvas untouched.

Take another look at the last argument to `put`. If the button got 24 columns, why are we passing only `area.w - pad`, or 16 columns? Because we've already moved 8 columns to the right before starting to write. From 22 to 37 inclusive, we have exactly 16 columns left. After writing the 8-column label, we still have 8 blank columns on the right. If the total number of blank columns is odd, we leave the extra one on the right.

## One column left: do we write half of `十`

Shrink that rectangle to 5 columns. The opening bracket and the space after it take two columns, `加` takes two more, and we're down to one. The way `Canvas::put` works, it fetches the next character, `十`, sees that it needs two columns, and stops right there. It doesn't draw the trailing space or closing bracket either. What about the centering calculation up front? If the text won't fit, we set `pad` to 0 to show you as much of the beginning as possible.

In a GUI, restricting the area we can draw in is called **clipping**. For example, [Qt's QPainter](https://doc.qt.io/qt-6/qpainter.html#clipping) lets you set a clipping rectangle or even outline the allowed area with a path. For now we just check the row number and tell the text how many columns it can still use. Terminal characters occupy cells, so if there's too little room left for a wide character, we leave the whole character out. If we want to nest another widget inside the button, we'll also need to intersect the area it wants to draw in with the area the parent allows. Looking at the child's own width alone won't do.

::: warning Watch out for wide characters already on the edge of the rectangle
We've limited the new text we write. But if you place the left edge of the rectangle over the second cell of an existing Chinese character, `erase` in the [canvas](../03-canvas/13-cells.md) clears both cells of the old character, affecting the first cell outside the left edge too. For now, each button draws inside its own rectangle from the start, with a column separating neighbors. That's why we don't have to clean up half of a neighbor's old character.
:::

## Where did that extra opening bracket on the left come from

Create `centered_counter.hpp` in the project root. We'll borrow `FlexCounter::frame` to draw the count, buttons, and key hints, then redraw the button row.

```cpp
#pragma once
#include "flex_counter.hpp"
#include "ui/painter.hpp"

struct CenteredCounter : FlexCounter {
    tui::Canvas frame(tui::Size s) {
        auto c = FlexCounter::frame(s);
        for (auto& b : row.children) {
            auto r = b->box;
            c.put(r.x, r.y, std::string(r.w, ' '));
            tui::Painter{c, r}.centered(0, "[ " + b->label + " ]", b->pressed ? 7 : 0);
        }
        return c;
    }
};
```

Try commenting out the `c.put` that writes spaces for a moment. The old “Add ten” started at `x = 14` and ended at 21. Now we start at 22, missing even the old closing bracket, so we end up with two “Add ten” labels side by side in this section. The buttons on either side moved just two cells to the right, leaving the original opening bracket and a space behind. This has nothing to do with whether the terminal cleared the screen. We've already drawn twice on the same canvas.

Having the old version draw everything, clearing it, then drawing again is a bit roundabout. If we add left and right alignment for the labels later, I'll go back and factor the button drawing lines out of `Counter::frame` so the caller can pick a drawing method once. For now, keeping both versions gives us a handy comparison.

Replace `main.cpp` with:

```cpp
#include "centered_counter.hpp"

int main(int argc, char** argv) {
    CenteredCounter counter;
    return tui::run(counter, argc, argv);
}
```

Keep the line that erases the old text, then run the following in `~/my-tui`:

```bash
cmake -S . -B build
cmake --build build --parallel 2
./build/tui --plain 52 8
```

Compare this with [the display when the text was still flush left](./33-flex.md). All three labels have moved to the right. Did the clickable areas move too?

## Click column 16 and column 23 lights up

Now set the interactive terminal to 52 columns by 8 rows too and run `./build/tui`. Count from 1 this time. In the pseudoterminal I pressed at row 4, column 16, which is `(15, 3)` in the program. Look at the screenshot below. There isn't so much as a punctuation mark there.

![Pressing in the blank space to the left of Add ten leaves the focus arrow at the left edge of the area and reverses only the centered Add ten label](../images/terminal/centered.png)

Yet when I press, it's `[ 加十 ]` in columns 23 through 30 from the left that switches to reverse video. When I release, the count becomes 10. The mouse still checks `box`, so all 24 columns belong to the button. `Painter` passed the reverse video style number only for the text. The blank space on either side didn't change color, and even `▼` still points at the button's left edge. If that click felt a little uncertain, try changing the background of the whole button so people can see just how wide a target they have.

Press `z` to reset, then try Tab and Enter. Press Q to quit and run `ctest --test-dir build --output-on-failure`. The two existing tests for the status line and text width still pass. For today's clipping, we can compare two widths:

```bash
./build/tui --plain 20 8
./build/tui --plain 24 8
```

With 20 columns, after margins and gaps, the three buttons get 4, 8, and 4 columns. At 24 columns they get 5, 10, and 5. Each outer button got an extra column. Can you see one more Chinese character? Now temporarily give the middle button a name wider than 10 columns, rebuild, and see whether it crowds out “Reset” on the right. Change the name back when you're done.

We couldn't draw half of that Chinese character. But what if I actually want to light up only half a cell? As it happens, there are [characters specifically for drawing half a cell](./35-half-block.md).

::: details Compare with the reference project
[Drawing in local coordinates](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch06-widgets/ui/painter.hpp), [counter with centered labels](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch06-widgets/centered_counter.hpp), [program entry point](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch06-widgets/examples/lesson32.cpp).
:::
