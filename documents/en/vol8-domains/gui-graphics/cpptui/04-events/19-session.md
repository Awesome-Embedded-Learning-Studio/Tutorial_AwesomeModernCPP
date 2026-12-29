---
title: "19 · Who Restores the Terminal When the Program Exits"
chapter: 4
order: 19
description: "Echo is already off when switching screens fails. Who restores the terminal? We'll use that error path to design a C++23 terminal session and check it with exceptions and redirection."
tags: [host, cpp-modern, intermediate, 实战]
difficulty: intermediate
platform: host
cpp_standard: [23]
prerequisites: ["18 · Can a Program Receive Keystrokes Without Waiting for Enter"]
related: ["20 · Reading One `中` in Three Calls"]
current_status:
  title: Work in progress
  detail: This early draft was written with an LLM. We’re sharing it now to get feedback.
  variant: polishing
translation:
  source: documents/vol8-domains/gui-graphics/cpptui/04-events/19-session.md
  source_hash: 9f041d75f5d6eee5994ddb88b7d62cbeb577ad91ea8447f57e70cf1ae229efdd
  translated_at: '2026-12-29T06:15:12+00:00'
  engine: anthropic
  token_count: 1686
---

# 19 · Who Restores the Terminal When the Program Exits

Ever used a full-screen editor in a terminal? All that output from the build you just ran disappears the moment the editor opens. When you've finished reading the file and exit, even your last command is still there. How did it know what I'd written? Did it sneak a look at every character on the screen while I wasn't watching?

On terminals that support an alternate screen, there's a much easier way. Ask the terminal to give the editor a different place to draw, keep the original main screen, and switch back on exit. Let's borrow an alternate screen, too. Then we won't have to erase all the build messages to draw our waveforms.

But when we switch back to the main screen, does the keyboard echo we turned off come back with it? Take another look at [our little program that reads one byte](./18-input-mode.md). Echo is controlled by the Linux terminal driver's `termios` settings. Even if everything on screen looks normal, you may not see a single character you type.

## Is a session open if only half the changes worked

Suppose `tcsetattr` succeeded but writing the alternate screen instruction failed. Obviously the program can't carry on drawing as though nothing happened. But if we `return 1` now, who's going to give you back your keyboard? I'd rather not have to go back through every setting we've changed each time I add an early return.

Here's a good excuse to use C++ [RAII](https://en.cppreference.com/w/cpp/language/raii.html). You've probably seen it used to manage files and memory. This time we'll put an object in charge of the changes we make to the terminal for a period of time, which we'll call a `Session`. The object keeps a copy of the original settings and records when a change takes effect. Whoever destroys the object later will run the restoration code in its destructor.

In `~/my-tui`, create a directory for terminal-related code. Keep `wave.hpp`, the existing tests, and the CMake targets.

```bash
mkdir -p terminal
```

Create `terminal/session.hpp`. When you get to `active_ = true`, pause and think about what would happen if we moved that line down two lines.

```cpp
#pragma once
#include <cerrno>
#include <expected>
#include <iostream>
#include <memory>
#include <termios.h>
#include <unistd.h>

namespace tui {
class Session {
    termios saved_{};
    bool active_ = false;
    Session() = default;

public:
    Session(const Session&) = delete;
    Session& operator=(const Session&) = delete;

    static std::expected<std::unique_ptr<Session>, const char*> open() {
        std::unique_ptr<Session> owner(new Session);
        if (!isatty(1) || tcgetattr(0, &owner->saved_) != 0) return std::unexpected("需要交互终端");
        auto raw = owner->saved_;
        cfmakeraw(&raw);
        if (tcsetattr(0, TCSANOW, &raw) != 0) return std::unexpected("无法改变终端模式");
        owner->active_ = true;
        std::cout << "\x1b[?1049h\x1b[?25l\x1b[?7l" << std::flush;
        if (!std::cout) return std::unexpected("无法写入终端");
        return owner;
    }

    ~Session() {
        if (!active_) return;
        std::cout << "\x1b[0m\x1b[?7h\x1b[?25h\x1b[?1049l" << std::flush;
        while (tcsetattr(0, TCSANOW, &saved_) != 0 && errno == EINTR) {
        }
    }
};
}  // namespace tui
```

Trace the failure paths backward first. `isatty(1)` checks standard output. `tcgetattr(0, ...)` reads from standard input. If output goes to a regular file, we don't even need to try raw mode. If we can't read the original settings or can't set raw mode, we haven't reached `active_ = true` yet, either. When the local `owner` leaves the function, it destroys the session. The destructor sees that `active_` is false and returns.

Go two lines farther. If the write to `std::cout` fails, `open()` still has to report an error. The difference is that this time `active_` is already true, so the destructor will also try to write `saved_` back. If we waited for the screen switch to succeed before setting `active_` to true, nobody would handle this error path. If a signal interrupts `tcsetattr`, `errno` is `EINTR` and the loop tries again. This version of the destructor doesn't report other restoration errors.

## One set of changes we can restore exactly, the other only as best we can

