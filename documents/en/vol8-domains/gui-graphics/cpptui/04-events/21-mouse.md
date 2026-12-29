---
title: "21 · Which Canvas Cell Did the Mouse Click"
chapter: 4
order: 21
description: "Click in the terminal and put a plus sign in reverse video under the mouse. Compare reports from the top left and bottom right to see where coordinates start and why rows and columns trade places."
tags: [host, cpp-modern, intermediate, 实战]
difficulty: intermediate
platform: host
cpp_standard: [23]
prerequisites: ["20 · Reading One `中` in Three Calls"]
related: ["22 · What the Program Does When Nobody Presses a Key"]
current_status:
  title: Work in progress
  detail: This early draft was written with an LLM. We’re sharing it now to get feedback.
  variant: polishing
translation:
  source: documents/vol8-domains/gui-graphics/cpptui/04-events/21-mouse.md
  source_hash: 7b55d03f9d02737e868187e46475ccf00350d90d7bf41f7a31d11a089619149b
  translated_at: '2026-12-29T06:17:39+00:00'
  engine: anthropic
  token_count: 1720
---

# 21 · Which Canvas Cell Did the Mouse Click

Find some compiler output in the terminal, hold down the left mouse button, and drag across it. You've probably selected a block of text. But suppose we want to drag a divider in our logic analyzer later. If the terminal is still selecting text for you, how will the divider know where you want to drag it?

The interesting part is that the program doesn't even have to open the mouse device. Just ask the terminal. A terminal that supports mouse reporting can encode what just happened as a sequence of bytes and send it to the program on standard input, just like the up arrow.

## Did we click row 35 or column 35

Suppose [the decoder we just wrote](./20-decoder.md) hands us `\x1b[<0;35;12M`. Remember `\x1b[35;12H` from writing text to the terminal? That instruction moves the cursor to row 35, column 12. If we read mouse reports the same way, on my 26-row terminal I'd practically be clicking the desk.

