---
title: "45 · Ten Samples a Second: How Many Points on a One-Second Curve"
chapter: 8
order: 45
description: "We'll use timestamps from 10 Hz sampling to distinguish the number of new readings in a second from the points needed for a one-second line plot, then take the part of the history we want to draw with a span."
tags: [host, cpp-modern, intermediate, 实战]
difficulty: intermediate
platform: host
cpp_standard: [23]
prerequisites: ["44 · Two Redraws: How Far Should the Spinner Turn"]
related: ["46 · Why the Same Samples Look Different on Two Charts"]
current_status:
  title: Work in progress
  detail: This early draft was written with an LLM. We’re sharing it now to get feedback.
  variant: polishing
translation:
  source: documents/vol8-domains/gui-graphics/cpptui/08-monitor/45-samples.md
  source_hash: 291ddf42c0c82ca5028d21d681b8193668ff592e5d184eae9fd7dc44c48603e1
  translated_at: '2026-12-29T06:16:17+00:00'
  engine: anthropic
  token_count: 1401
---

# 45 · Ten Samples a Second: How Many Points on a One-Second Curve

Suppose you sent me ten current readings and told me they were 100 milliseconds apart. I plot the first point at the far left of the chart and the last at the far right, then label the left end of the horizontal axis 0 and the right end 1 second. See anything wrong with that chart?

Let's read off the times starting with the first point. 0, 100, 200, 300… By the tenth point we're only at 900 milliseconds. I've stretched those 900 milliseconds out to a full second on the chart.

But “ten samples a second” is still right!

## Which chart gets the reading at exactly one second

Extend that timeline on paper another second to the right and it's easier to see. If I were writing the acquisition program, I could hand over one batch of readings starting at 0 and stopping short of 1000 milliseconds, then a second batch starting at 1000 and stopping short of 2000 milliseconds. Each batch has ten readings and we hand over the one at exactly 1000 milliseconds only once.

But if we're going to join two one-second line charts, you have to tell me how high to draw the line on the left when it reaches 1000 milliseconds, don't you? That reading is also the starting point of the second chart. The two charts can share it. There's no need to ask the instrument to sample again.

TinyMonitor draws things the second way. With uniform sampling at 10 Hz and actual measurements at both ends, a span of 1 second covers 10 intervals and takes 11 points. To draw the last 24 seconds, we need `24 × 10 + 1 = 241` slots. Come back 100 milliseconds later and the whole window has slid one step to the right. Of those 241 points, 240 are still useful.

## If we show only one second, should we keep the previous twenty-three

I would. Otherwise, if you press an arrow key to look back at that sudden spike in current a moment ago, all the program can do is ask you to wait another twenty-three seconds. And what you'll get after waiting won't be the stretch you wanted to see anyway.

In `~/my-tui`, create `probe.hpp` alongside `main.cpp`. Let each `Probe` look after just one channel. Give new values to `push` and ask `recent` for however many seconds you want to see.

```cpp
#pragma once
#include <algorithm>
#include <span>
#include <vector>

struct Probe {
    static constexpr int hz = 10;
    std::vector<int> history;
    unsigned sample = 0;
    void push(int value) {
        if (history.size() == 24 * hz + 1) history.erase(history.begin());
        history.push_back(value);
        ++sample;
    }
    std::span<const int> recent(int seconds) const {
        std::size_t wanted = std::clamp(seconds, 0, 24) * hz + 1;
        return std::span(history).last(std::min(wanted, history.size()));
    }
};
```

There are two numbers here that are easy to mistake for one. Just after we receive reading 241, `sample` is 241 and so is `history.size()`. When another one arrives, `push` removes the oldest first, then puts the new one at the end. So the history still holds 241 numbers, but the sample number on the dashboard has reached 242. We're limiting how many elements we retain, without specifying how much memory the `vector` must allocate.

