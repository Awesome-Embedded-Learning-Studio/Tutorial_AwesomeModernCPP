---
title: "48 · Where to Break the Line When Samples Go Missing"
chapter: 8
order: 48
description: "We'll draw two stretches of a polyline across seven sample slots, derive dot coordinates from the time axis, then remove one `last.reset` to see what the program draws for the time we didn't measure."
tags: [host, cpp-modern, intermediate, 实战]
difficulty: intermediate
platform: host
cpp_standard: [23]
prerequisites: ["47 · Drawing Eight Dots in One Braille Character"]
related: ["49 · Why We Can Still Switch Time Windows While TinyMonitor Is Paused"]
current_status:
  title: Work in progress
  detail: This early draft was written with an LLM. We’re sharing it now to get feedback.
  variant: polishing
translation:
  source: documents/vol8-domains/gui-graphics/cpptui/08-monitor/48-gaps.md
  source_hash: 8dd8118a5d2a3242143f53cc6f485cf6e6ed51377f9779c1dd4889904b8ffebb
  translated_at: '2026-12-29T06:18:59+00:00'
  engine: anthropic
  token_count: 1497
---

# 48 · Where to Break the Line When Samples Go Missing

Could you help me draw a line? The ammeter sends a reading every 100 milliseconds. In order, we have 1, 8, 5, nothing received, 7, 9, and 2, all in milliamps.

Hang on. How many milliamps is “nothing received”?

Put in a 0 and when you look back at the chart, you'll probably think the board lost power at 300 milliseconds. How about removing the reading altogether and connecting 5 straight to 7? Remember [how we worked out time from the point count](45-samples.md)? Delete that slot and we're down to six positions. Two readings originally 200 milliseconds apart now sit as close together as if they were only 100 milliseconds apart.

I'd like to keep that stretch of time on the chart but draw no line there. To do that, the plotting code has to know both “we expected a reading here” and “we didn't get this one.”

## Lift the pen partway through

To draw a polyline, all we need to remember is where the last point was. When a new point arrives, draw from the previous point to it, then remember the new one. At 300 milliseconds, though, we have to forget the previous point. That way, when the 7 at 400 milliseconds arrives, we can only put a dot at its own position. We have to wait for 9 before we have a line to draw again.

There's a similar operation for drawing on the web with D3, called [line.defined](https://d3js.org/d3-shape/line#line_defined). When you get to a data item and tell it this one can't be plotted, the current segment ends there. The little function below remembers the previous point in `last`. See if you can spot where it forgets it.

In `~/my-tui/plot`, create `line.hpp` next to [the `dots.hpp` we just wrote](47-braille.md):

```cpp
#pragma once
#include "dots.hpp"
#include <algorithm>
#include <cmath>
#include <optional>
#include <span>

namespace tui {
inline void line(Dots& dots, std::span<const int> data, int scale) {
    if (data.empty() || scale <= 0) return;
    struct Point {
        int x, y;
    };
    std::optional<Point> last;
    for (std::size_t i = 0; i < data.size(); ++i) {
        if (data[i] < 0) {
            last.reset();
            continue;
        }
        int x = data.size() == 1 ? 0 : int(i * (dots.width() - 1) / (data.size() - 1));
        int y = int((scale - std::min(scale, data[i])) * 1LL * (dots.height() - 1) / scale);
        if (last) {
            int dx = x - last->x, dy = y - last->y;
            int steps = std::max(std::abs(dx), std::abs(dy));
            for (int k = 1; k < steps; ++k) {
                dots.point(last->x + int(std::round(double(dx) * k / steps)),
                           last->y + int(std::round(double(dy) * k / steps)));
            }
        }
        dots.point(x, y);
        last = Point{x, y};
    }
}
}  // namespace tui
```

When we encounter a negative number, `last.reset()` puts `last` back in the state it was in before we'd plotted any points. The `continue` that follows skips this reading and the loop variable `i` advances as usual. So we break the line without losing a step in time. Lose three readings in a row and the next point will land further away still.

::: warning Current can be negative too
We're assuming readings can only be nonnegative here, so we use `-1` for a missing reading. The code actually treats all negative numbers the same way. If you need to distinguish a charging battery from a discharging one, or plot temperatures below zero, you'll have to store whether you got a measurement separately, perhaps by changing the sample type to `std::optional<int>`. The vertical axis will need room for negative values too. Don't forget to exclude missing entries from both the sum and the count when calculating a mean.
:::

