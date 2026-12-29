---
title: "33 · One More Button: How Do We Divide the Remaining Width"
chapter: 6
order: 33
description: "We'll insert Add ten in the middle of the row. At 52 columns everything fits, at 53 we're a cell short, and what about 54? We'll use the same rectangles for drawing and mouse hit testing."
tags: [host, cpp-modern, intermediate, 实战]
difficulty: intermediate
platform: host
cpp_standard: [23]
prerequisites: ["32 · Using TinyCounter with Tab and Enter"]
related: ["34 · Drawing Text Within Its Own Area"]
current_status:
  title: Work in progress
  detail: This early draft was written with an LLM. We’re sharing it now to get feedback.
  variant: polishing
translation:
  source: documents/vol8-domains/gui-graphics/cpptui/06-widgets/33-flex.md
  source_hash: 87c36149f224c6f76121d40a86edfc1f77353fa45e98aadc66eb13eb8f750339
  translated_at: '2026-12-29T06:08:19+00:00'
  engine: anthropic
  token_count: 1704
---

# 33 · One More Button: How Do We Divide the Remaining Width

Let's keep the [third button we used to test Tab direction last time](./32-counter.md). This time it gets a real job. One press adds ten, and it goes right between “Add one” and “Reset.”

I have a slightly unreasonable request. The label `加十` for “Add ten” is only two characters long, but I want the button to take up two shares of the space, with one share each for the buttons on either side. If I decide one day that I don't like the look of it, I'd like to change just those numbers. Please don't make me get out a ruler again to measure which column “Reset” should go in.

Set the window below to 52 columns. Leave one column free on each side and one between each pair of buttons. That takes away 4 columns in all. Divide the remaining 48 in the ratio 1, 2, 1 and we get exactly 12, 24, 12. Both algorithms draw the same thing.

Now add one column to the window.

<CppTuiLayout />

## Who gets that cell

If I ask “Add one” alone how much it gets, it'll tell me a quarter of 49, or 12 cells. The middle button? Half, or 24 cells. The one on the right gets 12 too. Each of the three did the math correctly, yet the total is still 48. Nobody got the column we just added.

Why not give it to the last button? We certainly could. But turn the width up to 54 columns and this time the middle button can claim another column on its own. I'd like to try something else so we don't have to write a separate bit of code to hunt for leftover cells.

Set the four blank columns aside for a moment and line up the 49 cells end to end. Counting from the left, I make the first cut a quarter of the way along, at 12. The second cut goes three quarters of the way along, at 36. The last is at 49, of course. How wide is the middle button now? It starts at 12 and ends at 36, including the left edge and leaving the right edge to its neighbor. That gives us `36 - 12 = 24`. The last button gets `49 - 36 = 13`.

We round the **positions of the boundaries**. Each internal boundary is the endpoint for the button on its left and the starting point for the one on its right. When we add up the widths, the plus and minus cancel out. As long as we start at 0 and use up all the shares at the end, the three widths add up to exactly the available width.

So far you might get the impression that I've been giving every leftover cell to “Reset.” Try going from 55 columns to 56. Who got the extra cell this time?

## If the container does the math, what does the button need to know

In GUI work, the code that assigns positions and sizes to widgets is often called a **layout manager**. Here the container for the row of buttons decides how much space each one gets. A button gets a rectangle. It needn't ask how big the window is or how many shares its neighbor got.

Create `layout.hpp` in `~/my-tui/ui/`. For now we'll handle just this one row with exactly three children.

```cpp
#pragma once
#include "buttons.hpp"

namespace tui {
inline void layout(Row& row, int columns) {
    constexpr int weights[] = {1, 2, 1};
    const int available = std::max(0, columns - 4);
    int used = 0, x = 1;
    for (int i = 0; i < 3; ++i) {
        int width = available * (used + weights[i]) / 4 - available * used / 4;
        row.children.at(i)->box = {x, 3, width, 1};
        used += weights[i];
        x += width + 1;
    }
}
}  // namespace tui
```

There are two 4s in the code that just happen to look alike. The 4 in `columns - 4` accounts for two margins and two gaps. The 4 in the division is the total number of shares. If you change the middle weight to 3 as in the demo above, remember to change both denominators to 5 and leave the margins alone. `used` keeps track of how many shares we've already assigned to the left of the current button. `x` is where the button actually starts on the canvas once we put the blank columns back in.

::: warning Having a place doesn't mean the text will fit
We haven't required a minimum width for the buttons. Make the window very narrow and some rectangles won't hold a single Chinese character. They may even be zero columns wide. The weights in this example just divide up the available space. Don't take this as the algorithm for every GUI layout. Qt's layout system, for example, also takes account of widgets' size hints, minimum and maximum sizes, and size policies. <RefLink :id="1" preview="The Qt documentation lists the size constraints to consider when allocating space under Adding Widgets to a Layout." />
:::

