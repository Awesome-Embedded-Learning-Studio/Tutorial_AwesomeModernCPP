---
title: "44 · Two Redraws: How Far Should the Spinner Turn"
chapter: 8
order: 44
description: "We'll write a spinner to show while we wait for a reading, then follow the event loop to see how redraws, timer notifications, and animation progress relate."
tags: [host, cpp-modern, intermediate, 实战]
difficulty: intermediate
platform: host
cpp_standard: [23]
prerequisites: ["43 · Which Lines Can We Remove from the Form"]
related: ["45 · Ten Samples a Second: How Many Points on a One-Second Curve"]
current_status:
  title: Work in progress
  detail: This early draft was written with an LLM. We’re sharing it now to get feedback.
  variant: polishing
translation:
  source: documents/vol8-domains/gui-graphics/cpptui/08-monitor/44-tick.md
  source_hash: 7a610367b24909f308e791e38a5515cfc28b8958264faa2d4520fbe8f203d0c4
  translated_at: '2026-12-29T06:16:17+00:00'
  engine: anthropic
  token_count: 1385
---

# 44 · Two Redraws: How Far Should the Spinner Turn

Remember the progress bar at the bottom of the [TinyBoard form](../07-board/43-whitespace.md)? Once you confirmed, it advanced 5% every so often. When it reached 100%, the simulator had saved the configuration.

Now I'd like to hook up an ammeter to this board. The program has opened the serial port and is waiting for the meter to send its first reading. What percentage should the progress bar show at this point?

I don't know either. For all we know, nobody's plugged the cable in.

Let's just say “Waiting for samples” and put a little rotating stick beside it. Seeing it turn at least tells you the UI is still working. Whether we're talking to the meter is more than that little stick can vouch for. Today we won't even need a serial port. Let's write a standalone program to put together those few frames of waiting animation.

## What if dragging the window sets the needle racing

Write a vertical bar, a slash, a dash, and a backslash in turn in the same spot and you'll see it spin. How about just advancing the index by one every time I finish drawing?

Look through the [event loop](../04-events/22-loop.md) you wrote and find the call to `view.frame(size)` in `app/loop.hpp`. There's an `if (dirty)` above it. Here `dirty` is a redraw flag. It means what we drew last time might be out of date. A terminal resize calls for a redraw. When the keyboard sends an ordinary key, even one the program doesn't recognize at all, the loop sets the flag as long as we don't quit.

That means you can speed up the needle just by dragging the terminal border around. Conversely, if the program hasn't requested timer notifications and you take your hands off the keyboard, the loop still wakes up every so often to check the size, but if it hasn't changed, there's no need to call `frame` again. The waiting animation stops spinning just when you're sitting there waiting.

Here's something even more interesting. The loop uses `while` to drain the complete inputs the decoder has assembled. If one read brings in two keystrokes, `update` can run twice in a row. Set `dirty` twice and you still have just one `true`. We only draw once, back at the top of the loop. Combining several redraw requests is common in GUIs. Compare [QWidget::paintEvent](https://doc.qt.io/qt-6/qwidget.html#paintEvent) in Qt 6. If we used the number of draws to keep time, even how many bytes the program happened to read from the terminal at once could affect the speed.

## The needle needs a signal that it's time to move

Create `spinner.hpp` in `~/my-tui`, next to `main.cpp`. Below, `phase` tells us which character to draw right now. See how many places in all of `Spinner` can change it.

```cpp
#pragma once
#include "app/run.hpp"

struct Spinner {
    int phase = 0;
    int delay = 200;
    std::chrono::milliseconds interval() const { return std::chrono::milliseconds(delay); }
    bool update(const tui::Event& e, tui::Size) {
        if (e.kind == tui::Event::tick) phase = (phase + 1) % 4;
        if (e.text == " ") delay = delay == 200 ? 600 : 200;
        return e.text != "q" && e.text != "Q";
    }
    tui::Canvas frame(tui::Size s) const {
        tui::Canvas c(s.cols, s.rows);
        c.put(0, 0, std::format("{} 等待采样  {} ms", "|/-\\"[phase], delay));
        c.put(0, 2, "空格换速度  Q 退出");
        return c;
    }
};
```