## Why divide by six horizontally

Let's find space for those seven readings. I've given them 17 columns by 4 rows of characters. In Braille dots that's 34 across and 16 down. Following our canvas convention, the top left is `(0, 0)` and the bottom right is `(33, 15)`.

Follow the top row from the first dot to the last and you can take 33 steps. Seven sample slots including both ends span six time intervals, so the reading at index `i` should go at `i × 33 / 6`. Keeping the integer part gives us 0, 5, 11, 16, 22, 27, and 33. That 16 in the middle is exactly the position we're leaving empty this time. With just one reading we have no intervals to divide by, so we've chosen to put it at the far left.

Vertically, 10 mA is full scale and should go at the very top, but the top row has coordinate 0. So we first subtract the reading from 10, then distribute the 15 steps. We plot values over the limit as 10 and draw nothing if the supplied full scale is zero or less. It's the same calculation as [the scale for our bars](46-scale.md), except that this time the y-coordinate grows downward. The `1LL` in the expression works like the type conversion we used for the bars too. It makes the subsequent multiplication by the dot grid height use `long long`, so a large full scale won't leave us trying to fit the product into a 32-bit `int`.

Work out the first two readings. The 1 mA point falls at `(0, 13)` and 8 mA at `(5, 3)`. We only go 5 steps to the right but have to go 10 steps up. If we plotted just one dot for each column to the right, we'd miss every other row vertically. So `steps` takes the larger of the two step counts, 10 here. Halfway along, the horizontal displacement is 2.5 and the vertical one is −5. Under the C++23 rules for [std::round](https://en.cppreference.com/w/cpp/numeric/math/round.html), halfway cases round away from zero, so this step lands at `(3, 8)`.

That's **interpolation** here: using the two endpoints to work out which dots to light in between. We've already plotted both endpoints, so the loop fills in just the middle. If two readings happen to fall on the same dot, `steps` is 0 and we never enter the loop. Don't mistake one of those dots we filled in for an extra reading from the meter.

## Let the program check the middle of the plot

Replace `main.cpp` with the following program. We'll check only one column, but notice that we're passing 8 to `at`. Why didn't we write the 16 we just worked out?

```cpp
#include "plot/line.hpp"
#include <iostream>

int main() {
    tui::Canvas c(17, 4);
    tui::Dots dots(c, 0, 0, 17, 4);
    int samples[] = {1, 8, 5, -1, 7, 9, 2};
    tui::line(dots, samples, 10);
    std::cout << c.plain();
    for (int y = 0; y < 4; ++y)
        if (c.at(8, y).text != " ") return 1;
}
```

`at` looks up a character on the canvas. With zero-based column numbers, dot columns 16 and 17 both belong to character column 8. The last point to the left of the gap is at 11 and the first on the right is at 22, so character columns 6 through 10 should all be empty. Checking column 8 right in the middle is enough to catch a line crossing the gap.

Run this in the project root:

```bash
cmake -S . -B build
cmake --build build --parallel 2
./build/tui
```

![Two stretches of a Braille line plot in the terminal, with a clear gap between the third and fifth readings](../images/terminal/gap.png)

Trace rightward with your finger from the end of the line on the left and there's a definite blank stretch in the middle. Run `echo $?` immediately afterward. The original program exits with code 0. You can also run `ctest --test-dir build --output-on-failure` to check the two existing tests. It's `tui` itself that checks the middle column of the plot.

Now comment out only `last.reset()` and keep `continue`. Rebuild and run. Nobody plots the missing reading, but the 5 on the left stays in `last` until 7 arrives and joins the two sides. Check the exit code again. It's now 1. Remember to restore that line.

Here's another case that's easy to miss. Squeeze the plot down to a few columns and the two sides of the gap may end up in the same character, or even on the same dot. The program really didn't connect them, yet you may not be able to see there was a break. If I were using this to troubleshoot a device dropping offline, I'd also print the number of missed readings outside the plot so we don't have to enlarge a tiny chart to discover the problem.

Next we'll put this chart into [TinyMonitor](49-monitor.md). You'll see that we have to draw the same stretch of samples a second time on screen, this time with just one row of eighteen characters to work with.

Compare with the source: [`examples/lesson46.cpp`](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch08-monitor/examples/lesson46.cpp), [`plot/line.hpp`](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch08-monitor/plot/line.hpp).
