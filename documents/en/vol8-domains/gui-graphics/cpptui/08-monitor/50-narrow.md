---
title: "50 · What to Keep When the Dashboard Is Down to Thirty Columns"
chapter: 8
order: 50
description: "Shrink TinyMonitor from 68 columns to 67 and the main plot actually gets wider. We'll design a responsive layout around the terminal's row and column counts, then check the quit hint in a window one column wide."
tags: [host, cpp-modern, intermediate, 实战]
difficulty: intermediate
platform: host
cpp_standard: [23]
prerequisites: ["49 · Why We Can Still Switch Time Windows While TinyMonitor Is Paused"]
related: ["51 · Checking the Screen and Input After Exit with a Pseudoterminal"]
current_status:
  title: Work in progress
  detail: This early draft was written with an LLM. We’re sharing it now to get feedback.
  variant: polishing
translation:
  source: documents/vol8-domains/gui-graphics/cpptui/08-monitor/50-narrow.md
  source_hash: 4395f397a2297e7af87ed4f54b2b7a1aab14c16cdf64e6fd6627436144127cc4
  translated_at: '2026-12-29T06:18:59+00:00'
  engine: anthropic
  token_count: 1825
---

# 50 · What to Keep When the Dashboard Is Down to Thirty Columns

I'd like you to try a slightly odd experiment. Go back to the [TinyMonitor demo](49-monitor.md), pause it, and select `68 × 15` below. Then press the left arrow once on the width slider to make the terminal one column narrower. How many dots do you think the main chart on the left will lose?

Not one. In fact it gained 46 across.

A moment ago the main chart had to give up 24 columns, leaving it just `68 - 24 = 44` columns. Once we get down to 67 columns I put away the four little charts on the right altogether and give the whole row to the main plot. That's a net gain of 23 characters, with two dots across each Braille character. There's our extra 46. You didn't touch the time window and the data didn't change. All that changed was how far apart we can put each pair of readings.

## How many rows of curve we can keep in thirty columns

Try `./build/tui --plain 30 8` in your own program. For now, all you should see is `Q 退出  请放大到 68x15` (“Q to quit. Please enlarge to 68x15”). To keep drawing in a narrow window, couldn't we just change that 68 and 15?

Let's do the math. The main plot in the wide layout would be just 6 characters wide and 3 high. The title for the little temperature chart on the right would go on row `3 × 3 + 1 = 10`, but our terminal runs out of rows at 7. Even if the canvas clips the text outside its bounds, what stays on screen won't be much use.

![Three layouts redrawn from the dashboard output. At 88 columns the miniature charts are visible on the right, at 30 columns we keep the main chart, and at 29 we ask for a larger window](../images/lesson48-responsive.png)

If you're looking at current right now, I'd rather give the whole row to the current trace. Want voltage? Press Down once. But if we drop even the “Current mA” line at the top, when you come back in a while will you remember which channel you switched to just by looking at the waveform?

There's another pair of characters I can't bear to lose: `暂停` (“Paused”). The reading hasn't moved in ages. Has the current really been that steady, or did you press the space bar last time? Take those two characters away and even I'd have to press it again to be sure.

So we'll save one line at the top for the channel, reading, time window, and sampling status. We'll keep a line at the bottom and shorten the key hints. All six rows in between go to the plot. At thirty characters across, that gives us a 60 × 24 dot grid. The mean and peak give up their space this time. If you're using this display specifically to check peaks, though, I'd try sparing a row to put the peak back and see whether a chart five rows high is enough.

## When to switch layouts

In a GUI, arranging content differently as the space available changes is called **responsive layout**. When we went from 68 columns to 67 just now, the display switched arrangements. That boundary is called a **breakpoint**. You'll see [styles chosen by width and height](https://web.dev/learn/design/media-queries) on web pages too. What decides our layout today is the number of terminal rows and columns the program can use. Put two terminals side by side on the same computer and they might each draw a different layout.

Notice that 68 columns isn't a lower limit on Braille plotting. Those are dimensions I picked for the wide layout: at least 44 columns for the main chart and another 24 for the margins and the pane on the right. Height matters too. Try setting the width to 88 columns but leaving just 8 rows of height. The little charts on the right still won't fit, so we'll have to ask them to move aside just the same.

Create `responsive.hpp` in `~/my-tui` beside `monitor.hpp`. We'll keep using the same headers for plotting and storing and retrieving samples. We'll even keep the original wide layout. The following code just decides what to draw at which dimensions:

```cpp
#pragma once
#include "monitor.hpp"

struct Responsive : Monitor {
    tui::Canvas frame(tui::Size s) const {
        if (s.cols >= 68 && s.rows >= 15) return Monitor::frame(s);
        tui::Canvas c(s.cols, s.rows);
        if (s.cols < 30 || s.rows < 8) {
            c.put(0, 0, "Q 退出  请放大到 30x8");
            return c;
        }
        auto data = probes[channel].recent(windows[window]);
        c.put(0, 0,
              std::format("{} {}  {}s  {}", labels[channel], data.back(), windows[window],
                          paused ? "暂停" : "模拟"));
        tui::Dots dots(c, 0, 1, s.cols, s.rows - 2);
        tui::line(dots, data, 100);
        c.put(0, s.rows - 1, "↑↓通道 ←→时窗 空格暂停 Q退出");
        return c;
    }
};
```

