---
title: "22 · What the Program Does When Nobody Presses a Key"
chapter: 4
order: 22
description: "How does the program know to redraw when you resize the window without pressing a key? We'll use half an arrow key sequence and an Enter counter to work out how long the event loop should wait and what to handle first."
tags: [host, cpp-modern, intermediate, 实战]
difficulty: intermediate
platform: host
cpp_standard: [23]
prerequisites: ["21 · Which Canvas Cell Did the Mouse Click"]
related: ["23 · Saving a Single Frame of the Interface as Plain Text"]
current_status:
  title: Work in progress
  detail: This early draft was written with an LLM. We’re sharing it now to get feedback.
  variant: polishing
translation:
  source: documents/vol8-domains/gui-graphics/cpptui/04-events/22-loop.md
  source_hash: 29cfe4279328f0464f7acad38f9968fe7ad0e43810741c921d98c944788eaa46
  translated_at: '2026-12-29T06:17:39+00:00'
  engine: anthropic
  token_count: 2698
---

# 22 · What the Program Does When Nobody Presses a Key

Last time we [drew plus signs in the terminal with the mouse](./21-mouse.md). I'd like to add a line in the top left telling you how many columns and rows the window has. Widen the window a little and the numbers should change along with it. Where would you put the code that checks the size?

After `read(0, &byte, 1)`? Take your hands off the keyboard and drag just the outer edge of the terminal window. You're dragging the window, not drawing plus signs in the terminal's text area. Who's going to send that `read` a byte?

Before `read`, then? That does get the first picture right. Too bad the next one still has to wait for a keypress.

Another old friend is waiting, too. The [decoder](./20-decoder.md) is holding on to a `1B` to give the rest of a possible arrow key sequence a little time to arrive. If the next `read` never returns, it'll never be able to hand over a lone Esc either.

## What if we skip the wait and just keep asking