Only when `update` receives `tui::Event::tick` does `phase` advance from 0 to 1, then 2 and 3, wrapping back to 0 on the next remainder modulo 4. `frame` uses that index to look up a character. Ask twice in succession and it'll draw twice from exactly the same state.

Who sends that `tick`? Back in `interact`, the loop asks `view.interval()` for a time interval, `period`, right at the start. The first time we ask, `Spinner` answers 200 milliseconds. The loop reads the clock, adds 200 milliseconds to the current time, and saves that as `due`, the next time it should notify the view. If a key comes in along the way, `poll` can return early. The loop handles the key, then checks whether we've reached `due`.

If you press the space bar, the number in the title can change to 600 immediately. The needle needn't turn for that. Because the interval has changed, `period == view.interval()` at the end of the loop is false and we don't send the notification originally scheduled. Only on the next pass, when the loop notices the change of interval, do we recompute `due` with the new interval. Try tapping the space bar repeatedly, each time just before the next step, and see whether the needle can still move.

::: warning Do five steps of the spinner mean a second has passed
Not even if we stick to the 200-millisecond setting throughout. Suppose outputting this frame takes so long we miss two notification times. This loop sends just one `tick` and starts timing again from that point. If I were drawing a clock to tell time, I'd get the actual time when drawing it. Qt's [analog clock example](https://doc.qt.io/qt-6/qtwidgets-widgets-analogclock-example.html) makes a good comparison. The timer asks the window to redraw, but the angles of the hands depend on what time it is now.
:::

Replace the entry point in `main.cpp` that used to launch the form. `tui::run` is still the one you wrote:

```cpp
#include "spinner.hpp"

int main(int argc, char** argv) {
    Spinner spinner;
    return tui::run(spinner, argc, argv);
}
```

## Why there's just a vertical bar

Configure and build the program in the project directory:

```bash
cmake -S . -B build
cmake --build build --parallel 2
```

Run `./build/tui --plain 32 4` and look at the character to the left of `等待采样` (“Waiting for samples”).

![A 32-column, 4-row preview of the spinner in the terminal. The first frame shows a vertical bar with 200 ms beside it](../images/terminal/tick.png)

Run it ten more times and it's still a vertical bar. Each run creates a new `Spinner`, and the code for `--plain` in `app/run.hpp` asks it for just one frame, prints it, and exits. What if we ask **the same object** twice?

You can temporarily replace the `return tui::run(...)` line in `main` with these lines, keeping `Spinner spinner` above it. Draw twice, then send a `tick` yourself. No need to sit watching the clock.

```cpp
    const tui::Size size{32, 4};
    auto first = spinner.frame(size).plain();
    if (first != spinner.frame(size).plain()) return 1;
    spinner.update({tui::Event::tick}, size);
    return spinner.frame(size).at(0, 0).text == "/" ? 0 : 2;
```

Rebuild with `cmake --build build --target tui`, run `./build/tui`, and type `echo $?` immediately afterward. A 1 means the two consecutive pictures differed. A 2 means we didn't get a slash in the top-left corner after the notification. Only if both checks give the expected results do we return 0.

Restore the version of `main` above that calls `tui::run`, rebuild, and run `./build/tui` again. Switch to 600 milliseconds with the space bar and tap `a` a few times before the needle moves. If you temporarily remove the condition that checks `e.kind` in `update` and let every event advance `phase`, those same taps on `a` can speed it up. Remember to restore the condition when you're done and press `Q` to quit.

Now suppose the ammeter finally starts sending data, one reading every 100 milliseconds. I'd like to fill the whole chart with the second just gone by. From the left edge to the right, [how many readings do we need](45-samples.md)?

Compare with the source: [`examples/lesson42.cpp`](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch08-monitor/examples/lesson42.cpp), [`spinner.hpp`](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch08-monitor/spinner.hpp), [timer notifications in the event loop](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch08-monitor/app/loop.hpp).