I did consider using a circular buffer here, overwriting the oldest value once we'd filled a whole lap. Then we wouldn't have to shift the following 240 integers forward every time a reading arrived. But when the write position wraps back to the start of the array, half the last second's readings might be at the end of the array and the other half at the beginning. Ask me for one contiguous stretch of memory to plot and I'd have to come up with something else. For now I'd like to make the plotting code easier to write later, so I've gone with moving the elements.

`recent` first limits the number of seconds requested to between 0 and 24. Try substituting `recent(1)`. We get 11 for `wanted`, but what if the program has just started and we've received only 3 numbers? That's why we take the smaller count before calling [std::span::last](https://en.cppreference.com/w/cpp/container/span/last.html). In this case we hand back just the last 3. With no readings at all, we return an empty window. Don't go asking for its last value just yet.

::: warning Can we save the last second and draw it later
The project uses C++23. [std::span](https://en.cppreference.com/w/cpp/container/span.html), available since C++20, gives us a borrowed view of contiguous elements without copying the history. [Erasing an element at the front](https://en.cppreference.com/w/cpp/container/vector/erase.html) invalidates references to elements at and after the erased position. [Reallocation during an append](https://en.cppreference.com/w/cpp/container/vector/push_back.html) also invalidates old references. Here we get a fresh window each time we draw and finish reading it before letting the program take the next sample. If you want to keep that waveform until tomorrow, you'll need a separate copy of the data.
:::

## Let each reading tell us its time first

To see exactly which reading we keep at the left end, I'll temporarily replace the current values with the sampling times in milliseconds. Replace `main.cpp` with the program below. Keep the original `app/` and `spinner.hpp`. The project configuration can stay as it is too.

```cpp
#include "probe.hpp"
#include <iostream>

int main() {
    Probe p;
    for (int tick = 0; tick <= 10; ++tick) p.push(tick * 100);
    auto window = p.recent(1);
    std::cout << "samples=" << window.size() << '\n';
    for (int ms : window) std::cout << ms << " ms\n";
}
```

This `tick` is a loop variable. We don't need to set aside a second to watch it go by. Build from the project root:

```bash
cmake -S . -B build
cmake --build build --parallel 2
```

```console
$ ctest --test-dir build --output-on-failure
    Start 1: status.line
1/2 Test #1: status.line ......................   Passed    0.00 sec
    Start 2: text.width
2/2 Test #2: text.width .......................   Passed    0.00 sec

100% tests passed out of 2
```

The two tests above check only the status line and text width. Leave out one iteration of the loop and neither will tell you. Run the program we just built directly and see if there's a 1000 at the end:

```bash
./build/tui
```

![The program prints samples=11, then one reading every 100 ms from 0 ms through 1000 ms, including both endpoints](../images/terminal/samples.png)

Change `tick <= 10` to `tick < 10`, rebuild, and run it. Now the last value is only 900. `recent(1)` didn't fill in the missing reading for you. Change it back, then try `recent(0)`. You'll get one number, 1000. With a time span of zero, the two endpoints fall right on top of each other.

## If the last reading comes in late

Change that final 1000 you passed in to 1300. Will `recent(1)` drop the 0 at the beginning? No. `Probe` doesn't even know whether the integers you're feeding it are milliseconds or milliamps. All it knows how to do is count back 11 from the end.

So the seconds here are simulated time inferred from uniform sampling. Remember [how the spinner could run slow](44-tick.md)? If we hooked up an instrument with irregular sampling times instead, I'd keep a timestamp with each reading, select the window by time, and position the points horizontally by time too. See how the [Chart.js time axis](https://www.chartjs.org/docs/latest/axes/cartesian/time.html) spaces points with different time intervals between them.

Let's leave the horizontal axis for a moment and feed `Probe` a series of simulated readings in milliamps. I'm going to use those values to [draw two charts with quite different heights](46-scale.md). See which you'd rather put on a dashboard.

Compare with the source: [`examples/lesson43.cpp`](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch08-monitor/examples/lesson43.cpp), [`probe.hpp`](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch08-monitor/probe.hpp).
