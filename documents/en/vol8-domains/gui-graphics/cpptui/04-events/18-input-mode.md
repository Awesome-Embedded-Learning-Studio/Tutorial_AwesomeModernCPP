---
title: "18 · Can a Program Receive Keystrokes Without Waiting for Enter"
chapter: 4
order: 18
description: "Type an A in a Linux terminal, then try Ctrl+C. A program that waits just three seconds helps us tell screen echo, line-by-line input, and signal handling apart."
tags: [host, cpp-modern, intermediate, 实战]
difficulty: intermediate
platform: host
cpp_standard: [23]
prerequisites: ["17 · Drawing Four Simulated Waveforms in a Terminal"]
related: ["19 · Who Restores the Terminal When the Program Exits"]
current_status:
  title: Work in progress
  detail: This early draft was written with an LLM. We’re sharing it now to get feedback.
  variant: polishing
translation:
  source: documents/vol8-domains/gui-graphics/cpptui/04-events/18-input-mode.md
  source_hash: 488c8470ea0e2e1bec80fec4b4db63316a187dae7b5d9c43a861eddbe9f5f216
  translated_at: '2026-12-29T06:15:12+00:00'
  engine: anthropic
  token_count: 1376
---

# 18 · Can a Program Receive Keystrokes Without Waiting for Enter

Open a separate Linux terminal, type `cat`, and press Enter. Once it's running, type a capital `A` and keep your hand off the Enter key for now.

See the `A`? Now press Enter. Hang on, where did that second `A` come from?

With typical terminal settings, the Linux terminal driver displayed the first `A` for you. That's called **echo**. Even as it echoes the characters, it's holding on to the line for you. You can press Backspace to delete the `A` and type a `B` instead. Only when Enter ends the line does `cat` read your edited text and write it back unchanged. That's where the second line comes from. When you're done, press `Ctrl+D` at the start of an empty line to exit `cat`.

That gets awkward for our [logic analyzer](../03-canvas/17-signals.md). You press the space bar to toggle a signal. Why should you have to press Enter again to confirm? And if the terminal writes a space under the cursor on its own just after we've drawn the screen, the previous frame our renderer saved is no longer accurate, either.

## Give the program three seconds to wait for you

How can we tell when the byte gets to the program? Have it print the byte it just read as a number. Even with echo still on, you can tell `A` from `65`.

In that separate window, type `tty` first and make a note of the terminal device name it prints. Then go back to `~/my-tui`, keep `wave.hpp` and the original CMake configuration, and replace `main.cpp` with the program below, which reads just once. Press only one key per test.

::: warning If you can't see what you're typing
The program below temporarily turns off echo. Normally, if you press nothing, it restores echo on its own after about three seconds. If it stops unexpectedly and you're back at the shell but can't see your input, type `stty sane` in the original window and use `Ctrl+J` to send it. To recover from another window on Linux, use `stty -F` followed by the device name `tty` printed earlier, then `sane`. Running just `stty sane` in the new window changes the new window's own settings. `sane` restores a set of common settings, not all your custom options.
:::

```cpp
#include <iostream>
#include <poll.h>
#include <termios.h>
#include <unistd.h>

int main() {
    termios saved{};
    if (tcgetattr(0, &saved) != 0) {
        std::cerr << "需要交互终端\n";
        return 1;
    }
    auto raw = saved;
    cfmakeraw(&raw);
    std::cout << "按一个键，或等三秒。\n" << std::flush;
    if (tcsetattr(0, TCSANOW, &raw) != 0) return 1;
    pollfd input{0, POLLIN, 0};
    unsigned char byte{};
    const bool got = poll(&input, 1, 3000) > 0 && read(0, &byte, 1) == 1;
    if (tcsetattr(0, TCSANOW, &saved) != 0) return 1;
    if (got) std::cout << "byte=" << static_cast<int>(byte) << '\n';
    else std::cout << "没有读到字节\n";
}
```

Find the line where the terminal actually starts to change. It's easy to be misled by `cfmakeraw(&raw)`. That only changes the program's own copy. The changes don't take effect until `tcsetattr` hands the copy back. `TCSANOW` means to make the change right now. `tcgetattr` reads the original settings from descriptor 0 (standard input) and we keep them in `saved` to write back after reading the byte.

