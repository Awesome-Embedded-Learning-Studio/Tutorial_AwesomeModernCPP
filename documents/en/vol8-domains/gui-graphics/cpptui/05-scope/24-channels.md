---
title: "24 · Why the Channel Stays Off When the Highlight Moves Away"
chapter: 5
order: 24
description: "Turn off MOSI in TinyScope and move focus back to SCK. What does the program have to remember, and what can it work out when it draws the screen?"
tags: [host, cpp-modern, intermediate, 实战]
difficulty: intermediate
platform: host
cpp_standard: [23]
prerequisites: ["23 · Saving a Single Frame of the Interface as Plain Text"]
related: ["25 · Clicking a Channel Name or the Divider"]
current_status:
  title: Work in progress
  detail: This early draft was written with an LLM. We’re sharing it now to get feedback.
  variant: polishing
translation:
  source: documents/vol8-domains/gui-graphics/cpptui/05-scope/24-channels.md
  source_hash: 6dd37a11cc8ad9759bd9444391342e71e0906ac50d3b4677bd3e283fbfd8d233
  translated_at: '2026-12-29T06:16:34+00:00'
  engine: anthropic
  token_count: 1463
---

# 24 · Why the Channel Stays Off When the Highlight Moves Away

When we [drew four waveforms](../03-canvas/17-signals.md), I asked you to turn MOSI on and take a look. How many places did you have to edit to enable that one channel?

One was where we draw the waveform. It used to say `通道已关闭` (channel off). The other was right at the top of the screen, where you had to change `status(3, 4)` to `status(4, 4)`. Forget that second edit and you can still see the waveform just fine. You can count four traces, but the program insists there are only three.

Let's give this little logic analyzer a name: TinyScope. In the demo below, start with all four channels on and SCK highlighted. Press ↓, Space, then ↑. Leave the other keys alone for a moment.

<CppTuiScope />

The highlight is back on SCK. If you press Space again, will it turn MOSI back on? If you were too busy watching the traces to notice what happened on the left, you can record the keystrokes and replay them.

## One highlight, several channels off

See? This time SCK went off. MOSI didn't come back on. We have to remember which channels are off and, separately, where the next press of Space should go. In a GUI, the place that receives keyboard input has **keyboard focus**. We draw a `>` at the start of its row. Even if you have four `[x]` marks, there's only one `>`.

I like this example for explaining **state** in a UI. Cover the window for a while, then ask the program to draw it again. It has to remember which channels you changed. As for exactly which columns had little horizontal strokes in the last frame, we can ask `wave` again when we redraw.

What about the channel count at the top? Should we keep a variable for that, too, and increment or decrement it every time you press Space?