Which bit in `saved_` records whether the cursor was originally hidden? None of them. The alternate screen, cursor, and automatic line wrapping rely on [xterm control sequences](https://invisible-island.net/xterm/ctlseqs/ctlseqs.html) written to the terminal emulator. At the start, `?1049h` switches to the alternate screen, `?25l` hides the cursor, and `?7l` disables autowrap so writing the rightmost cell won't go on to disrupt the next row.

On exit we reset the display attributes first, then use `?7h` to enable wrapping, `?25h` to show the cursor, and `?1049l` to return to the main screen. We're setting these to common states. The program didn't query whether you'd originally disabled wrapping. And if we can't write output in the first place, those restoration sequences may never get through. On the input side, by contrast, we really did save a complete copy of `termios`.

## Who should destroy the session now

`Session` keeps its constructor private and lets outside code get a session through `open()`. The return type is a bit long. The outer [C++23 `std::expected`](https://en.cppreference.com/w/cpp/utility/expected.html) lets callers either get the successful result or read a reason for failure. The [`std::unique_ptr`](https://en.cppreference.com/w/cpp/memory/unique_ptr/unique_ptr.html) inside it (available since C++11) answers a different question: after success, who exactly is responsible for destroying this session?

Let's try handing it over from `opened` to `owner`. Replace `main.cpp` with the following:

```cpp
#include "terminal/session.hpp"
#include <stdexcept>
#include <utility>

int main(int argc, char**) try {
    auto opened = tui::Session::open();
    if (!opened) {
        std::cerr << opened.error() << '\n';
        return 1;
    }
    auto owner = std::move(*opened);
    if (argc > 1) throw std::runtime_error("模拟中途退出");
    return 0;
} catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 2;
}
```

`if (!opened)` takes the failure path. On success, `std::move(*opened)` lets the new unique pointer take over the session, leaving the original pointer empty. We're transferring the pointer here, not making a copy of `Session`. `Session` itself also deletes its copy constructor and copy assignment operator so two objects won't try to restore the same old settings one after the other. The code doesn't stop you from calling `open()` again, though. Please don't interleave two sessions.

The `try` right after `main` makes this a function try block. Supply an extra argument and `throw` will take the program to the `catch` below. Before entering that exception handler, the local objects in the function body have to be destroyed. That gives `模拟中途退出` (Simulated early exit) a chance to print on the main screen we've just switched back to.

## Compare the terminal settings before and after

Compile back in `~/my-tui`. We're using the C++23 standard library here. If `<expected>` can't be found, check the [lab setup](../index.md#实验环境) first.

```bash
cmake -S . -B build
cmake --build build --parallel 2
ctest --test-dir build --output-on-failure
```

<details>
<summary>Excerpts from compiling the session program and running the existing tests</summary>

```text
[ 16%] Building CXX object CMakeFiles/tui.dir/main.cpp.o
[100%] Built target text_test
```

```text
100% tests passed out of 2
```

</details>

Type the following commands in the same terminal window. `stty -a` lets you read the settings individually. This time I'm using `stty -g` to record them as a string of values that's easy to compare.

```bash
before=$(stty -g)
./build/tui
echo $?
test "$before" = "$(stty -g)" && echo 'termios ok'
./build/tui throw
echo $?
test "$before" = "$(stty -g)" && echo 'termios ok'
./build/tui </dev/null
echo $?
```

The first run does a `return 0` immediately on success. The screen switches so fast you may see nothing at all. I ran the second case separately. See that `2`? The exception really did happen, yet comparing the terminal settings before and after gives us `termios ok`.

![The throw branch prints `模拟中途退出`, exits with status 2, and produces identical results for the two stty -g checks](../images/terminal/restore.png)

On the last run, standard input comes from `/dev/null`. The program reports `需要交互终端` (Interactive terminal required) and exits with status 1 without even getting a chance to switch screens.

::: warning The destructor has to get a chance to run
Here we have a `catch` for the exception. If a process receives `SIGKILL` directly, the system won't run its C++ destructors for it. If the keyboard stops echoing, see [the recovery instructions from last time](./18-input-mode.md). `stty sane` deals only with the terminal driver's settings. It can't switch you back to the main screen. It's best to open a separate window for these experiments.
:::

Here's another way to see who's doing the cleanup. Write an empty function `void finish(std::unique_ptr<tui::Session>) {}` before `main`, add `finish(std::move(owner));` after you get `owner`, then immediately print a line of text. The parameter that took over the session has already been destroyed before `main` ends. Which screen will your line appear on? Try removing `std::move` and passing `owner` directly, too, and see what the compiler thinks about copying a unique pointer. Undo both changes when you're done.

Compare your code with [`examples/lesson18.cpp`](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch04-events/examples/lesson18.cpp) and [`terminal/session.hpp`](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch04-events/terminal/session.hpp). Now we can finally turn our attention back to the keyboard. The input method sends `中`, but the program [reads only `E4`](./20-decoder.md). Should we wait for the remaining bytes?

## References

- [termios(3) — Linux man page](https://man7.org/linux/man-pages/man3/termios.3.html)
- [Xterm control sequences](https://invisible-island.net/xterm/ctlseqs/ctlseqs.html)
- [std::expected — cppreference](https://en.cppreference.com/w/cpp/utility/expected.html)
