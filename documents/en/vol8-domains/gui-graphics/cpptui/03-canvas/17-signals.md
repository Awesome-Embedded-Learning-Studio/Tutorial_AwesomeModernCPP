---
title: "17 · Drawing Four Simulated Waveforms in a Terminal"
chapter: 3
order: 17
description: "Fit 16 half cycles into 34 columns, see where the SPI clock's two extra columns went, and read a byte from the MISO waveform."
tags: [host, cpp-modern, intermediate, 实战]
difficulty: intermediate
platform: host
cpp_standard: [23]
prerequisites: ["16 · Repainting After Color Changes, Wide Character Replacements, and Resizing"]
related: ["18 · Can a Program Receive Keystrokes Without Waiting for Enter"]
current_status:
  title: Work in progress
  detail: This early draft was written with an LLM. We’re sharing it now to get feedback.
  variant: polishing
translation:
  source: documents/vol8-domains/gui-graphics/cpptui/03-canvas/17-signals.md
  source_hash: bda11fe85157defd3930d5c2a10f30f89a79f4d6e24d22d57cc2e29d9bedfc28
  translated_at: '2026-12-29T06:12:58+00:00'
  engine: anthropic
  token_count: 1611
---

# 17 · Drawing Four Simulated Waveforms in a Terminal

Remember [the line we printed when we first set up the project](../01-terminal/02-first-line.md), `通道  3/4` (Channels 3/4)? If somebody had asked me then which channel I'd turned off, I couldn't have told them. The entire program had just two numbers, a 3 and a 4. We hadn't even given the channels names.

Now we can answer that. Take a look at this picture and count the clock cycles in the first row while you're there. The first low stretch on the left looks longer than the one next to it. Is the clock running unevenly?

![The waveform example in a 48-column terminal, with MOSI off and waveforms visible for the clock, receive, and chip select channels](../images/terminal/signals.png)

## Borrowing four wires

We'll borrow the [Serial Peripheral Interface (SPI)](https://www.analog.com/en/resources/analog-dialogue/articles/introduction-to-spi-interface.html) commonly found on microcontrollers to draw a little logic analyzer. If you have a board that reads a sensor over SPI, you can hook up a logic analyzer and watch the logic level on each wire change over time. No board needed here. The program generates its own signals.

From the controller's end, SCK is the clock the controller sends out, MOSI carries data out, and MISO brings data back from the peripheral. CS stands for chip select. We've chosen an active-low example. What we've turned off in the picture is the **display** of MOSI. That doesn't mean there's no data on the wire. Turn it on in a moment and you'll see what the controller sent.

I've set the left and right edges of the picture to cover the transfer of one byte. Eight clock cycles, each low first and then high, give us exactly sixteen half cycles. MISO sends `0x69`, or `01101001`, most significant bit first. Read the picture from left to right, one bit every two half cycles. When two 1s occur in a row, the line stays high. You need the clock trace above to tell that two bits have gone by.

## Before drawing a line, ask which instant this column represents

The picture is 48 columns wide. The names and the gap to their right take 14, leaving 34. Give each half cycle two columns and after sixteen half cycles you'll have two columns left at the far right. Give them both to the last half cycle? That last stretch would be twice as long as the earlier ones.

I like to work this one backward. Given column `x`, which half cycle on the time axis does it fall in? Number the waveform columns 0 through 33 from left to right. Multiply `x` by 16, divide by 34, and keep just the integer part. Now 0, 1, and 2 all fall in half cycle 0, and we don't switch to half cycle 1 until column 3. Try plugging in 17, 18, and 19. They all squeeze into the same half cycle, too.

Choosing a value from a continuous time axis for each column is a very simple form of sampling. When a graphics library draws a line using a finite number of pixels, it also has to choose which positions to color. We have only two rows available vertically, which makes that part easy. Draw high on top and low underneath. In `~/my-tui`, create `wave.hpp` next to `main.cpp`:

```cpp
#pragma once
#include "base/canvas.hpp"
#include "base/status.hpp"
#include <array>

namespace tui {
inline constexpr std::array<std::string_view, 4> names{"SCK 时钟", "MOSI 发送", "MISO 接收",
                                                       "CS 片选"};

inline void wave(Canvas& c, int left, int row, int channel, int ink) {
    constexpr std::array<unsigned, 4> data{0, 0xb2, 0x69, 0};
    const int span = c.cols() - left;
    if (span < 16) return;
    bool last = channel == 3;
    for (int x = 0; x < span; ++x) {
        int half = x * 16 / span;
        bool high = channel == 0 ? half % 2 != 0 : (data.at(channel) >> (7 - half / 2)) & 1U;
        if (high == last) {
            c.put(left + x, row + (high ? 0 : 1), "─", ink);
        } else {
            c.put(left + x, row, high ? "┌" : "┐", ink);
            c.put(left + x, row + 1, high ? "┘" : "└", ink);
        }
        last = high;
    }
}
}  // namespace tui
```

