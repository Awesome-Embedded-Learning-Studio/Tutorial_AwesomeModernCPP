---
title: "42 · The Progress Bar Is Still Moving, but the Project Name Has Changed"
chapter: 7
order: 42
description: "From confirmation to the 20th tick, we'll trace the names kept by the form, Preview, and History and see who should have focus when the task finishes."
tags: [host, cpp-modern, intermediate, 实战]
difficulty: intermediate
platform: host
cpp_standard: [23]
prerequisites: ["41 · Who Handles Esc When We Move or Resize a Window"]
related: ["43 · Which Lines Can We Remove from the Form"]
current_status:
  title: Work in progress
  detail: This early draft was written with an LLM. We’re sharing it now to get feedback.
  variant: polishing
translation:
  source: documents/vol8-domains/gui-graphics/cpptui/07-board/42-snapshot.md
  source_hash: 339cfc4344ac7e95b5fdee108fe9a79e0b5b002770fbe7b98b45b9491f99a1c8
  translated_at: '2026-12-29T06:13:41+00:00'
  engine: anthropic
  token_count: 1662
---

# 42 · The Progress Bar Is Still Moving, but the Project Name Has Changed

Look at the top left. The project name is `Aq`. Now look a little further down and to the right. In the configuration I just asked TinyBoard to apply, the project is still called `温度记录仪` (“Temperature Logger”). How did both names end up in the same terminal window?

![Two names in one terminal: the form now says Aq, but History still has Temperature Logger F103C8 21Hz UART](../images/terminal/snapshot.png)

If you asked me what I'd be most worried about going wrong in this little program, I'd say that final lowercase `q` not making it into the name. Because that would very likely mean we'd quit the program altogether.

In the [version where we got the History window moving](./41-drag-window.md), pressing Enter to confirm set `accepted` to true. And then? Nobody took it any further. Today we'll let the program spend a few seconds pretending to apply a configuration and draw a progress bar under the buttons. While it's still moving, we'll replace the whole of `温度记录仪` with `A`. Once progress reaches 100%, keep your hand off the mouse and type a `q`.

## What if we wait until the end to ask the form for the name

The floating window labeled “Confirm configuration” already ran `pending = settings()` when it opened. When you press Enter, you're agreeing to the summary in front of you. If we call `settings()` again when progress reaches the end, the project will be called `A` by then. You never confirmed that new name, yet History will say we just applied a configuration to it.

This kind of bug has little to do with whether we've started another thread. As long as we allow user input between two reads of the form, we may get different results. A common approach in GUIs is to take a **snapshot**, keeping a separate copy of the data we need at a particular instant. What we save here is a string assembled from the fields that go into the configuration. We don't even save where the cursor is, much less take a screenshot.

Why not just use `pending` all the way to the end? I'm going to give you a chance to overwrite it. In a moment, while the configuration is still being applied, change the project name to `A` and click “Preview” again. You won't see a new dialog this time, but underneath, `Dialogs::update` has already written the new summary into `pending`.

So we need a copy for the task in progress too. Let's call it `applying` and use it to update `saved` in History only when the task finishes. That way, if you open History halfway through applying the next configuration, you'll still read the previous one that actually finished.

## How often we draw the progress bar tells us nothing about how much work is done

In `~/my-tui`, create `board.hpp` next to `windows.hpp`. Let's finish the event handling first and leave drawing the progress bar for a moment.

```cpp
#pragma once
#include "windows.hpp"

struct TinyBoard : Windows {
    int percent = 0;
    std::string applying;
    bool busy = false;

    std::chrono::milliseconds interval() const { return std::chrono::milliseconds(busy ? 200 : 0); }
    bool update(const tui::Event& e, tui::Size s) {
        if (e.kind == tui::Event::tick) {
            if (busy && (percent += 5) == 100) {
                saved = applying;
                busy = false;
                if (focus == preview) focus = records;
            }
            return true;
        }
        bool keep = Windows::update(e, s);
        if (busy && layer == confirm) layer = none;
        if (accepted && !busy) {
            applying = pending;
            busy = true;
            percent = 0;
        }
        return keep;
    }
```