Look at [Mouse Tracking in the xterm manual](https://invisible-island.net/xterm/ctlseqs/ctlseqs.html). An SGR mouse report gives the button code, **column, then row**. The initial 0 together with the final uppercase `M` means a left button press with no modifiers. The report's `(35, 12)` counts from 1, so on the canvas that's `(34, 11)`. Hand this position back to the drawing code and the positioning instruction has to be `\x1b[12;35H`.

I want our future buttons to compare that `(34, 11)` directly with the position where they were drawn. If every button has to remember to subtract one from the terminal coordinates, just wait until you move a button into a window and the window subtracts one again. Have fun tracking that one down.

## When to report and which format to use

Create `pointer.hpp` in `~/my-tui/terminal`. Keep `session.hpp`, `decoder.hpp`, and the existing build targets. The `MouseMode` constructor sends two instructions. `?1002h` asks the terminal to report presses, releases, and drags across cell boundaries with a button held down. `?1006h` then asks it to write coordinates in the decimal format we just saw. One selects when to report, the other how to format the report.

```cpp
#pragma once
#include <charconv>
#include <iostream>
#include <optional>
#include <string_view>

namespace tui {
struct MouseMode {
    MouseMode() { std::cout << "\x1b[?1002h\x1b[?1006h" << std::flush; }
    ~MouseMode() { std::cout << "\x1b[?1006l\x1b[?1002l" << std::flush; }
    MouseMode(const MouseMode&) = delete;
    MouseMode& operator=(const MouseMode&) = delete;
};

struct Pointer {
    enum Action { down, move, up, wheel_up, wheel_down } action;
    int x, y;
};

inline std::optional<Pointer> pointer(std::string_view s) {
    if (!s.starts_with("\x1b[<")) return {};
    s.remove_prefix(3);
    auto field = [&](int& value, char stop) {
        if (s.empty()) return false;
        auto end = s.data() + s.size();
        auto [p, ec] = std::from_chars(s.data(), end, value);
        if (ec != std::errc{} || p == end || *p != stop) return false;
        s.remove_prefix(p - s.data() + 1);
        return true;
    };
    int button, x, y;
    if (!field(button, ';') || !field(x, ';') || s.empty()) return {};
    char last = s.back();
    if (!field(y, last) || !s.empty() || x <= 0 || y <= 0) return {};
    --x;
    --y;
    if (button == 0 && last == 'm') return Pointer{Pointer::up, x, y};
    if (last != 'M') return {};
    if (button == 0) return Pointer{Pointer::down, x, y};
    if (button == 32) return Pointer{Pointer::move, x, y};
    if (button == 64) return Pointer{Pointer::wheel_up, x, y};
    if (button == 65) return Pointer{Pointer::wheel_down, x, y};
    return {};
}
}  // namespace tui
```

Follow those bytes through `pointer`. Strip off `ESC [ <` and we're left with `0;35;12M`. The first `field` calls [C++17's `std::from_chars`](https://en.cppreference.com/w/cpp/utility/from_chars.html) to read 0 and gets the position `p` where it stopped. It has to stop right at the semicolon before we can skip that, too, and continue on to 35. The final 12 is followed by an action marker. Here we use `s.back()` to find that marker first, then check that there are no extra bytes after parsing and that the marker and button code go together.

Change the final `M` to a lowercase `m` and the same 0 means a left button release. Drag with the left button down and the button field gains 32 to indicate motion. We recognize wheel up and wheel down as 64 and 65 respectively. `Pointer` keeps the action and canvas coordinates, so by the time we draw a button we won't have to know those numbers anymore.

::: warning Decoding coordinates doesn't mean the click landed on a button
`pointer` rejects nonpositive raw coordinates, but it doesn't have the canvas dimensions and can't check the right and bottom bounds. This version recognizes only the combinations above. It returns an empty result for middle or right clicks or reports with modifiers. Some terminals also reserve Shift-drag for selecting text. We haven't enabled `1003`, so don't expect hover notifications just from moving the mouse.
:::

## Use a plus sign as a brush

The most direct way to check this conversion is to draw a `+` where you just clicked. But I'd like to keep a check we can run without a mouse, too. Replace `~/my-tui/main.cpp` with the following:

```cpp
#include "terminal/decoder.hpp"
#include "terminal/pointer.hpp"
#include "terminal/session.hpp"
#include <format>

int main(int argc, char**) {
    if (argc == 1) {
        for (auto s : {"\x1b[<0;1;1M", "\x1b[<0;88;26M"}) {
            auto p = tui::pointer(s);
            if (!p) return 1;
            std::cout << p->x << ',' << p->y << '\n';
        }
        return 0;
    }
    auto session = tui::Session::open();
    if (!session) return 1;
    tui::MouseMode mouse;
    tui::Decoder decoder;
    char byte;
    while (read(0, &byte, 1) == 1) {
        decoder.push({&byte, 1});
        auto input = decoder.pop();
        if (!input) continue;
        if (*input == "q" || *input == "\x03") break;
        if (auto p = tui::pointer(*input)) {
            std::cout << std::format("\x1b[{};{}H\x1b[7m+\x1b[0m", p->y + 1, p->x + 1)
                      << std::flush;
        }
    }
}
```

The `argc == 1` section at the start gives `pointer` the top left and bottom right corners of a window 88 columns wide and 26 rows high. If you deliberately remove `--x` and `--y`, looking only at the plus sign in the terminal makes it easy to confuse this conversion with the one we do on output. Here we print the intermediate result separately so we can see the canvas coordinates directly. `if (!p)` checks only whether we recognize the report. You still need to verify the numbers yourself.

We open a [terminal session](./19-session.md) only if there's an extra argument. We construct `session` first, then `mouse`. On exit the order is exactly reversed. The `MouseMode` destructor changes the final `h` of the switches to `l` to disable the two modes in turn, then the session switches back to the main screen. We also prohibit copying `MouseMode` so a copy can't be destroyed first and turn off reporting while the program is still using it.

In the loop, only recognized reports can draw a plus sign. Presses, drags, releases, and wheel events all take the same branch. We add one back to each coordinate in row, column order, use `\x1b[7m` to select reverse video, write `+`, and immediately reset the style. To see the raw report, record a separate copy of the bytes in hexadecimal before `pointer`. Don't send control sequences from the input straight back to the terminal.

Build in `~/my-tui`:

```bash
cmake -S . -B build
cmake --build build --parallel 2
ctest --test-dir build --output-on-failure
```

<details>
<summary>Excerpts from the build and the two text tests</summary>

```text
[ 83%] Built target tui
[100%] Built target text_test
```

```text
100% tests passed out of 2
```

</details>

Run without arguments to see the two reports we set aside:

```bash
./build/tui
```

![The two offline decoding calls print 0,0 and 87,25 respectively](../images/terminal/mouse.png)

Why am I insisting you look at the second line? At the top left, both coordinates are 0. Even if you swapped the two numbers, you couldn't tell from the first line. If the second line comes out as `25,87`, go back and check which one you treated as the column.

## Try drawing a diagonal line with the mouse

Run this in a terminal that supports the mouse modes above:

```bash
./build/tui live
```

Click each of the four corners and the center, then move the mouse away and see whether any plus signs are off by one cell. Next, hold the left button and slowly drag a diagonal line. Drag fast and you may even get gaps in the line. The program puts a plus sign only at positions it gets reports for. It doesn't join adjacent points. Press lowercase `q` or `Ctrl+C` to exit.

![A 32-column, 9-row terminal with a plus sign in reverse video at each corner and seven more arranged diagonally in the middle](../images/terminal/mouse-live.png)

To make it clear which points weren't drawn, I replayed clicks in the four corners for `live`, then pressed at column 7, row 2, and sent a motion report only every three columns to the right and one row down. That's where those gaps in the middle came from.

You can also replace the two offline inputs with `"\x1b[<64;5;5M"` and `"\x1b[<0;5;5m"`. Both give `(4, 4)`, but one is a scroll and the other a button release. To tell them apart, you'll need to print `p->action` separately or look at `Pointer` in a debugger.

There's one thing this little program hasn't sorted out yet. Press Esc on its own and `decoder.pop()` decides to wait and see. The program then goes straight back into `read` to wait for the next byte. If you take your hand away, who's going to tell the decoder it's waited long enough? We really do need to think about [what the program does when nobody presses a key](./22-loop.md).

Both ways of running the program are in [`examples/lesson20.cpp`](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch04-events/examples/lesson20.cpp). For the coordinate conversion, compare with [`terminal/pointer.hpp`](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch04-events/terminal/pointer.hpp).

## References

- [termios(3) — Linux man page](https://man7.org/linux/man-pages/man3/termios.3.html)
- [poll(2) — Linux man page](https://man7.org/linux/man-pages/man2/poll.2.html)
- [Xterm control sequences](https://invisible-island.net/xterm/ctlseqs/ctlseqs.html)
