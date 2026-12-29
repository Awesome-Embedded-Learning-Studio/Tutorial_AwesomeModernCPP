---
title: "46 · Why the Same Samples Look Different on Two Charts"
chapter: 8
order: 46
description: "We'll draw a 400 mA peak on two scales, then advance the time window to see when the plot and the statistics should each change."
tags: [host, cpp-modern, intermediate, 实战]
difficulty: intermediate
platform: host
cpp_standard: [23]
prerequisites: ["45 · Ten Samples a Second: How Many Points on a One-Second Curve"]
related: ["47 · Drawing Eight Dots in One Braille Character"]
current_status:
  title: Work in progress
  detail: This early draft was written with an LLM. We’re sharing it now to get feedback.
  variant: polishing
translation:
  source: documents/vol8-domains/gui-graphics/cpptui/08-monitor/46-scale.md
  source_hash: d7410e1e7a0701ba47b16cd6a6778fac5b2c9d582d863e17dc9adcf7f933a103
  translated_at: '2026-12-29T06:16:17+00:00'
  engine: anthropic
  token_count: 1421
---

# 46 · Why the Same Samples Look Different on Two Charts

Cover the numbers on the left of the picture below with your hand and look just at the bar in the middle. If someone posted these two charts in a group chat and asked whether the current fluctuated much less after switching power supplies, would you venture an answer?

![The same second of current readings with two vertical scales. The peak on the upper chart is just one level above its neighbors, while on the lower chart it jumps from the lowest level to full height](../images/lesson44-scale.png)

I didn't change the power supply. I couldn't even be bothered to change the array. Ten of the eleven values are 200 mA and the one in the middle is 400 mA. Take your hand away. Where does the vertical axis on the lower chart start?

## Even the shortest bar is 200 mA

If the question is “How much headroom do we have before we hit the ammeter's 1 A limit?” I'd pick the upper chart. The scale starts at zero and 400 mA isn't even halfway there. If I'm debugging some code and want to see exactly when the current jumped from 200 mA to 400 mA, it stands out more clearly in the lower chart. Just don't use the heights of two bars in that lower chart to estimate how many times greater one current is than the other. At 200 mA we're already at the bottom edge of the plot.

