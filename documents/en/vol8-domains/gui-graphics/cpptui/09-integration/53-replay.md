---
title: "53 · Turning an Interaction into a Repeatable Test"
chapter: 9
order: 53
description: "Replay arrow keys and the space bar in TinyScope, deliberately leave off the last keystroke, and see why the test still passes even though the picture has changed."
tags: [host, cpp-modern, intermediate, 实战]
difficulty: intermediate
platform: host
cpp_standard: [23]
prerequisites: ["52 · Feeding Keystrokes from Different Systems to the Same UI Code"]
related: ["54 · Borrowing the Dashboard's Drawing Code for the Configurator"]
current_status:
  title: Work in progress
  detail: This early draft was written with an LLM. We’re sharing it now to get feedback.
  variant: polishing
translation:
  source: documents/vol8-domains/gui-graphics/cpptui/09-integration/53-replay.md
  source_hash: 0a7c22e92717271f21c949a50b1f899339e98a95e5eb5ef1ce0faf020a549780
  translated_at: '2026-12-29T06:22:06+00:00'
  engine: anthropic
  token_count: 2216
---

# 53 · Turning an Interaction into a Repeatable Test

Remember which keys you pressed [the first time you turned MOSI off](../05-scope/24-channels.md)? Here's a hint. The highlight started on SCK. We pressed `↓`, then the space bar, then `↑`.

Click the waveform on the right so the demo receives keyboard input, or just use the three keys below the picture. Once you're done, click `回到开头` (Back to start), then click `回放一步` (Replay one step) repeatedly. This time watch that final `↑` and see which waveform it changes.

<CppTuiScope />

Not one of them. So if I wrote a program to check for `通道  3/4` (Channels 3/4) on the screen and an empty checkbox in front of MOSI, could it catch me taking a shortcut and skipping the last key?

Let's actually write one and see.

## Do we need to open a terminal to send keystrokes to TinyScope

[When we sent Q to the dashboard](./51-restore.md), we had to open a pseudoterminal pair and wait for the dashboard to set its input mode. This time I don't even want to launch `tui`. Look at `TinyScope`'s `update`. How would it know whether the arrow key came from a keyboard or from something I wrote in the program?

Create `replay_test.cpp` in `~/my-tui`. The next few blocks go together to make one file. The first starts with `main`. We'll leave off its closing brace for now.

```cpp
#include "board.hpp"
#include "centered_counter.hpp"
#include "responsive.hpp"
#include "tiny_scope.hpp"

int main() {
    using tui::Event;
    tui::Size size{88, 26};
    TinyScope scope;
    for (auto key : {"\x1b[B", " ", "\x1b[A"}) {
        scope.update({Event::key, key}, size);
    }
    auto screen = scope.frame(size).plain();
    if (!screen.contains("通道  3/4") || !screen.contains("[ ] MOSI")) return 1;
```

We're skipping the terminal and decoder here. Each time `update` gets a key that's already been separated from the rest of the input, still represented by our current `Event::text`. We haven't wired the `Arrow` we tried on its own [last time](./52-portable.md) into `TinyScope` yet. You don't need to download the actions recorded on the web page, either. I've written the short sequence we want to replay directly into the loop in its original order.

We call this **event replay**. Fix the initial state and window size, send events to the interface in order, and take a picture at whichever step you want to stop at. The Qt 6 GUI testing documentation has a little example, too. It uses `QTest::keyClicks` to type into an input field and then checks the text inside. It sends events internal to Qt, so the experiment doesn't require the operating system to actually give that window keyboard focus. <RefLink :id="1" preview="The Qt Test example sends internal events to a QLineEdit and then checks the contents of the input field." />

`plain()` gives us the plain text of the current frame. Think of it as a snapshot with just the text and spaces left in. We're not saving the entire snapshot to a file and comparing it character by character. If you move the waveforms on the right two columns farther over someday and MOSI is still off, I don't want the test to fail over two columns of spaces.

But in letting those two columns of spaces slide, we seem to have let focus slide, too. We'll come back to that once we've built the program.

## To test Reset, give it something to reset first

```cpp
    CenteredCounter counter;
    counter.update({Event::key, "\r"}, size);
    if (!counter.frame(size).plain().contains("计数  1")) return 2;
    counter.update({Event::key, "\x1b[Z"}, size);
    counter.update({Event::key, "\r"}, size);
    if (counter.value != 0) return 3;
```