## Why did pressing z add ten

Go back to `Counter` and look up the original reset code. `z` calls `row.children[1]->action()`. I asked you to put “Add ten” between the two buttons. Now look who's at index 1.

See why we'd want to keep arranging buttons separate from handling commands? Every time someone rearranges the buttons, we have to revisit every place that uses an index as a name for a function. If I were maintaining this long term, I'd have the reset shortcut and the button call the same reset function. To keep the earlier versions runnable, we'll leave the base class alone this time and handle `z` in `FlexCounter` first, without passing it down. Create `flex_counter.hpp` in the project root:

```cpp
#pragma once
#include "tiny_counter.hpp"
#include "ui/layout.hpp"

struct FlexCounter : TinyCounter {
    FlexCounter() {
        row.add({}, "加十", [this] { value += 10; });
        std::swap(row.children[1], row.children[2]);
    }
    bool update(const tui::Event& e, tui::Size s) {
        tui::layout(row, s.cols);
        if (e.text == "z") {
            value = 0;
            return true;
        }
        return TinyCounter::update(e, s);
    }
    tui::Canvas frame(tui::Size s) {
        tui::layout(row, s.cols);
        return TinyCounter::frame(s);
    }
};
```

`Row::add` appends a child, so I swapped the last two afterward. `return true` tells the event loop to keep running, and this is as far as `z` gets. You can also temporarily remove the entire `if`, run the program, and press `z` once to see where the oddity in the heading came from. Put it back when you're done.

But why call `layout` twice? Just after startup, before you've pressed a single key, `frame` already owes us a canvas. We can't wait for `update`. Conversely, suppose the window size changes and a click comes along in the same batch of input. We may not have had time to draw the next canvas yet. We need to find the button using the new dimensions right there in `update`. The mouse and the drawing code need the same set of rectangles, and with only three children in the row I'd rather do the math twice. When layout means a recursive walk down an entire widget tree, we can think about saving the previous result and which changes would invalidate it.

## Compare 53 columns with 54

Replace `main.cpp` with the following lines. If you temporarily added a “Try it” button last time, don't add it here.

```cpp
#include "flex_counter.hpp"

int main(int argc, char** argv) {
    FlexCounter counter;
    return tui::run(counter, argc, argv);
}
```

```bash
cmake -S . -B build
cmake --build build --parallel 2
./build/tui --plain 52 8
```

Here's what I get running `./build/tui` at the same size. Can you tell where the space for “Add ten” ends?

![Each of the three buttons is drawn flush left in its own area, with the most blank space after the text of Add ten](../images/terminal/flex.png)

At 52 columns, counting from 0, “Add one” starts at column 1, “Add ten” at 14, and “Reset” at 39. Switch to `./build/tui --plain 53 8` and you'd be hard pressed to spot the difference, apart from one extra space at the end of each line that's rather tricky to count. “Reset” got the extra column. Its left edge didn't move and the text is flush left.

That's why we saved a few more lines of output from the [press and release experiment](./31-capture.md). They read `box.w` directly from the three buttons. In the reference project's `ch06-widgets` directory, run `g++ -std=c++23 -I. examples/gesture.cpp -o /tmp/tui-gesture`, then `/tmp/tui-gesture`. Here are the last three lines I got with GCC 16.2.1:

```text
52 cols: 12 24 12
53 cols: 12 24 13
54 cols: 12 25 13
```

Let's work out the 55 and 56 we left hanging. At 55 columns the buttons have 51 cells available. The boundaries are at 12 and 38, giving widths of 12, 26, 13. At 56 columns we have 52 available, the boundaries are at 13 and 39, and the widths are 13, 26, 13. This time “Add ten” and “Reset” both shifted one cell to the right without gaining a single cell themselves. It was “Add one” on the far left that got wider.

Run it again without `--plain 52 8` and press Tab and Shift+Tab a few times. At last we can tell which way the arrow is going. Now click in the empty space to the right of the words “Add ten.” You're pointing at a blank patch, yet the count still went up by ten. I'm tempted to move the text to the center and give people a better idea of how much space that button really takes up. Let's [draw the text within its own area](./34-clipping.md).

::: details Compare with the reference project
[Layout function](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch06-widgets/ui/layout.hpp), [three-button counter](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch06-widgets/flex_counter.hpp), [program entry point](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch06-widgets/examples/lesson31.cpp), [experiment that reads the button rectangles](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch06-widgets/examples/gesture.cpp).
:::

<ReferenceCard title="How small can a widget get">
  <ReferenceItem :id="1" author="Qt Project" title="Layout Management" chapter="Adding Widgets to a Layout" url="https://doc.qt.io/qt-6.8/layout.html" />
</ReferenceCard>
