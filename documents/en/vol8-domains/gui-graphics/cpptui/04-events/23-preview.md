---
title: "23 · Saving a Single Frame of the Interface as Plain Text"
chapter: 4
order: 23
description: "Why is the file empty when we redirect output to it? Generate plain text and control-sequence previews from the same panel and compare layouts at a fixed size."
tags: [host, cpp-modern, intermediate, 实战]
difficulty: intermediate
platform: host
cpp_standard: [23]
prerequisites: ["22 · What the Program Does When Nobody Presses a Key"]
related: ["24 · Why the Channel Stays Off When the Highlight Moves Away"]
current_status:
  title: Work in progress
  detail: This early draft was written with an LLM. We’re sharing it now to get feedback.
  variant: polishing
translation:
  source: documents/vol8-domains/gui-graphics/cpptui/04-events/23-preview.md
  source_hash: b03e400b6463d6c3e9883fd4b003a4df8b0b69da1315430401c329459944cdbb
  translated_at: '2026-12-29T06:17:39+00:00'
  engine: anthropic
  token_count: 1737
---

# 23 · Saving a Single Frame of the Interface as Plain Text

I'd like to put [our panel that counts presses of Enter](./22-loop.md) in this article. It would be quite a nuisance to drag the terminal window to a specific size and take another screenshot every time we changed the layout. Can we save the picture straight to a file, just as we would the output of an ordinary program?

Try it in `~/my-tui` with the program you built last time. We'll use `mktemp -d` to make a separate temporary directory so redirection won't overwrite any of your files. Type all the following commands in the same shell.

```bash
preview=$(mktemp -d)
./build/tui > "${preview:?}/panel.txt"
echo $?
wc -c < "$preview/panel.txt"
```

The program says `需要交互终端` (Interactive terminal required), the exit status is 1, and the file contains 0 bytes. Hang on. We clearly saw the message in the terminal. How can the file still be empty?