Start reading just below `Windows::update`. Enter arrives in the confirmation dialog, `Dialogs` closes the dialog, and `accepted` is left set. Before this call is even over, `TinyBoard` reads it. Only when idle do we copy `pending` into `applying`, reset progress to zero, and start requesting clock events. Both members here are `std::string` objects. `applying = pending` uses [string copy assignment in C++23](https://en.cppreference.com/w/cpp/string/basic_string/operator%3D.html), so later changes to `pending` won't change `applying` along with it.

Click Preview again while we're busy and `Windows::update` prepares the summary as usual. When it returns, `layer` has just become `confirm` and we immediately set it back to `none`. The next frame never shows the dialog. Reusing the dispatch code we have takes very few changes, at the cost of a button that looks clickable but gives no feedback when you click it. For a configuration tool I used every day, I'd draw the button disabled during that time and reject the request before opening Preview.

Now go back to `tick` at the start. The clock event advances progress only while `busy`, adding 5 each time. It takes twenty ticks to finish. You can type twenty characters in the meantime and the program may redraw any number of times, but typing doesn't count as progress on the task. Conversely, open History and you can't even see the progress bar, yet the clock keeps ticking.

`interval()` returns 200 milliseconds while busy, which works out to about four seconds. If you're thinking of checking with a stopwatch, turn back to where the [event loop](../04-events/22-loop.md) schedules the next `due`. Only after the current update runs when due does the program add another period to the time as it stands then. If something holds us up, we won't fire off several `tick` events in a burst to catch up. The [Qt notes on QTimer accuracy](https://doc.qt.io/qt-6/qtimer.html#accuracy-and-timer-resolution) discuss late timeout notifications too. But our convention is that returning 0 stops clock events for the application. Qt's zero-interval timers mean something different, so don't mix them up.

::: warning This progress bar hasn't asked the board a thing
We're using twenty clock events to simulate finishing a job. If we were really writing data to a device, the transfer code would have to report how much it had sent, how much the device had acknowledged, and whether the final verification had passed. Reaching the last cell on a progress bar can't answer “Did the write succeed?” on the device's behalf. `saved` also keeps only the latest record, which disappears when we quit.
:::

Now add `frame` to `TinyBoard`:

```cpp
    tui::Canvas frame(tui::Size s) const {
        auto c = Dialogs::frame(s);
        if (fits(s) && layer == none) {
            int bars = percent / 5;
            c.put(2, 19,
                  std::format("[{}{}] {}%", std::string(bars, '#'), std::string(20 - bars, '-'),
                              percent));
        }
        return c;
    }
};
```

We draw the form underneath first and add this line only when there's no window open. When `percent` reaches 20, we fill four cells. You can check it against `[####----------------] 20%`. I've deliberately kept the progress bar from drawing over the window at the end. If you drag History down to row 19, I doubt you'd want a row of `#` characters running through the middle of it. The price is that even if History occupies only the top-left corner, progress is temporarily out of sight.

## Save one more q for me

Replace `main.cpp` with the entry point below, keeping the existing C++23 build configuration.

```cpp
#include "board.hpp"

int main(int argc, char** argv) {
    TinyBoard board;
    return tui::run(board, argc, argv);
}
```

```bash
cmake -S . -B build
cmake --build build --parallel 2
./build/tui --plain 68 24
./build/tui
```

The first plain text frame now has an empty progress bar below the buttons with `0%` beside it. Run `--plain` as many times as you like and you'll never see it advance. The program exits as soon as it has drawn the initial display.

In interactive mode click Preview and hit Enter. Don't type anything this time. Wait until 100%, then hit Enter again. You should go straight to History. Focus was still on Preview when the task finished, so `if (focus == preview)` moved it to the History button. Only Enter opened the window. The program didn't pop one up on its own.

Press Esc to close History and try again. This time, right after confirming, click the project name, press Ctrl+A to select all, and type an `A`. When I took the screenshot below, progress was only at 55% and the cursor was already waiting after the `A`.

![At 55% progress, the project name has already changed to A and the editing cursor is still at the end of the name](../images/terminal/progress.png)

Wait until 100% before typing `q`. If you're still in the editor, you'll get `Aq`. Open History and it's still `温度记录仪`. To make the problem clearer, temporarily remove the `if (focus == preview)` condition so that completion always hands focus to History. Rebuild and try again. That final `q` will go to the form's quit branch. Remember to put the check back afterward.

The opening screenshot is what I saw after the second sequence when I clicked “History.” Can you tell from the screenshot alone whether I typed the last `q` before or after progress reached 100%? To check the order too, when we write [UI replay tests](../09-integration/53-replay.md) later, we'll send the full twenty `tick` events straight to `TinyBoard::update`, check `saved` and `focus`, and only then send the final `q`.

There's another way to test specifically whether `applying` earns its keep. While progress is still advancing, rename the project and click Preview again, then check History when it finishes. You can also temporarily replace `applying` with `pending` at completion and compare the names the two runs leave behind. Without the second click on Preview, both versions might give the right answer.

Next I'd like you to put the mouse aside and [try a few layouts for this form](./43-whitespace.md). That `Aq` we just typed should still be right where we left it afterward.

Compare with the source: [configuration in progress and progress tracking](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch07-board/board.hpp), [program entry point](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch07-board/examples/lesson40.cpp).