Hello again, [Add one and Reset](../06-widgets/31-capture.md). The count starts at 0. If we press Reset straight away, we won't notice even if the button has no callback connected at all. This time press Enter once on `加一` (Add one), then use `Shift+Tab` to wrap from the first button to `清零` (Reset) at the end and press Enter again.

Notice how different these two checks look. The first looks for `计数  1` (Count 1) on screen. Why does the second go straight to `value`?

Try making the drawing function always draw `计数  1`. When we add one, the picture happens to be right. After Reset, `value` really is 0 but the screen still says 1. Those two checks won't catch it. If you care what number the reader sees after Reset, take another frame after the second Enter. Conversely, be careful when checking only the text on screen. `计数  10` starts with `计数  1`, too. C++23's `contains` looks for a substring. It doesn't know that the 0 beside it is part of the reading as well. <RefLink :id="2" preview="C++23's basic_string::contains checks for the presence of a substring. It doesn't require a whole-line match." />

## If the progress bar takes four seconds, do we have to wait four seconds, too

```cpp
    TinyBoard board;
    board.focus = Form::preview;
    board.update({Event::key, "\r"}, size);
    auto snapshot = board.pending;
    board.update({Event::key, "\r"}, size);
    board.focus = Form::project;
    board.update({Event::key, "\x01"}, size);
    board.update({Event::key, "A"}, size);
    for (int i = 0; i < 20; ++i) board.update({Event::tick}, size);
    if (board.saved != snapshot || board.focus != Form::project) return 4;
    if (!board.update({Event::key, "q"}, size) || board.name != "Aq") return 5;
```

The first time you press Enter in the configurator, `pending` holds the configuration ready for you to confirm. I keep it in `snapshot`. Notice that what we're saving this time is the configuration text. It's unrelated to the whole picture we got from `plain()` earlier. Only the second Enter starts [applying that configuration](../07-board/42-snapshot.md).

While the progress bar is still moving, let's shift focus to the project name, press `Ctrl+A` to select everything, and type an `A`. If the program takes the easy way out and reads the form only when the progress bar finishes, the name it saves won't be the one you confirmed. We'll keep typing after the operation finishes, so focus needs to stay on the project name as well. Guess which letter I picked to type next? `q`. If it ever gets past the editor to the form's exit check, you won't be naming this project `Aq`.

So where did the four seconds go? When `TinyBoard` is busy, it asks the event loop to send a `tick` every 200 milliseconds. Each one adds 5 to progress. We want to check what's saved after twenty ticks, so we send twenty directly. If you suspect the main loop isn't delivering events on time at all, this test won't catch it even once. Likewise, assigning to `focus` directly saves several presses of Tab, which also means we haven't tested whether Tab can get us there.

For the dashboard, I'd like to try the opposite. We've already pressed Pause, but we'll send it a `tick` anyway. Then press the right arrow to change the time window from 12 seconds to 24 seconds, shrink the picture to thirty columns, and see whether we can still find that new reading.

```cpp
    Responsive monitor;
    monitor.update({Event::key, " "}, size);
    auto samples = monitor.probes[0].sample;
    monitor.update({Event::tick}, size);
    monitor.update({Event::key, "\x1b[C"}, size);
    if (monitor.probes[0].sample != samples || monitor.interval().count() != 0) return 6;
    if (!monitor.frame({30, 8}).plain().contains("24s")) return 7;
    std::cout << "scope, counter, board, monitor ok\n";
}
```

When `interval()` returns zero, it means “no more periodic messages for me, thanks.” To find out whether the message we've just delivered will quietly advance the sample number by one, we have to check `probes[0].sample` separately. That's another nice thing about writing tests. To catch a moment that's hard to hit by chance in ordinary use, all we have to do here is put two lines of code next to each other.

## Have CTest run it alongside the earlier programs

By now `~/my-tui` should still contain [keyboard_test.cpp, which checks the channel shortcuts](../05-scope/28-keyboard.md), `keys_test.cpp` from last time, and `tty_test.cpp`, which opens a pseudoterminal. Along with the file we just wrote, let's hand all these programs we used to run with separate commands over to CTest.

Use the following to **replace** the `CMakeLists.txt` you've built up while following the articles. If you've added targets of your own, keep those lines. Don't register the same target name twice.

