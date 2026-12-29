---
title: "49 · Why We Can Still Switch Time Windows While TinyMonitor Is Paused"
chapter: 8
order: 49
description: "We'll stop TinyMonitor at sample 241, change the time window to recalculate the mean, then send the paused dashboard a tick by hand to see who's controlling sampling."
tags: [host, cpp-modern, intermediate, 实战]
difficulty: intermediate
platform: host
cpp_standard: [23]
prerequisites: ["48 · Where to Break the Line When Samples Go Missing"]
related: ["50 · What to Keep When the Dashboard Is Down to Thirty Columns"]
current_status:
  title: Work in progress
  detail: This early draft was written with an LLM. We’re sharing it now to get feedback.
  variant: polishing
translation:
  source: documents/vol8-domains/gui-graphics/cpptui/08-monitor/49-monitor.md
  source_hash: c503188f0eef372d929c25803f60bb7008404d4e839d3c51b7a87f228f5b1d6d
  translated_at: '2026-12-29T06:18:59+00:00'
  engine: anthropic
  token_count: 2033
---

# 49 · Why We Can Still Switch Time Windows While TinyMonitor Is Paused

I've paused the dashboard at sample 241 for you. The current is 77 mA right now and the mean over the past 12 seconds is 46.5 mA. Don't click “Resume sampling” yet. Just switch the time window from 12 seconds to 4 and look at the mean below the chart.

<CppTuiMonitor />

The number changed, didn't it? But look again at `#241` at the very top. Not a single new reading has come in and the current is still 77 mA. So what was the program busy doing just now?

