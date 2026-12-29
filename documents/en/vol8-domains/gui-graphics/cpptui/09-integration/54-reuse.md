---
title: "54 · Borrowing the Dashboard's Drawing Code for the Configurator"
chapter: 9
order: 54
description: "Have TinyBoard plot the sampling frequencies from the last sixteen configurations applied. If we move the slider back before the progress bar finishes, which number should the little chart record?"
tags: [host, cpp-modern, intermediate, 实战]
difficulty: intermediate
platform: host
cpp_standard: [23]
prerequisites: ["53 · Turning an Interaction into a Repeatable Test"]
related: ["55 · Writing a Build Task Viewer with Our Own Framework"]
current_status:
  title: Work in progress
  detail: This early draft was written with an LLM. We’re sharing it now to get feedback.
  variant: polishing
translation:
  source: documents/vol8-domains/gui-graphics/cpptui/09-integration/54-reuse.md
  source_hash: cf9b8d5646d534388169aa26076a3ac85c43b2e25dfe839c5388e1f276283e8b
  translated_at: '2026-12-29T06:25:14+00:00'
  engine: anthropic
  token_count: 1888
---

# 54 · Borrowing the Dashboard's Drawing Code for the Configurator

Let's bring back the [simulated configurator](../07-board/42-snapshot.md). Set the sampling frequency to 101 Hz, preview it, and press Enter to confirm. Now, while the progress bar is still moving, quickly drag the slider all the way to the left. Once the operation finishes, click `记录` (Log). What should it say?

101 Hz. That's the value you agreed to apply. The 1 Hz now on the screen will have to wait until next time.

I'd like to add a row of little bars below the progress bar, drawing one more on the right each time we finish applying a configuration. We clearly have to wait for the operation to finish before adding a bar. But if we wait until then to ask the slider for its value, we'll draw the very first bar too short.

## Borrow that row of little blocks from the dashboard

Hold off on changing the configurator. Open `monitor.hpp` and look for this line near the end of `Monitor::frame`:

```cpp
c.put(s.cols - 21, i * 3 + 2, tui::bars(thin, 0, 100));
```

The loop above it picked 18 numbers from a series of samples and put them in `thin`. Looking at just this one line, can you tell whether it's plotting current or temperature? Even the unit is in `labels[i]` on the previous line. `bars` doesn't need to worry about it.

When we [wrote this function](../08-monitor/46-scale.md), all we asked the caller for was a sequence of integers, a lower bound, and an upper bound. Give it a series of sampling frequencies and change the range to 1 through 101, and it's ready to go. But look across the chart. On the dashboard, two adjacent cells represent two samples taken over a period of time. On the configurator, who knows how much time separates two adjacent cells? Try it once today and again an hour later and those two bars will still be side by side. That's why I labeled this row `已应用的频率` (Applied frequencies) and left off the time axis.

One more thing. Should we use the minimum and maximum values in the current history to set the range? Suppose the first two settings are 20 Hz and 21 Hz. Draw them that way and one bar is the shortest possible and the other the tallest. Now a third setting of 101 Hz comes along, and the bar that was tallest suddenly shrinks. I want you to see how far you moved the slider each time, so we'll use the slider's own range here.

## When it's time to record the reading, it's too early to draw it

Create `history_board.hpp` in `~/my-tui`. Try covering up `frame` below with your hand and see whether the top half answers our opening question.

```cpp
#pragma once
#include "board.hpp"
#include "plot/bars.hpp"

struct HistoryBoard : TinyBoard {
    std::vector<int> rates;
    int chosen = 0;

    bool update(const tui::Event& e, tui::Size s) {
        bool was_busy = busy;
        bool keep = TinyBoard::update(e, s);
        if (!was_busy && busy) chosen = rate.value + 1;
        if (was_busy && !busy) {
            rates.push_back(chosen);
            if (rates.size() > 16) rates.erase(rates.begin());
        }
        return keep;
    }
    tui::Canvas frame(tui::Size s) const {
        auto c = TinyBoard::frame(s);
        if (fits(s) && layer == none) {
            c.put(2, 20, "已应用的频率 1..101 Hz  " + tui::bars(rates, 1, 101));
        }
        return c;
    }
};
```

We look at `busy` once before and once after `TinyBoard::update`. If we were idle going in and busy coming out, we've just confirmed a configuration. Slider positions run from 0 to 100, so we add 1 to the value we store in `chosen`. We can ask the slider directly here because [while the confirmation dialog is open](../07-board/40-modal.md), the form underneath doesn't receive your attempts to move the slider. At the instant you confirm, the number on the slider still matches the one you just previewed.

Only when we find ourselves busy going in and idle coming out do we append `chosen` to the end of `rates`. If that gives us more than 16 bars, we remove the oldest one. If you press Esc to close the preview, `busy` never changes, so of course that attempt doesn't appear in the history.

What if I dropped the `const` after `frame`, moved the lines that append a record into it, and added a bar whenever `percent == 100`? Let the progress bar reach the end, then slowly press Tab a few times. Every change of focus calls for a redraw, but progress is still at 100. Apply just one configuration and you can get a whole row of identical bars. A GUI framework can ask you to draw again at any time. We can't take a redraw to mean another job has just finished.

Here `frame` just gets the original canvas and adds this row at `y = 20` only if the window is at least 68 columns wide and 24 rows high and no pop-up covers the form. `TinyBoard` still draws the progress bar at `y = 19`. Replace `main.cpp` with the following lines to connect the new interface to the original event loop.

```cpp
#include "history_board.hpp"

int main(int argc, char** argv) {
    HistoryBoard board;
    return tui::run(board, argc, argv);
}
```