Then when we let the mouse toggle a channel, the mouse handler will have to remember to update the count too. Add an Enable all button and there's another place to do it. I'd rather count the four switches each time we draw. This is a **derived value**: once we know the state, we know the count. The React docs explain [why you needn't store a full name separately](https://zh-hans.react.dev/learn/choosing-the-state-structure#avoid-redundant-state). Combining first and last names is much like counting our switches.

## Let the status line do the counting

Go back to `~/my-tui`. Keep `app/run.hpp` from [the single-frame preview](../04-events/23-preview.md), along with `wave.hpp`. Create `scope.hpp` in the project root. Here's the entire file. As you get to the end of `update`, see if you can spot the line that changes 4 to 3.

```cpp
#pragma once
#include "app/run.hpp"
#include "wave.hpp"

struct Scope {
    int focus = 0;
    std::array<bool, 4> enabled{true, true, true, true};
    int split = 17;
    std::array<int, 4> colors{36, 33, 35, 34};

    std::chrono::milliseconds interval() const { return {}; }
    bool update(const tui::Event& e, tui::Size) {
        if (e.text == "\x1b[B") focus = (focus + 1) % 4;
        if (e.text == "\x1b[A") focus = (focus + 3) % 4;
        if (e.text == " ") enabled[focus] = !enabled[focus];
        return e.text != "q" && e.text != "Q";
    }

    int divider(tui::Size s) const { return std::clamp(split, 9, std::max(9, s.cols - 18)); }
    tui::Canvas frame(tui::Size s) const {
        tui::Canvas c(s.cols, s.rows);
        if (s.cols < 27 || s.rows < 14) {
            c.put(0, 0, "Q 退出  请放大到 27x14");
            return c;
        }
        int edge = divider(s);
        c.put(0, 0, status(std::count(enabled.begin(), enabled.end(), true), 4));
        for (int i = 0; i < 4; ++i) {
            int y = 1 + i * 3;
            c.put(0, y, i == focus ? ">" : " ");
            c.put(1, y, enabled[i] ? "[x]" : "[ ]");
            c.put(5, y, tui::names[i], colors[i], edge - 5);
            for (int r = 0; r < 3; ++r) c.put(edge, y + r, "│");
            if (enabled[i]) tui::wave(c, edge + 2, y, i, colors[i]);
            else c.put(edge + 2, y, "通道已关闭");
        }
        c.put(0, 13, "↑↓ 选择  空格开关  Q 退出");
        return c;
    }
};
```

You won't find it in `update`. Space just flips `enabled[focus]`. In `frame`, we use [`std::count`](https://en.cppreference.com/w/cpp/algorithm/count.html) in our C++23 program to count the `true` entries in the array and pass that number to the `status` function we wrote at the very beginning. The check marks below it and the waveforms on the right read the same array. Switch off one channel and three parts of the screen change, even though the Space handler changes just one thing.

`focus` runs from 0 to 3, matching SCK, MOSI, MISO, and CS in `tui::names`. Here we recognize the two arrow key sequences from our decoder. `"\x1b[B"` moves down. One step past 3, `(3 + 1) % 4` takes us back to 0. Why does `"\x1b[A"` add 3 to move *up*? Count three steps down from SCK. You land on CS, just where you'd end up by wrapping around one step up.

Notice `y = 1 + i * 3`, too. The high and low levels take two rows, and we leave a blank row underneath. Even with MOSI off, MISO stays put. I want you to be able to toggle a signal without moving your eyes from the levels you're comparing. If you ever want to turn off three channels and zoom in on the fourth, the layout will have to get involved too.

## Watch that 3/4 line as you press Space again

Replace `main.cpp` with the following. We create `Scope` before entering the event loop. No matter how many frames we draw, we keep using that same object.

```cpp
#include "scope.hpp"

int main(int argc, char** argv) {
    Scope scope;
    return tui::run(scope, argc, argv);
}
```

Build in `~/my-tui` and run our old status line and text width tests while we're at it:

```bash
cmake -S . -B build
cmake --build build --parallel 2
ctest --test-dir build --output-on-failure
```

```text
100% tests passed out of 2
```

Neither of those tests has pressed a single key on our logic analyzer. Let's do that ourselves. Get an initial frame for comparison first.

```bash
./build/tui --plain 48 14
```

Set your terminal to 48 columns by 14 rows and run `./build/tui` without arguments. Now you can match each name to its waveform by color as well as position.

![TinyScope at startup: all four channels enabled, arrow beside SCK and four traces on the right](../images/terminal/scope.png)

Repeat the sequence from the opening in the terminal. I took this screenshot after ↓, Space, ↑. The `>` is back on SCK, but MOSI still has `[ ]` beside it, and the header reads `通道  3/4`.

![Focus is back on SCK, MOSI is unchecked, and a message saying the channel is off replaces its trace](../images/terminal/scope-off.png)

Hit Space again. Two channels are off, and the header changes to `通道  2/4`. To turn just MOSI back on, press ↓ and Space. What's different about the two screens that both say `3/4`? Press Q to quit.

::: warning If you can get to CS only by wrapping around at the top
Temporarily change just the `% 4` in the downward movement to `% 3` and rebuild. Keep pressing ↓. As soon as you get to MISO, the next press sends you back to SCK. Yet ↑ still takes you to CS. The two paths disagree on how many channels we have. Restore `% 4` afterward. Keep the remainder operation because Space uses `focus` to index the four switches.
:::

Compare your code with the [channel view](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch05-scope/scope.hpp) and [entry point](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch05-scope/examples/lesson23.cpp) in the reference project.

You can click the channels on the web page already. The program we just wrote understands only the keyboard. Before we add mouse support, I'm not quite sure about one thing: if you click the blank row we deliberately left below MOSI, [did you click MOSI](./25-hit-test.md)?