`>` connected standard output to a regular file, but standard error stayed connected to the terminal. Look at [the session's `open` function](./19-session.md). It was my own `isatty(1)` check that made it return early. `interact` received the error and reported it through `std::cerr`. We never even got to the first `frame`.

## What if we remove the isatty check

Don't delete it yet. Let's walk through what the program would do. Input is still a terminal, so echo gets turned off. The instructions to switch to the alternate screen and hide the cursor go into the file. Next `screen()` asks the file how many rows and columns it has, gets no answer, and falls back to 1×1. After drawing that one cell, the program still has to wait for you to press `q`. That's a long way from the 32 columns and 3 rows I wanted.

Look back at `Panel::frame`. It actually needs very little. The panel keeps track of its own count. Give it dimensions and it can hand you a canvas. You can even ask it for one without entering the event loop at all. Later we'll use an interface captured in a specific state at a specific size for **snapshot testing**, comparing what we draw this time with a result we've approved in advance.

There's a small distinction here. If you pressed Enter five times in the interactive program, then exited and ran the preview, would you get 5? A new process constructs a new `Panel`, so you'll still see 0. To keep the picture from the fifth press of Enter, we'd need to call `frame` in that state or feed those five actions to the panel again. We'll save that for [replaying actions](../09-integration/53-replay.md).

## Choose a destination for the same panel

I'd like to keep the interactive behavior when there are no arguments. For text we can paste into an article, give it `--plain`. To check where the cursor went, use `--ansi` to keep the control sequences, too. Both previews accept an optional pair of numbers, columns first, then rows.

Create `run.hpp` alongside `loop.hpp` in `~/my-tui/app`. Leave the existing panel, terminal session, and CMake configuration as they are.

```cpp
#pragma once
#include "loop.hpp"
#include <charconv>

namespace tui {
inline bool dimension(std::string_view s, int& value) {
    auto last = s.data() + s.size();
    auto [p, error] = std::from_chars(s.data(), last, value);
    return error == std::errc{} && p == last && value > 0 && value <= 512;
}

template <class View>
int run(View& view, int argc, char** argv) {
    if (argc == 1) return interact(view);
    std::string_view mode = argv[1];
    Size size{88, 26};
    if ((mode != "--plain" && mode != "--ansi") || (argc != 2 && argc != 4) ||
        (argc == 4 && (!dimension(argv[2], size.cols) || !dimension(argv[3], size.rows)))) {
        std::cerr << "usage: tui [--plain | --ansi] [columns rows]\n";
        return 2;
    }
    auto c = view.frame(size);
    std::cout << (mode == "--plain" ? c.plain() : Renderer{}.draw(std::move(c)));
    return std::cout ? 0 : 1;
}
}  // namespace tui
```

There's a seemingly redundant `p == last` here. Give [C++17's `std::from_chars`](https://en.cppreference.com/w/cpp/utility/from_chars.html) the column count `32abc` and it will successfully read 32. `error` won't report a problem. It's just that `p` stops at `a`. To reject that argument we have to check that the number was read all the way to the end. We could use [C++11's `std::stoi`](https://en.cppreference.com/w/cpp/string/basic_string/stol.html) instead, but we'd likewise have to collect the position it returns through `pos` and check it. Looking only at the returned integer would still let 32 through.

`dimension` also checks the range the canvas accepts, 1 through 512, once for width and once for height. Only when both the mode and the dimensions are valid do we ask for `view.frame(size)`. Why can we casually create a temporary `Renderer` for `--ansi` when I kept reminding you to save the previous frame earlier? Because somebody opening a preview file has no previous frame. They need exactly one complete picture they can draw from scratch.

Replace `main.cpp` with the lines below, passing the command-line arguments through to `run` unchanged:

```cpp
#include "app/run.hpp"
#include "panel.hpp"

int main(int argc, char** argv) {
    Panel panel;
    return tui::run(panel, argc, argv);
}
```

When `argc == 1`, we go straight into `interact`. So repeating the opening redirection experiment with no arguments still gives an empty file and exit status 1. Invalid arguments return 2 before we open a session or construct a canvas. The preview branch returns after writing one frame, with a return value of 1 if it detects a standard output failure.

## Are there really three lines in the file

Build as C++23 in `~/my-tui`:

```bash
cmake -S . -B build
cmake --build build --parallel 2
ctest --test-dir build --output-on-failure
```

<details>
<summary>Build results and the two tests unrelated to the preview</summary>

```text
[ 66%] Building CXX object CMakeFiles/text_test.dir/text_test.cpp.o
[100%] Built target tui
```

```text
100% tests passed out of 2
```

</details>

Next, ask for a canvas 32 columns wide and 3 rows high. Watch the prompt below. Can you tell from its position how many lines the program wrote?

```bash
./build/tui --plain 32 3
```

![A 32×3 preview with `32x3 Enter=0 Q 退出` (Q to quit) on the first line, then blank lines, and finally the zsh prompt](../images/terminal/plain.png)

On my screen there are all of three blank lines between `Q 退出` and the directory name. The entire canvas is only three rows high. Where did the extra blank line come from? Look back at [the first time we printed the channel count](../01-terminal/02-first-line.md). The program wrote just one line then, yet there was a blank line above the directory name, too. It turns out my prompt adds a line of its own. To count how many lines the program actually wrote, we'd better look at the bytes it sent out.

Stay in `~/my-tui` and write the result into the temporary directory we created earlier. If you've switched shells in the meantime, run `preview=$(mktemp -d)` again first.

```bash
./build/tui --plain 32 3 > "${preview:?}/panel.txt"
wc -l < "$preview/panel.txt"
od -An -tx1 -v "$preview/panel.txt"
./build/tui --ansi 32 3 > "$preview/panel.ansi"
echo $?
od -An -tx1 -N 10 "$preview/panel.ansi"
```

`wc -l` counts newline characters. You can find three occurrences of `0a` in the output of `od`. On the last two lines, everything but the newline is a space, `20`. Don't try to guess the canvas width by dividing the byte count from `wc -c` by 3. Just the two characters in `退出` (Quit) take a different number of UTF-8 bytes than the number of columns they occupy.

Switch to `--ansi` at the same size and the exit status is 0. The file starts with `\x1b[2J` to clear the screen, followed by `\x1b[1;1H` to position the cursor at the top left. Give these two files directly to `diff` and what you'll see is the difference between two ways of representing the picture. To check whether the layout moved, compare two `--plain` outputs of the same size. To check color, there's no color in plain text to look at. You'll need to examine the instructions as we did when [checking repaints](../03-canvas/16-repaint.md).

::: warning You can clear the screen without opening a session
The preview doesn't call `Session::open` and won't change `termios`. But send `--ansi` output directly to the terminal and those instructions will still execute. Without explicit dimensions, both previews use a fixed 88 columns and 26 rows. They don't query your actual window size. To inspect raw bytes, write them to a file first as we did above.
:::

## Turn the window on its end

Try temporarily swapping the two output arguments to `dimension`, `size.cols` and `size.rows`. Rebuild, then run `./build/tui --plain 32 3 | wc -l` again. We've changed only two names, yet a wide picture three rows high has become a tall one with thirty-two rows. After swapping them back, try `--plain 32 3` and `--plain 40 5` in turn. The line count should follow the second number. Then run without arguments, press Enter to check that the count still goes up, and press `q` to return.

One more little experiment. Give it an option we never implemented:

```bash
./build/tui --png
```

```text
usage: tui [--plain | --ansi] [columns rows]
```

Type `echo $?` right afterward and you'll get an exit status of 2. Try `--plain 0 3`, `--plain 513 3`, or `--plain 32abc 3`. They all print the same usage line and return 2. The first two column counts are outside the canvas range, and the last one is just the thing to check whether we forgot `p == last`.

Compare with [`app/run.hpp`](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch04-events/app/run.hpp) and [`main.cpp`](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch04-events/main.cpp) in the reference project. Still have that `wave.hpp`? We can finally swap the Enter counter back out for the logic analyzer. This time let's [turn off MOSI and then move the highlight away](../05-scope/24-channels.md) to see which of those changes the displayed `通道  3/4` (Channels 3/4) should follow.

## References

- [from_chars — cppreference](https://en.cppreference.com/w/cpp/utility/from_chars)
- [termios(3) — Linux man page](https://man7.org/linux/man-pages/man3/termios.3.html)
- [Xterm control sequences](https://invisible-island.net/xterm/ctlseqs/ctlseqs.html)