One of the two conditions above uses `&&`, the other `||`. Put your finger between those two lines of code and try substituting 67 columns and 15 rows. We're short on width for the wide layout, but both dimensions are enough for the narrow one, so we get past the second check too. Now try 88 columns and 7 rows. We fall short on height at the first check and again at the second, so all we can do is write the hint and return.

See if you can find where in this code we reset `channel` to 0. Nowhere, right? We haven't changed `window`, `paused`, or `probes` either. The program simply draws the same `Monitor` state a different way. If we created a new `Monitor` every time the window shrank, you'd have waited in vain for those last few readings. The constructor would start you back at sample 241 again.

## Which of the two functions named frame gets called

Replace `main.cpp` with the following:

```cpp
#include "responsive.hpp"

int main(int argc, char** argv) {
    Responsive monitor;
    return tui::run(monitor, argc, argv);
}
```

Look in `app/run.hpp`. The first parameter of `run` is `View&`. We've declared the `monitor` we pass in here as `Responsive`, so [template argument deduction in C++23](https://en.cppreference.com/w/cpp/language/template_argument_deduction.html) deduces `Responsive` for `View`. `view.frame(size)` finds the function of that name in the derived class first. To draw the wide layout I have to write `Monitor::frame(s)` explicitly to bring the original function back into play.

::: warning What if we use a base class reference
`Monitor::frame` isn't declared as a [virtual function](https://en.cppreference.com/w/cpp/language/virtual.html). If you temporarily write `Monitor& base = monitor;` and change the call in the entry point to `tui::run(base, argc, argv)`, the `View` we deduce this time is `Monitor`. It's the same object, yet at 30 columns the output reverts to “Please enlarge to 68x15.” Use the commands below to compare the two outputs, then remember to change the entry point back.
:::

## Hold off on dragging the terminal window

With `--plain`, whatever window size I'd like to see, all I have to do is type two numbers. Getting that precise with the mouse is a bit of a chore, especially when the difference is just one column.

```bash
cmake -S . -B build
cmake --build build --parallel 2
./build/tui --plain 88 26
```

We still hand the wide layout to the original `Monitor`. Compare it with [the terminal screenshot in the previous article](./49-monitor.md#把空格按下去-再把判断暂停的代码去掉). The four little charts are still there on the right. Now shrink the canvas to 30 columns by 8 rows.

```bash
./build/tui --plain 30 8
```

![Eight lines of narrow preview below the command. The current is still 77 mA and the miniature charts on the right are tucked away](../images/terminal/narrow.png)

Count the rows. We said we'd save six for the plot, so why is the one right next to the title blank? The upper limit on the vertical axis is still 100 and the peak in this stretch of data is only 78. Plug those into [the formula for the line's y-coordinate](48-gaps.md) and the highest point lands on the integer part of `22 × 23 / 100`, dot row 5. The first character row covers only dot rows 0 through 3, so there really isn't a single point that falls in it. That blank line is part of the plot too.

For the next two runs I'll show just the first line. Start by taking one column off the width:

```bash
./build/tui --plain 29 8
```

```text
Q 退出  请放大到 30x8
```

Now what if you give me just one column?

```bash
./build/tui --plain 1 8
```

```text
Q
```

That's why I put `Q` right at the start of the hint. If we wrote `请放大到 30x8，按 Q 退出` (“Please enlarge to 30x8, press Q to quit”) instead, the very first character, `请`, would need two columns. The canvas can't fit it in the first cell, so the `Q` further along never gets a chance to appear.

## Why the program still draws the narrow layout in a large window

Temporarily comment out the line in `Responsive::frame` that returns `Monitor::frame(s)`. Rebuild the program and give it plenty of space again:

```bash
cmake --build build --target tui
./build/tui --plain 88 26
```

Here are the first and last lines, leaving out the plot in between:

```text
电流 mA 77  12s  模拟

……
↑↓通道 ←→时窗 空格暂停 Q退出
```

The curve stretches with the window as usual, but the little charts on the right haven't come back. Neither have the mean and peak. That's because the dimensions now affect only how many cells `Dots` gets. You've removed the line that selects the wide layout. Restore it and rebuild once more.

In the end we do need to drag the window once. Each run with `--plain` started the program afresh, so we couldn't tell if switching layouts lost any state. Run `./build/tui` without arguments, press the space bar to pause, select voltage and 24 seconds, and note the sample number in the wide layout. Shrink it to 30 columns by 8 rows and see what's left at the top.

![In a 30-column, 8-row interactive window, the voltage curve is cyan and the title retains the 24-second time window and paused status](../images/terminal/compact.png)

We can still see we picked voltage and 24 seconds, and that we're indeed paused. Only the sample number has run out of room. Shrink the window until just the hint remains, then widen it again and see if the channel, time window, and sample number are still what they were. You can also press an arrow key while the hint is still up and widen the window to see whether it heard you.

If your terminal lets you go down to one column, shrink the window until you see just `Q`, then press it to exit. The command line came back. Did you notice whether the cursor reappeared? If I have to check with my own eyes every time I change the code, I'm afraid one day I'll forget. Next we'll [have a pseudoterminal check the screen and input on exit for us](../09-integration/51-restore.md). It'll still be this same `Responsive` we're checking.

Compare with the source: [`main.cpp`](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch08-monitor/main.cpp), [`responsive.hpp`](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch08-monitor/responsive.hpp).