```cmake
cmake_minimum_required(VERSION 3.20)
project(MyTui LANGUAGES CXX)
add_library(base INTERFACE)
target_include_directories(base INTERFACE ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_features(base INTERFACE cxx_std_23)
add_executable(tui main.cpp)
target_link_libraries(tui PRIVATE base)
enable_testing()
add_executable(status_test status_test.cpp)
target_link_libraries(status_test PRIVATE base)
add_test(NAME status.line COMMAND status_test)
set_tests_properties(status.line PROPERTIES PASS_REGULAR_EXPRESSION "通道  3/4")
add_executable(text_test text_test.cpp)
target_link_libraries(text_test PRIVATE base)
add_test(NAME text.width COMMAND text_test)
foreach(name IN ITEMS keyboard keys replay)
    add_executable(${name}_test ${name}_test.cpp)
    target_link_libraries(${name}_test PRIVATE base)
    add_test(NAME ui.${name} COMMAND ${name}_test)
endforeach()
add_executable(tty_test tty_test.cpp)
target_link_libraries(tty_test PRIVATE base)
add_test(NAME terminal.restore COMMAND tty_test $<TARGET_FILE:tui>)
```

The programs in `foreach` all construct the objects they test themselves. Only `tty_test` needs to launch another program, so we use `$<TARGET_FILE:tui>` to pass it the actual path to `tui`.

```bash
cmake -S . -B build
cmake --build build --parallel 2
./build/replay_test
ctest --test-dir build --output-on-failure
```

Run `replay_test` on its own and if it reaches the end it prints:

![The replay program finishes all four sets of actions and prints scope, counter, board, monitor ok in the terminal](../images/terminal/replay.png)

Here's an excerpt from CTest's output for the project we've been building together. Your timings will differ a little.

```text
    Start 1: status.line
1/6 Test #1: status.line ......................   Passed    0.00 sec
    Start 2: text.width
2/6 Test #2: text.width .......................   Passed    0.00 sec
    Start 3: ui.keyboard
3/6 Test #3: ui.keyboard ......................   Passed    0.00 sec
    Start 4: ui.keys
4/6 Test #4: ui.keys ..........................   Passed    0.00 sec
    Start 5: ui.replay
5/6 Test #5: ui.replay ........................   Passed    0.00 sec
    Start 6: terminal.restore
6/6 Test #6: terminal.restore .................   Passed    0.06 sec

100% tests passed out of 6

Total Test time (real) =   0.07 sec
```

::: warning Why do I get a different number of tests?
The repository's [CMakeLists.txt](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch09-integration/CMakeLists.txt) also registers tests for the preview, frequency history, and task viewer. The six above correspond to your own project. `terminal.restore` still needs to be able to open a pseudoterminal. Running `ui.replay` on its own doesn't.
:::

## Leave off the final up arrow

Go back to the loop at the very start of [replay_test.cpp](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch09-integration/replay_test.cpp) and keep only `{"\x1b[B", " "}`. Try resetting the web demo first, pressing just those two keys, and seeing where the highlight stops. Then build only the program you just changed:

```bash
cmake --build build --target replay_test
./build/replay_test
echo $?
```

I still got `scope, counter, board, monitor ok` and an exit status of 0. Yet you could see perfectly clearly on the web page that focus was still on MOSI. Add a line after the check with `return 1` in the first block and try the same commands again:

```cpp
    if (scope.focus != 0) return 8;
```

This time the program exited with 8 before the counter even got a look in. Only after we put `"\x1b[A"` back in the loop did focus return to SCK. To find out whether readers can actually see that focus, look at `keyboard_test.cpp`. Besides checking `focus`, it specifically looks for `>` in cell `(0, 1)` on the canvas. The two tests each spell out their own keystrokes. Shortening one sequence won't drop a key from the other.

If you only look at CTest's results, how can you tell whether it was focus or the count that went wrong? I changed the counter check to look for `计数  2`, recompiled, and ran again. Of the six tests, only `ui.replay` reported `***Failed`. It took running `./build/replay_test` separately and typing `echo $?` immediately afterward to see the corresponding exit status of 2. If you tried this too, remember to restore `计数  1` and rebuild so the replay can keep going.

I'm not ready to give up that configurator replay we wrote earlier. Since we know exactly what we saved each time we apply a configuration, let's [draw the last few sampling frequencies we used below the progress bar](./54-reuse.md). Remember those rows of little blocks on the right of the dashboard?

<ReferenceCard title="References">
  <ReferenceItem :id="1" author="The Qt Company" title="Qt 6 · Simulating GUI Events" url="https://doc.qt.io/qt-6/qttestlib-tutorial3-example.html" />
  <ReferenceItem :id="2" author="cppreference" title="std::basic_string::contains (C++23)" url="https://en.cppreference.com/w/cpp/string/basic_string/contains.html" />
</ReferenceCard>