A GUI chart widget needs to make a conversion here. You give it milliamps and what it has to work with is a height available for drawing. Subtract the lower limit from the reading, then divide by the difference between the upper and lower limits, and you know what fraction of that height the value reaches. If you're familiar with plotting on the web, take a look at D3's [linear scales](https://d3js.org/d3-scale/linear). They call the input interval the `domain` and the output interval the `range`.

Things get a little awkward in a terminal. I'd like to put a miniature chart for each of four channels on the right of the dashboard. Each chart gets just one row of height. How do we draw a bar four tenths of a row high?

Look through Unicode's [block characters](https://www.unicode.org/charts/PDF/U2580.pdf). From `▁` through `█`, we have eight ready-made heights. Number those eight characters starting at 0 and the last one is 7. So after working out the fraction we multiply it by 7 and use the result as an index. **Even index 0 leaves a little mark.** Otherwise you might see blank space and think a reading was missing.

## Changing the vertical scale without touching the sampler

Back in `~/my-tui`, create a directory next to `main.cpp`:

```console
$ mkdir -p plot
```

Put this function in `plot/bars.hpp`. All it asks the caller for is a sequence of readings and two endpoints. We can plot data from [the sampler we wrote last time](45-samples.md) or just as easily use an array we put together ourselves.

```cpp
#pragma once
#include <algorithm>
#include <span>
#include <string>
#include <string_view>

namespace tui {
inline std::string bars(std::span<const int> data, int low, int high) {
    constexpr std::string_view levels[] = {"▁", "▂", "▃", "▄", "▅", "▆", "▇", "█"};
    std::string result;
    if (low >= high) return result;
    for (int v : data) {
        auto height = std::clamp(v, low, high) - static_cast<long long>(low);
        result += levels[height * 7 / (static_cast<long long>(high) - low)];
    }
    return result;
}
}  // namespace tui
```

Try plugging in 400. `400 × 7 / 1000` gives 2.8. Both operands of the division are integers here, so [integer division in C++23](https://en.cppreference.com/w/cpp/language/operator_arithmetic.html) gives us 2, corresponding to `▃`. A neighboring 200 works out to 1, corresponding to `▂`. One reading is twice the other, yet the characters are only one level apart. Mapping continuous heights to a finite set of levels like this is called **quantization**. Add 1 mA to 200 and the number changes, but the chart may not budge.

Now look at the other scale. `low` is 200 and `high` is 400. Subtract the lower limit from that original 200 and we're left with 0, while 400 lands exactly on index 7. That's where the difference between the two charts at the start comes from.

Those two `static_cast<long long>` expressions are there for a reason too. Suppose you later use this to plot readings that span a very wide range of positive and negative values. Even if both endpoints fit in a 32-bit `int` individually, their difference might not. So in the common environment we're using here, with 32-bit `int` and 64-bit `long long`, I widen one operand before subtracting. That leaves room to multiply by 7 afterward too. If we waited until after subtracting to convert, the subtraction itself might already have overflowed.

::: warning Drawing values beyond the scale
We're using C++23 here, and [std::clamp](https://en.cppreference.com/w/cpp/algorithm/clamp.html) has been around since C++17. It limits out-of-range values to the corresponding endpoint, so both 900 and 400 reach full height on the second chart. If you're relying on the display to spot readings beyond the limit, I'd mark them separately. You can't tell from a full bar alone. For `low >= high` we return an empty string right away. That avoids division by zero when the limits coincide and keeps us from passing a reversed range to `clamp`.
:::

## There's a 900 in the array, so why is the peak 400

Replace `main.cpp` with the following. I've deliberately put an extra reading of 900 mA before those eleven numbers. See if it can pull the mean up too.

```cpp
#include "plot/bars.hpp"
#include "probe.hpp"
#include <iostream>
#include <numeric>

int main() {
    Probe p;
    p.push(900);
    for (int i = 0; i <= 10; ++i) p.push(i == 5 ? 400 : 200);
    auto window = p.recent(1);
    std::cout << "  0..1000 mA  " << tui::bars(window, 0, 1000) << '\n';
    std::cout << "200..400  mA  " << tui::bars(window, 200, 400) << '\n';
    std::cout << "mean=" << std::accumulate(window.begin(), window.end(), 0.0) / window.size()
              << " peak=" << std::ranges::max(window) << " mA\n";
}
```

Run this in the project directory:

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

Total Test time (real) =   0.00 sec
```

The tests above still cover only the status line and text width. Run `./build/tui` separately and the terminal prints these three lines:

![Bar charts of the same samples over ranges of 0 to 1000 mA and 200 to 400 mA, with a mean of 218.182 mA and a peak of 400 mA](../images/terminal/scale.png)

Count from `p.push(900)` and you'll find twelve readings. `recent(1)` gave us only the last eleven, with the reading at `i == 5` right in the middle of those eleven. Ten 200s and one 400 add up to 2400. Divide by 11 and there's the mean above. `std::accumulate` and `std::ranges::max` both look at the same `window`. Neither ever saw the 900.

Now change just the upper limit in the first call to `bars` from 1000 to 100. Rebuild and every bar in the row reaches full height. Did the peak below change? Put the upper limit back, then replace `p.recent(1)` with `p.recent(2)`, leaving the scale alone this time. Two seconds could hold 21 points and we have only 12, so all of them come in. Only now does 900 count toward the peak, and the mean changes to `(2400 + 900) / 12 = 275` milliamps.

So even if you press Pause and not a single new reading comes in, changing the time window alone is reason enough for the statistics to change too. We'll come back and try this when we write the dashboard.

I'm not too happy with using `▁` through `█` for the main chart, though. For a thin line running from the bottom left to the top right I only wanted to light up the spots it passes through. Why has everything underneath filled in too? Let's try [characters that let us light eight positions independently](47-braille.md) instead.

Compare with the source: [`examples/lesson44.cpp`](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch08-monitor/examples/lesson44.cpp), [`plot/bars.hpp`](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch08-monitor/plot/bars.hpp).