```bash
cmake --build build --parallel 2
./build/tui --plain 68 24
```

Look below the progress bar. There isn't a single bar after `已应用的频率 1..101 Hz`. The form already says 21 Hz, but we haven't agreed to apply that to the simulator yet.

Run `./build/tui`. Focus starts on the target chip. Press Tab three times to pass USART and SPI and reach the sampling frequency, then press `→` once to change 21 Hz to 22 Hz. Press Tab once more to reach Preview and press Enter twice. When I tried this in a pseudoterminal 68 columns wide and 24 rows high, a `▂` appeared after the frequency label once progress reached the end. I pressed `q` to exit. The program returned 0 and restored the terminal settings.

![TinyBoard shows a sampling frequency of 22 Hz, the progress bar has reached 100%, and a short bar appears after the Applied frequencies label](../images/terminal/history.png)

## Does drawing the right bar mean we recorded the right frequency

Put the following `history_test.cpp` alongside `history_board.hpp`. At the start of the article I rushed you into dragging the slider all the way to the end. This time we'll use [event replay](./53-replay.md), so it's fine if you're a little slow on the draw.

```cpp
#include "history_board.hpp"

int main() {
    HistoryBoard board;
    tui::Size size{68, 24};
    for (int v : {0, 50, 100}) {
        board.rate.value = v;
        board.focus = Form::preview;
        board.update({tui::Event::key, "\r"}, size);
        board.update({tui::Event::key, "\r"}, size);
        board.rate.value = 9;
        for (int i = 0; i < 20; ++i) board.update({tui::Event::tick}, size);
    }
    auto text = board.frame(size).plain();
    std::cout << tui::bars(board.rates, 1, 101) << '\n';
    return text.contains("▁▄█") ? 0 : 1;
}
```

The three previews use 1, 51, and 101 Hz respectively. Immediately after each confirmation, move the slider to 9, which means 10 Hz, and only then let the operation finish. Add a separate target for this test at the end of `CMakeLists.txt`:

```cmake
add_executable(history_test history_test.cpp)
target_link_libraries(history_test PRIVATE base)
```

```bash
cmake -S . -B build
cmake --build build --target history_test
./build/history_test
echo $?
```

Here's the line the program itself prints:

```text
▁▄█
```

What it prints is the result of drawing the chart again from `rates`, but the return value checks whether those three characters appear in the complete picture. If you comment out the `c.put(2, 20, ...)` line, the chart printed on its own is still there, but it's gone from the picture. The exit status should change to 1. Restore that line when you're done.

Now look at the middle bar. Replace `50` in the loop with `60` and the actual frequency becomes 61 Hz. After rebuilding and running, I got `▁▅█` and the original check returned 1. But what if we change it to just `51` instead?

Open [bars.hpp](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch09-integration/plot/bars.hpp). There are eight levels from the lowest `▁` to the highest `█`. The index for 51 Hz is 3, calculated as `50 × 7 ÷ 100`. For 52 Hz the calculation becomes `51 × 7 ÷ 100`, and the integer part is still 3. The change from 21 Hz to 22 Hz you just made works the same way. Both produce `▂`. That's **quantization**: we use a limited number of heights to represent a larger set of readings, so naturally some different values look identical. <RefLink :id="1" preview="We're using C++23 integer division here, which discards the fractional part of the quotient." />

So if I were worried about recording a reading 1 Hz off, I'd first restore `{0, 50, 100}` and add this line immediately before `auto text`:

```cpp
    if (board.rates != std::vector<int>{1, 51, 101}) return 2;
```

This time change the middle slider position to 51. Even if the bar looks the same, the second reading of 52 no longer matches 51. Change the position back to 50 afterward. Comparing two `vector` objects directly here checks the number of records and their order as well. <RefLink :id="2" preview="Two vectors compare equal only if their lengths match and the elements at corresponding positions compare equal." />

You could also temporarily remove the check we just added, apply seventeen configurations in a row, and give the first two different frequencies. See whether the first entry left in the history was originally the second. A program that sends only three can't tell us whether we got the limit right.

::: warning Before connecting to a device, ask why it stopped being busy
Right now `TinyBoard` clears `busy` only when progress reaches 100. Later, if writes to the device can time out or we let users cancel partway through, either of those can make it idle, too. I'd have the code writing to the device report explicitly which configuration succeeded and let the history chart accept only successful records. Keep guessing from changes in `busy` and we'll end up plotting frequencies we never wrote to the device.
:::

Compare your code with [history_board.hpp](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch09-integration/history_board.hpp), [main.cpp](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch09-integration/main.cpp), and [history_test.cpp](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch09-integration/history_test.cpp). In your own project we just added a build target without an `add_test`, so besides the original six CTest tests you'll need to run `history_test` separately. The reference project in the repository already registers it as `ui.history`.

At this point even the configurator can borrow the bar-drawing function. Yet `HistoryBoard` needs to know when `TinyBoard` changes `busy` and which row it draws the progress bar on. Let's switch to a program with no form at all, [write a build task viewer](./55-task-viewer.md), and see what we can bring along from the original project this time.

<ReferenceCard title="References">
  <ReferenceItem :id="1" author="cppreference" title="Arithmetic operators · Multiplicative operators" url="https://en.cppreference.com/w/cpp/language/operator_arithmetic.html#Multiplicative_operators" />
  <ReferenceItem :id="2" author="cppreference" title="std::vector · Comparisons" url="https://en.cppreference.com/w/cpp/container/vector/operator_cmp.html" />
</ReferenceCard>