This little web app simulates readings on four channels using the formula below. It deliberately starts paused so we can all see the same picture. It also borrows the [narrow layout we'll write later](50-narrow.md). Today let's leave the size at 88 columns by 26 rows and write the version that runs in a terminal.

## What else you might want to do while paused

If you see the current suddenly shoot up and quickly press Pause, chances are you'll want to bring up the voltage and see whether it dipped over the same period. If I put a loop in the space bar handler that did nothing but wait for you to press the space bar again, that would be a very thorough pause indeed. Nobody would respond to the arrow keys. You couldn't even enlarge the window and get a redraw.

It's worth distinguishing two things here. To find out what readings the dashboard has, we have to ask the four [Probe](45-samples.md) objects. To find out which channel you want to see right now and how many seconds to look back, we have to ask the UI itself. A new reading changes the former. A press of the left arrow need only change the latter. Both are good reasons to ask the framework for a redraw.

Remember how `recent` counts backward from the end? Stopped at sample 241, a 12-second window starts at sample 121 and includes 121 readings with both endpoints counted. Switch to 4 seconds and the left edge moves to sample 201, so just 41 readings go into the calculation. The right edge hasn't moved, which means the final value in both windows is the same. There's no reason the means have to be the same too.

::: warning Sometimes users need a choice between pausing the display and pausing acquisition
In TinyMonitor, the space bar stops the program generating new samples. With an instrument that continuously sends data over the serial port, you might want to freeze only the chart in front of you and return to the latest data once you've made sense of it. Then you'd need to keep acquisition running and save a separate copy of the readings at that point for the UI to show. Remembering just the start of an old window isn't enough. Once 24 seconds of history have rolled past, that stretch of data may be gone.
:::

## How sample 241 got here so quickly

Back to `~/my-tui`. Last time `main.cpp` just drew [a polyline with a gap in the middle](48-gaps.md). This time let's go back to using an event loop. Replace the entire entry point with these lines:

```cpp
#include "monitor.hpp"

int main(int argc, char** argv) {
    Monitor monitor;
    return tui::run(monitor, argc, argv);
}
```

Create `monitor.hpp` beside it. We'll need our existing `probe.hpp`, `plot/bars.hpp`, and `plot/line.hpp`. `line.hpp` brings in `plot/dots.hpp` too. When you get to the constructor, notice how many times this object has already sampled before we even enter `tui::run`.

```cpp
#pragma once
#include "app/run.hpp"
#include "plot/bars.hpp"
#include "plot/line.hpp"
#include "probe.hpp"
#include <array>
#include <numeric>

struct Monitor {
    std::array<Probe, 4> probes;
    static constexpr int windows[] = {4, 8, 12, 24};
    static constexpr const char* labels[] = {"电流 mA", "电压 mV", "功率 mW", "温度 C"};
    int channel = 0, window = 2;
    bool paused = false;

    Monitor() {
        for (int i = 0; i < 241; ++i) sample();
    }
    void sample() {
        for (int i = 0; i < 4; ++i) {
            auto& p = probes[i];
            p.push(45 + int(34 * std::sin(p.sample * (0.11 + 0.03 * i))));
        }
    }
    std::chrono::milliseconds interval() const {
        return std::chrono::milliseconds(paused ? 0 : 100);
    }
    bool update(const tui::Event& e, tui::Size) {
        if (!paused && e.kind == tui::Event::tick) sample();
        if (e.text == " ") paused = !paused;
        if (e.text == "\x1b[B") channel = (channel + 1) % 4;
        if (e.text == "\x1b[A") channel = (channel + 3) % 4;
        if (e.text == "\x1b[C") window = (window + 1) % 4;
        if (e.text == "\x1b[D") window = (window + 3) % 4;
        return e.text != "q" && e.text != "Q";
    }
    tui::Canvas frame(tui::Size s) const {
        tui::Canvas c(s.cols, s.rows);
        if (s.cols < 68 || s.rows < 15) {
            c.put(0, 0, "Q 退出  请放大到 68x15");
            return c;
        }
        auto& p = probes[channel];
        auto values = p.recent(windows[window]);
        c.put(1, 0,
              std::format("{} {}   {}s   #{}  {}", labels[channel], values.back(), windows[window],
                          p.sample, paused ? "暂停" : "模拟采样"));
        tui::Dots dots(c, 1, 2, s.cols - 24, s.rows - 5);
        tui::line(dots, values, 100);
        double sum = std::accumulate(values.begin(), values.end(), 0.0);
        c.put(1, s.rows - 3,
              std::format("均值 {:.1f}  峰值 {}", sum / values.size(), std::ranges::max(values)));
        for (int i = 0; i < 4; ++i) {
            auto data = probes[i].recent(windows[window]);
            int thin[18];
            for (int j = 0; j < 18; ++j) thin[j] = data[j * (data.size() - 1) / 17];
            c.put(s.cols - 21, i * 3 + 1, labels[i], i == channel ? 7 : 0);
            c.put(s.cols - 21, i * 3 + 2, tui::bars(thin, 0, 100));
        }
        c.put(1, s.rows - 1, "↑↓ 通道   ←→ 时间窗   空格暂停或继续   Q 退出");
        return c;
    }
};
```

Those first 241 calls to `sample()` run back to back. We don't wait 24 seconds at all. Each call adds a value to each of the four channels, using the count of readings already received to calculate a [sine](https://en.cppreference.com/w/cpp/numeric/math/sin.html) so the four curves rise and fall at slightly different rates. We can see a full 24 seconds of simulated history as soon as we open the program. Run it ten times and the first picture will still look like this. Even the power is made up independently here, so please don't multiply the voltage by the current and ask me why it doesn't match the third curve.

It's because we already have data that `frame` can safely take `values.back()` and divide by the number of samples. If you'd like to watch a curve gradually grow out of an empty plot, first draw a [waiting for samples](44-tick.md) message and return when `values` is empty, then remove the loop that prefills the data. Don't do those two steps in reverse.

## The little chart on the right lost the peak

Look at `tui::Dots` in `frame`. In an 88-column terminal the main plot starts at column 1 and uses `88 - 24 = 64` characters, giving us 128 horizontal dot positions. With 12 seconds selected, we can hand all 121 readings to `tui::line` one by one. But the [block chart](46-scale.md) for each channel on the right is only eighteen characters wide. Where do we put the remaining readings?

I've picked eighteen of them in `thin`. This is the reverse of working out x-coordinates for the polyline. This time we know we have eighteen positions on screen and need to find the corresponding samples. There are seventeen steps between the left and right ends, so we use `j × 120 / 17` for the index. The first picks are 0, 7, 14… What if there's a spike only at index 3?

Go back to the demo above, switch time windows a few times, and look at the small print underneath. It lists both the peak over the entire stretch of data and the maximum of the eighteen values we picked. If we happen to pick the very top of the peak, the two agree. They can also be some way apart. Even if we do pick it, the blocks have only eight levels of height. That's why `frame` uses `values` to calculate the mean and peak. The width of the chart has no effect on either number.

If the display were specifically for spotting spikes, I'd rather divide the time into eighteen segments, find the maximum and minimum in each, and draw the range covered by the readings in that segment. Compare the [Min/Max decimation method in Chart.js](https://www.chartjs.org/docs/latest/configuration/decimation.html#min-max-decimation). This preserves peaks and troughs, at the cost of drawing more than one value in a column and having to think about how to show which came first.

## Press the space bar, then remove the pause check {#把空格按下去-再把判断暂停的代码去掉}

Build the program in the project directory. Use `--plain` to see the first frame. The canvas is 88 columns by 26 rows. Leave a few extra lines in the terminal for the command and the prompt below so the readings at the top don't scroll out of sight.

```bash
cmake -S . -B build
cmake --build build --parallel 2
./build/tui --plain 88 26
```

![The full initial 88×26 dashboard in the terminal. Current at sample 241 is 77 mA, the 12-second mean is 46.5, the peak is 78, and miniature charts for four channels appear on the right](../images/terminal/monitor.png)

Compare that with the frame on the web page a moment ago. The current, sample number, and mean all match. Here it says `模拟采样` (“Simulated sampling”), though, because the terminal program is ready to receive `tick` events as soon as it starts. Here's an excerpt from the two existing tests:

```console
$ ctest --test-dir build --output-on-failure
    Start 1: status.line
1/2 Test #1: status.line ......................   Passed    0.00 sec
    Start 2: text.width
2/2 Test #2: text.width .......................   Passed    0.00 sec

100% tests passed out of 2
```

Neither test has ever pressed the space bar, so we'll have to do it ourselves. Run `./build/tui` without arguments, let a few readings come in, press the space bar, and jot down the current sample number. Use Up and Down to change channels and Left and Right to change time windows, then press the space bar again to resume. Where does the numbering pick up? Quit with `Q`.

Next remove just `!paused &&` from the condition on the first line of `update` so the program samples whenever it gets a `tick`. Rebuild and press the space bar again. Hang on, the number still stops!

Find the code that sends `tick` in `app/loop.hpp`. Once you press the space bar, `interval()` returns 0 milliseconds. This loop sends a notification only when the period is positive, hasn't changed, and the time has come. After a pause there's no notification at all, so naturally the check we just removed never gets a turn. Meanwhile `poll` still waits for input and the terminal size checks run as usual. When they detect changes, they still ask the view to draw again.

Why keep `!paused` at all, then? Write a temporary `variant.cpp` next to `main.cpp`. This time we'll bypass the event loop and send messages straight to the view:

```cpp
#include "monitor.hpp"
#include <iostream>

int main() {
    Monitor m;
    tui::Size size{88, 26};
    m.update({tui::Event::key, " "}, size);
    std::cout << m.interval().count() << " ms, sample=" << m.probes[0].sample << '\n';
    m.update({tui::Event::tick}, size);
    std::cout << "manual tick, sample=" << m.probes[0].sample << '\n';
}
```

Run `c++ -std=c++23 variant.cpp -o variant` in the same directory. At last, the version with the check removed makes a difference:

```console
$ ./variant
0 ms, sample=241
manual tick, sample=242
```

Put `!paused &&` back and compile `variant.cpp` again. The sample number on the second line should stay at 241 too. I'd like to keep the check here because later, when you replay a recorded sequence of events, you can call `update` directly as well. Even if someone sends one extra `tick` during a pause, the dashboard itself knows it shouldn't take that sample.

Remember to rebuild the interactive program too with `cmake --build build --target tui`. Now shrink the terminal to 30 columns by 8 rows and the whole chart disappears, leaving just a message asking you to make the window bigger. I think eight rows still give us quite a bit of room. [Which parts of the dashboard could you bear to lose](50-narrow.md)?

Compare with the source: [`examples/lesson47.cpp`](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch08-monitor/examples/lesson47.cpp), [`monitor.hpp`](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch08-monitor/monitor.hpp).