The Linux [termios manual](https://man7.org/linux/man-pages/man3/termios.3.html) calls the usual practice of collecting a line before handing it to the program canonical mode. `cfmakeraw` prepares raw mode. Besides turning off line-by-line input and echo, it changes settings such as special character handling and output processing. I put the prompt before the mode switch and flush standard output with [`std::flush`](https://en.cppreference.com/w/cpp/io/manip/flush.html) so the timer won't start while the prompt is still sitting in an output buffer. That flush does nothing to keyboard input.

What actually waits for you is [poll](https://man7.org/linux/man-pages/man2/poll.2.html). `POLLIN` says we're interested in input becoming readable. 3000 is the requested wait in milliseconds. `poll` doesn't read any bytes for us. It's the final argument of 1 to `read` afterward that limits the read to one byte. We've simplified things here: we try to read whenever `poll` returns a positive number, and `got` is true only if we read one byte. A timeout, a failed wait, and a read that gets no data all lead to the same message, `没有读到字节` (No byte read). We can't diagnose the specific error from it yet.

## Reading Ctrl+C as a number

Build in `~/my-tui`:

```bash
cmake -S . -B build
cmake --build build --parallel 2
ctest --test-dir build --output-on-failure
```

<details>
<summary>Build results and the two existing tests, which don't need to change the terminal settings yet</summary>

```text
[ 50%] Linking CXX executable tui
[100%] Built target text_test
```

```text
100% tests passed out of 2
```

</details>

Now run `./build/tui`, wait for the prompt, and press uppercase `A`. Don't press Enter this time. Look in the window below. Can you find the letter you just typed?

![The terminal prompts for a key, then shows byte=65 on the next line without echoing the letter A](../images/terminal/raw-key.png)

Here are the results of replaying each case in a pseudoterminal (a terminal interface that lets another program supply bytes in place of a person). Each row requires a fresh run of the program.

| After the prompt appears | What the program prints |
| --- | --- |
| Press uppercase A | `byte=65` |
| Press Ctrl+C | `byte=3` |
| Press nothing | `没有读到字节` |

When you normally press `Ctrl+C`, byte 3 happens to be the interrupt character assigned by common terminal settings. With `ISIG` on, the terminal driver sends `SIGINT` to the foreground process group, and the default action terminates the process. Now that `ISIG` is off, the byte goes to the program instead. When we write our own interface, if we want `Ctrl+C` to exit, somebody will have to recognize that 3.

Try `./build/tui </dev/null` next. Standard input is now connected to a device file from which the program can't read terminal attributes. It prints `需要交互终端` (Interactive terminal required) and exits with status 1. We're checking **input** here. Redirecting only standard output to a file won't take us down this branch.

## Let the A show up without making the program wait for Enter

Since echo and line-by-line input have separate switches, can we get both `A` and `byte=65` without pressing Enter? In a terminal where echo is normally on, temporarily replace `cfmakeraw(&raw);` with the lines below. Keep the code that makes the copy and restores the original settings.

```cpp
    raw.c_lflag &= ~ICANON;
    raw.c_cc[VMIN] = 1;
    raw.c_cc[VTIME] = 0;
```

Rebuild with `cmake --build build --parallel 2` and run `./build/tui` again. With `ICANON` off, this noncanonical read requires just one byte, and `read` sets no timer of its own. `ECHO` is still on, so when you press `A`, the echoed character and the number the program prints may end up right next to each other. Try adding `raw.c_lflag &= ~ECHO;`. To explore signal generation, add `raw.c_lflag &= ~ISIG;` as well, rebuild, then press `Ctrl+C`. Please don't try interrupting this program while `ISIG` is still on. It may not get a chance to restore the original settings.

Put the `cfmakeraw` line back when you're done and compare with [`examples/lesson17.cpp`](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch04-events/examples/lesson17.cpp). Hold off on the arrow keys for now. This program takes just one byte and may leave the rest for the shell. I'm more worried about something else at the moment. If we add an early `return` on error after `read`, [who's going to make it to the line that restores the settings](./19-session.md)?

## References

- [termios(3) — Linux man page](https://man7.org/linux/man-pages/man3/termios.3.html)
- [poll(2) — Linux man page](https://man7.org/linux/man-pages/man2/poll.2.html)