Here `x` is the column number within the waveform. We still need to add `left` to get its position on the canvas. That way, if you widen the channel name panel later, all you need to tell `wave` is which column to start drawing in. All four channels share the same time axis. If `span` is less than 16, we skip drawing. We can't give even one column to each half cycle at that width, and some transitions would vanish from the picture.

The first number in `data` is 0, so how does SCK still alternate between high and low? When `channel == 0`, we don't consult the table at all. We use whether `half` is odd or even directly. On the other channels, every pair of half cycles shares a bit. `half / 2` runs from 0 to 7. Subtract it from 7 and we read from the most significant bit down to the least significant. Chip select is 0 throughout, but `last` starts high, so we get a falling edge in the very first column.

For a rising edge, follow the low level from the bottom left, turn upward at `┘`, then turn right at `┌` in the same column above it. Now you're at the high level. Trace a falling edge through `┐` and `└` in the same way. In the remaining columns, put just a segment of `─` on one row and leave the other blank.

::: warning Don't use an extra column in the picture to measure time
A half cycle doesn't get longer just because it gets an extra column horizontally. The far right of the picture still ends on the final high half cycle. We haven't drawn the clock returning low or chip select being released. This is a diagram of evenly spaced simulated data, with no sampling times from a real device.
:::

## Which row gets the channel name

Replace `main.cpp` with the following. We can use the canvas and status line function under `base/` as they are.

```cpp
#include "wave.hpp"
#include <iostream>

int main() {
    tui::Canvas c(48, 13);
    c.put(0, 0, status(3, 4));
    for (int i = 0; i < 4; ++i) {
        int y = 1 + 3 * i;
        c.put(0, y, tui::names[i]);
        if (i == 1) c.put(14, y, "通道已关闭");
        else tui::wave(c, 14, y, i, 36);
    }
    std::cout << c.plain();
}
```

Reserve row 0 for the global function `status` from `base/status.hpp`. Starting at row 1, put a channel name from `names` every three rows. The name shares a row with the high level. Draw the low level on the next row, then leave a blank row so nobody mistakes one channel's low level for the next one's high level. Four channels take 12 rows, or 13 including the status line.

You may have spotted something missing. What happened to [the differential renderer](./16-repaint.md) we spent so much effort writing? Right now we just want to recognize the waveforms, so `plain()` is enough. We can also save standard output directly for comparison without having to account for terminal colors and cursor positions. We haven't added command-line options to the program yet.

Make the terminal at least 48 columns wide, then compile and run in `~/my-tui`:

```bash
cmake -S . -B build
cmake --build build --parallel 2
ctest --test-dir build --output-on-failure
./build/tui
```

<details>
<summary>Want to compare the earlier build log and text tests?</summary>

```text
[ 83%] Linking CXX executable tui
[100%] Linking CXX executable text_test
```

```text
100% tests passed out of 2
```

</details>

Compare this output with the picture at the start. Count eight rising edges along SCK. MISO reads `01101001`, and CS turns downward just once at the start. If the two corners of a single rising edge are out of alignment, go back and check [the column widths your terminal actually draws](../02-text/11-width-probe.md). We're assuming each line-drawing symbol takes one column.

Now change the canvas width from 48 to 46, rebuild, and run. That leaves exactly 32 columns for the waveforms. Switch back to 48 and look at the first and ninth half cycles of SCK. Each of those low stretches gets one extra column. Now we can tell whether those two long stretches came from the clock or from the way we drew it.

## Why it still says 3/4 after we turn on MOSI

Now replace the two lines with `if (i == 1)` and `else` in `main.cpp` with this one statement. Leave everything else alone for now:

```cpp
        tui::wave(c, 14, y, i, 36);
```

Rebuild and run. MOSI turns upward in the very first column. Read it as we read MISO and you should get `10110010`, the `0xb2` in `data`. But look up. We've drawn all four channels and the top still says `通道  3/4`.

Right, back we go to change `status(3, 4)` to `status(4, 4)`. We have to edit two places to turn a channel off and two places to turn one on. Once users can toggle channels with the space bar whenever they like, who's going to change those numbers for them? When we [give each signal its own switch](../05-scope/24-channels.md), we'll let the program do the counting.

After the experiment, restore the branch and the status line, recompile, and compare with [`main.cpp`](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch03-canvas/main.cpp) and [`wave.hpp`](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch03-canvas/wave.hpp) in the reference project. Right now we have a more urgent problem. The program exits the instant it's finished drawing. We need to [give it a chance to hear you press the space bar](../04-events/18-input-mode.md).