Sure. Set the timeout on [poll](https://man7.org/linux/man-pages/man2/poll.2.html) to 0 and you'll know immediately whether there's any input. But suppose you leave the window alone and go get lunch. The loop will keep asking whether anything's happened on the keyboard, whether the window's changed, whether time's up. There's nothing to do, yet the processor can't take a break.

I'd like to get away with a bit less work. Suppose the next window check is due in 100 milliseconds, the decoder is going to give up waiting in 30 milliseconds, and the dashboard won't take its next reading for another 200 milliseconds. How long can we safely wait right now?

Just until the nearest deadline. Give `poll` a timeout of 30. If keyboard input comes in at the 5-millisecond mark, `poll` can return early. If nobody presses a key, when the timeout expires we've got that Esc to deal with. Sleep for a fixed 30 milliseconds instead and a key you press in the meantime has to wait for the sleep to finish. That's why I chose `poll` here.

## The window just got narrower and a key arrived, too

An Enter key arrives, so we tell the panel to add one to the count. The window changes size, so we notify the panel of that, too. Later, when it's time to sample, we'll notify it again. We treat occurrences like these as **events**. The code that repeatedly waits for them and hands them to the objects interested in handling them is the **event loop**. If you've written a Qt program, you may have seen `exec()` at the end of the entry point. [Qt's event loop](https://doc.qt.io/qt-6/qeventloop.html#exec) receives events from the window system and distributes them to widgets in the application. For now we have just one panel, which saves us the trouble of finding a widget.

But if we wake up to find the window has shrunk, Enter has been pressed, and a timer is due, how many times should we draw? Keep the demo below paused, put all these events in the same iteration, and step through them. At each step look at two things: the number stored in the panel and the number written on the screen. At which step do they start to differ?

<CppTuiLoop />

I deliver the size change first so later input won't use stale dimensions to work out positions. After handling all the input we can retrieve, we check whether the timer still needs to tick. The panel can change its state each time, but we ask it to draw just once at the start of the next iteration. So you can see the count go up before the screen has caught up. This demo slows down dispatch and drawing for you to watch. It doesn't simulate the timing of Linux `poll` in the browser.

## Let the application recognize what it received

Create a directory in `~/my-tui`. Keep the `terminal` and `base` directories and the CMake targets we wrote earlier. From here on, whenever we change the interface we can keep using the input-waiting code below.

```bash
mkdir -p app
```

Create `app/loop.hpp`. Write the next two blocks of code one after another into this one file. The first block leaves `namespace tui` open.

```cpp
#pragma once
#include "../base/paint.hpp"
#include "../terminal/decoder.hpp"
#include "../terminal/pointer.hpp"
#include "../terminal/session.hpp"
#include <algorithm>
#include <chrono>
#include <poll.h>
#include <sys/ioctl.h>

namespace tui {
struct Size {
    int cols, rows;
    bool operator==(const Size&) const = default;
};

inline Size screen() {
    winsize w{};
    if (ioctl(1, TIOCGWINSZ, &w) != 0) return {1, 1};
    return {std::clamp<int>(w.ws_col, 1, 512), std::clamp<int>(w.ws_row, 1, 512)};
}

struct Event {
    enum Kind { key, pointer, tick, resize } kind;
    std::string text{};
    Pointer mouse{};
};
```

`screen()` uses [TIOCGWINSZ](https://man7.org/linux/man-pages/man2/TIOCGWINSZ.2const.html) to ask the terminal connected to standard output for its dimensions. Remember that the canvas accepts neither 0 nor 513 columns? So we clamp the row and column counts we read to the range 1 through 512, falling back to the minimum 1×1 if the query fails. Like `Cell`, `Size` uses a defaulted comparison, so we can detect a change in either width or height.

You may have noticed that `Event` includes `resize` but no row or column counts. Why? We also need the window size when handling keyboard and mouse input, so I've made `Size` a separate second argument to `update`. Look at `kind` for the event itself. For keys, `text` carries the bytes we just decoded. For mouse events, `mouse` carries the action and position. A timer event (`tick`) only has to announce that it's here.

Here's the second half of `app/loop.hpp`. It's a bit long, so try following a lone Esc through it. The first `read` gets the Esc and the second `poll` times out. On which pass does it reach `view.update`?

```cpp
template <class View>
int interact(View& view) {
    using Clock = std::chrono::steady_clock;
    using namespace std::chrono_literals;
    auto session = Session::open();
    if (!session) {
        std::cerr << session.error() << '\n';
        return 1;
    }
    MouseMode mouse;
    Decoder decoder;
    Renderer renderer;
    Size size = screen();
    auto period = view.interval();
    auto due = Clock::now() + period;
    auto expire = Clock::time_point::max();
    bool dirty = true;
    for (;;) {
        if (dirty) {
            std::cout << renderer.draw(view.frame(size)) << std::flush;
            if (!std::cout) return 1;
            dirty = false;
        }
        if (period != view.interval()) {
            period = view.interval();
            due = Clock::now() + period;
        }
        auto wake = std::min(Clock::now() + 100ms, expire);
        if (period > 0ms) wake = std::min(wake, due);
        int ms = std::max(
            0, int(std::chrono::ceil<std::chrono::milliseconds>(wake - Clock::now()).count()));
        pollfd input{0, POLLIN, 0};
        int ready = poll(&input, 1, ms);
        if (ready < 0 && errno == EINTR) continue;
        if (ready < 0) return 1;
        if (ready > 0) {
            char buf[256];
            auto count = read(0, buf, sizeof buf);
            if (count <= 0) return count < 0 ? 1 : 0;
            decoder.push({buf, static_cast<std::size_t>(count)});
            expire = Clock::now() + 50ms;
        }
        if (auto next = screen(); next != size) {
            size = next;
            view.update(Event{Event::resize}, size);
            dirty = true;
        }
        while (auto part = decoder.pop(Clock::now() >= expire)) {
            if (*part == "\x03") return 0;
            auto p = pointer(*part);
            Event e = p ? Event{Event::pointer, {}, *p} : Event{Event::key, *part};
            if (!view.update(e, size)) return 0;
            dirty = true;
        }
        if (!decoder.pending()) expire = Clock::time_point::max();
        if (period > 0ms && period == view.interval() && Clock::now() >= due) {
            if (!view.update(Event{Event::tick}, size)) return 0;
            due = Clock::now() + period;
            dirty = true;
        }
    }
}
}  // namespace tui
```

## Save Esc for the next iteration

Suppose the application hasn't requested a timer and this `read` brings in just `1B`. As soon as it enters `decoder`, we set `expire` to 50 milliseconds from now. Until that time arrives, `pop(false)` leaves a lone Esc in the buffer. Since `pending()` is true, the end of the loop won't reset `expire` to `time_point::max()`.

On the next pass, `wake` takes the earlier of 100 milliseconds from now and the `expire` we just set. We use [C++11's `steady_clock`](https://en.cppreference.com/w/cpp/chrono/steady_clock.html) for timing. All we care about is the interval, regardless of whether somebody adjusts the clock on the desktop. `poll` takes an integer number of milliseconds, so we round any remaining fraction of a millisecond upward with [C++17's `chrono::ceil`](https://en.cppreference.com/w/cpp/chrono/duration/ceil.html). If we're already due, pass 0. Don't give it a negative number, which would make `poll` wait indefinitely.

This time there's no other input and `poll` returns 0 on timeout. Follow the code down. The program skips `read`, checks the size as usual, and only then does `pop(true)` hand over Esc. The buffer is empty, so we move `expire` back to the most distant time point. We won't have to wake up for it next time. If we'd read `[A` in the meantime, the wait would restart from the arrival of that new batch of bytes, but we could hand over the complete up arrow immediately without waiting out the 50 milliseconds.

::: warning Two zeros take different paths
A 0 from `poll` means the wait timed out and the program should continue. If `poll` reports activity on the descriptor and `read` then returns 0, this version treats that as end of input and exits. A positive return from `poll` can also indicate a hangup or error. The example waits on just one descriptor and tries to read directly without checking individual `revents` flags. If a signal interrupts `poll` we try again. Other wait errors and read errors return 1.
:::

## Can we press Enter twice and draw just once

Give it two carriage returns in the same batch of input. The `while` loop takes two items, so `view.update` runs twice. But both calls merely set `dirty` to `true` as far as drawing is concerned. That flag means “we need to take another look at the picture next time.” Only at the start of the next iteration does `view.frame` see the twice-incremented count. If the inputs arrive on separate iterations, the intermediate picture has a chance to appear.

We actually have two opportunities to save work here. If the window hasn't changed size and no event has gone to the application, `dirty` is false and we don't even need to build a canvas. If you press a key the application has no interest in, the loop still sets `dirty` to true and the application still returns a canvas. Fortunately the [renderer](../03-canvas/15-delta.md) has the previous frame. After a cell-by-cell comparison, it may still write no bytes at all.

There's another benefit to handling the timer after input. Suppose you've just pressed Pause. `view.interval()` has gone from a positive value to 0, so `period == view.interval()` at the end no longer holds and we won't get an extra tick at the old interval. If the interval hasn't changed and the deadline has arrived, we deliver just one `tick` and calculate the next `due` from the time we finish handling it. If drawing is slow, we don't make up every missed tick here. Counting `tick` events alone won't do if you need to calculate motion from actual elapsed time.

## Now it's the UI author's turn

Create `panel.hpp` in the project root next to `main.cpp`. All this little panel cares about is how many times you've pressed Enter. At last I don't have to write `poll` all over again inside it.

```cpp
#pragma once
#include "app/loop.hpp"

struct Panel {
    unsigned count = 0;
    std::chrono::milliseconds interval() const { return {}; }
    bool update(const tui::Event& e, tui::Size) {
        if (e.text == "\r") ++count;
        return e.text != "q" && e.text != "Q";
    }
    tui::Canvas frame(tui::Size size) const {
        tui::Canvas c(size.cols, size.rows);
        c.put(0, 0, std::format("{}x{} Enter={} Q 退出", size.cols, size.rows, count));
        return c;
    }
};
```

This panel's `interval()` returns zero milliseconds. It doesn't need `tick` yet. In raw mode here we recognize Enter by `\r`. `update` changes only `count`. The number doesn't go on the first line until `frame` redraws with the window dimensions. Count across `88x26 Enter=0`. The 0 is in the 13th column from the left, canvas index 12. If the row count is a single digit, is the number still in that column?

A return value of `false` from `update` means the panel wants to exit. Look back through the loop. It checks the return value when dispatching key, mouse, and timer events, but not for `resize`. So in this version, handling a resize event can't make the program exit. The loop recognizes `\x03` for `Ctrl+C` even earlier and never gives it to the panel. Replace `main.cpp` with these lines:

```cpp
#include "panel.hpp"

int main() {
    Panel panel;
    return tui::interact(panel);
}
```

Remember our opening discussion about where the interface should put `read`? Look at `main` now. Once it hands the panel to `interact`, it just waits for the call to return. When we switch to a waveform display later, we can keep the very same loop as long as the new interface tells it how often to send a reminder, how to handle an event, and what canvas to use when it's time to draw.

## Leave it alone for thirteen seconds

Compile in `~/my-tui`:

```bash
cmake -S . -B build
cmake --build build --parallel 2
ctest --test-dir build --output-on-failure
```

<details>
<summary>The panel builds and both original tests still pass</summary>

```text
[ 66%] Building CXX object CMakeFiles/text_test.dir/text_test.cpp.o
[100%] Built target tui
```

```text
100% tests passed out of 2
```

</details>

Try a case where we can't open a session. With standard input coming from `/dev/null`, `Session::open` can't read the terminal attributes:

```bash
./build/tui </dev/null
```

```text
需要交互终端
```

Now remove the redirection and run `./build/tui`. I shrank the window to 36 columns and 4 rows and pressed Enter twice in quick succession. You can also type `stty size` at the command line first and start the panel without resizing the window. Notice whether `stty` reports rows or columns first.

![A 36-column, 4-row interactive window with the panel showing `36x4 Enter=2 Q 退出` (Q to quit) after two presses of Enter](../images/terminal/event-loop.png)

Let's try some different dimensions, this time with a replay in a pseudoterminal. There's no need to drag your window to exactly the same size.

The window starts at 88×26. Two presses of Enter take the count from 0 to 2. Shrink it to 60×12 and enlarge it to 92×28. The size changes twice but the count stays at 2. For the next 13 whole seconds we don't give it a single byte. Press Enter again and the count reaches 3. If we'd treated a `poll` timeout as end of input, the shell would have received that last Enter instead. Press `q` to exit and the terminal settings are restored.

Try temporarily changing `100ms` in `interact` to `1000ms`. Recompile and run, then drag the window without pressing a key and see how long it takes to catch up. Now press Enter as you drag. Why does it keep up better? Every time `poll` returns because of input, we check the size, too. The 100 milliseconds here is only an upper bound on the wait we request in a single call. Scheduling, input handling, and drawing all take time. Nobody guarantees a check exactly every 100 milliseconds. Linux also notifies the foreground process group when the window changes size (`SIGWINCH`). I chose to query the size ourselves to keep signal handling to a minimum, at the cost of waking up periodically even when idle.

Change it back to `100ms`, then have `Panel::interval()` return `std::chrono::milliseconds(500)` and add `if (e.kind == tui::Event::tick) ++count;` to `update`. Now the number will advance on its own even if you don't press Enter. Restore the original `Panel` when you're done. Next we'll need the screen with the initial count of 0 to [save a plain text copy](./23-preview.md).

In the reference project, the complete loop is in [`app/loop.hpp`](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch04-events/app/loop.hpp), with the panel and entry point in [`panel.hpp`](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch04-events/panel.hpp) and [`examples/lesson21.cpp`](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch04-events/examples/lesson21.cpp) respectively.

## References

- [termios(3) — Linux man page](https://man7.org/linux/man-pages/man3/termios.3.html)
- [poll(2) — Linux man page](https://man7.org/linux/man-pages/man2/poll.2.html)
- [Xterm control sequences](https://invisible-island.net/xterm/ctlseqs/ctlseqs.html)
- [std::chrono::steady_clock — cppreference](https://en.cppreference.com/w/cpp/chrono/steady_clock)
