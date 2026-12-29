---
title: "20 · Reading One `中` in Three Calls"
chapter: 4
order: 20
description: "One `中` can take three reads, and two keystrokes can arrive in one read. Give the decoder some deliberately fragmented input to see what it's waiting for and when it should stop waiting."
tags: [host, cpp-modern, intermediate, 实战]
difficulty: intermediate
platform: host
cpp_standard: [23]
prerequisites: ["19 · Who Restores the Terminal When the Program Exits"]
related: ["21 · Which Canvas Cell Did the Mouse Click"]
current_status:
  title: Work in progress
  detail: This early draft was written with an LLM. We’re sharing it now to get feedback.
  variant: polishing
translation:
  source: documents/vol8-domains/gui-graphics/cpptui/04-events/20-decoder.md
  source_hash: 5ef91b16451353eb625637b415ac92d87e6e421816864b3e92b61dd16e8f06b6
  translated_at: '2026-12-29T06:15:12+00:00'
  engine: anthropic
  token_count: 1726
---

# 20 · Reading One `中` in Three Calls

The input method has just sent the program `中`. With our [one-byte read](./18-input-mode.md), the first call gives us `E4`. Remember what we'll get if we pass that to [the `decode` function we wrote earlier](../02-text/08-utf8.md) right now?

`U+FFFD`, the replacement character. Feed it `B8` and `AD` separately and we get two more replacement characters. What's going on? All three bytes arrived. We didn't lose a single one!

The trouble is that we originally wrote `decode` in `base/utf8.hpp` to read an existing piece of text. If the string we give it ends here, of course it can say that the character is incomplete. Now we're reading from a terminal. The `read` has ended, but the input hasn't. Even with a buffer big enough for several lines of text, [a single `read`](https://man7.org/linux/man-pages/man2/read.2.html) isn't guaranteed to stop right at a character boundary.

## Some bytes can wait. Others leave us guessing

`E4` is straightforward. Under UTF-8, two continuation bytes of the form `10xxxxxx` should follow it. Set it aside, keep waiting when `B8` arrives, and pass the lot to `decode` once `AD` gets here. This time it'll recognize the character.

Let me give you a different byte, hexadecimal `1B`. Which key did the user press?

Esc is a perfectly good answer. But what if I just pressed the up arrow? In xterm's usual normal cursor key mode, the up arrow sends `1B 5B 41`, or `ESC [ A`. The first byte can be a key on its own or just the start of a sequence. If we insist on waiting for the next byte, a reader pressing Esc to close a dialog will have to hit another key before the dialog agrees to close.

We're far from the first to run into this. [The ncurses `wgetch` manual](https://invisible-island.net/ncurses/man/curs_getch.3x.html) specifically explains why it waits a little while when identifying function keys. Wait too little and a slow arrow key sequence can be mistaken for several inputs. Wait too long and a lone Esc feels sluggish. I'd like the code that manages time to decide exactly how long to wait. All the decoder needs to know is “Can we wait a bit longer?”

## How much comes in and how much goes out

Back in `~/my-tui`, put the new file alongside `session.hpp` from our [session](./19-session.md). You can run this even if the directory already exists:

```bash
mkdir -p terminal
```

In `terminal/decoder.hpp`, give the decoder some storage, `bytes_`, that persists across reads. `push` each batch in as we read it and call `pop` once whenever we want to take out one item of input. Watch for when we can delete bytes from `bytes_`.

```cpp
#pragma once
#include "../base/utf8.hpp"
#include <optional>
#include <string>

namespace tui {
class Decoder {
    std::string bytes_;

public:
    void push(std::string_view input) { bytes_.append(input); }
    bool pending() const { return !bytes_.empty(); }

    std::optional<std::string> pop(bool expired = false) {
        if (bytes_.empty()) return {};
        auto take = [&](std::size_t n) {
            auto part = bytes_.substr(0, n);
            bytes_.erase(0, n);
            return part;
        };
        auto first = static_cast<unsigned char>(bytes_[0]);
        if (first == 27) {
            if (bytes_.size() == 1 && !expired) return {};
            if (bytes_.size() > 1 && bytes_[1] == '[') {
                for (std::size_t i = 2; i < bytes_.size(); ++i) {
                    if (bytes_[i] < ' ') return take(i);
                    if (bytes_[i] >= '@' && bytes_[i] <= '~') return take(i + 1);
                }
                if (!expired && bytes_.size() < 40) return {};
                return take(bytes_.size());
            }
            return take(1);
        }
        std::size_t need = first < 0xc2 || first > 0xf4 ? 1
                           : first < 0xe0               ? 2
                           : first < 0xf0               ? 3
                                                        : 4;
        if (bytes_.size() < need && !expired) {
            std::size_t i = 1;
            while (i < bytes_.size() && (bytes_[i] & 0xc0) == 0x80) ++i;
            if (i == bytes_.size()) return {};
        }
        auto rune = decode(bytes_);
        auto part = take(rune.bytes);
        return rune.value == 0xfffd ? "\ufffd" : part;
    }
};
}  // namespace tui
```

The only place that actually removes bytes is `take(n)`. By contrast, `return {}` leaves the buffer completely alone and just tells the caller we got nothing this time. Have we read everything, or is there half a character left? Ask `pending()` and we can tell the difference. Using [C++17's `std::optional`](https://en.cppreference.com/w/cpp/header/optional.html) for “no result yet” means the caller doesn't need to pick a special character to represent waiting.

Start with the part below that computes `need`. A code point (the number Unicode assigns to a character) takes one to four bytes in UTF-8. `E4` falls in the three-byte range. Suppose the second byte is an uppercase `A`. We've only received two bytes. Do we still need to wait for the third? No. The top two bits of `A` are already wrong. The inner `while` checks whether all the following bytes we have so far look like continuation bytes. As soon as one doesn't, we let `decode` handle the input at hand.

Our earlier `decode` returns `Rune{0xfffd, 1}` here, meaning the initial byte is invalid and we need to take just one byte. So the next `pop` can still retrieve the `A` intact. For a valid `E4 B8 AD`, `rune.bytes` is 3 and `take` consumes all three at once. This layer stops at code points. To display an accent together with the preceding letter, we still leave that to `next_glyph` on the canvas side.

## The A in an arrow key and the A I typed

Look back up at `first == 27`. That's hexadecimal `1B`. If the next byte is `[`, the two form a Control Sequence Introducer (CSI). We search from index 2 for a final byte in the range `@` through `~` and take it along with everything before it. So the `A` in `ESC [ A` belongs to the up arrow. Only another `A` after that would be an ordinary letter. If we encounter a control byte with a value below space along the way, we take the part before it first and leave that byte for the next `pop`.

A lone Esc waits while `expired` is false. Only when it becomes true do we hand Esc over. Notice there's not a single clock in `Decoder`. When we hook it into the [event loop](./22-loop.md), the code outside will keep track of the deadline and pass `true` when the time comes. Today `main.cpp` makes that decision directly so you won't have to time your keystrokes just right.

Replace `~/my-tui/main.cpp` with the following. There's no need to actually open a session.

```cpp
#include "terminal/decoder.hpp"
#include <iostream>

int main() {
    tui::Decoder input;
    for (auto part : {"\xe4", "\xb8", "\xad"}) {
        input.push(part);
        std::cout << input.pop().value_or("等待") << '\n';
    }
    input.push("\x1b[");
    if (input.pop()) return 1;
    input.push("A\x1b");
    if (input.pop() != "\x1b[A" || input.pop() || input.pop(true) != "\x1b") return 1;
    std::cout << "Up, Esc\n";
}
```

I've deliberately split the two calls to `push` at a particularly awkward spot. The first batch is `ESC [` and the second is `A ESC`. One batch contains just the first part of a key, while the next holds both the end of that key and the whole of the next one. Follow the last `if`. The first call must take three bytes, the second must take nothing, and only the third gets the lone Esc. Get any step wrong and we return 1.

## How much time elapsed between the two waits

Compile in `~/my-tui` with the existing configuration. The last command feeds the prepared bytes straight to the decoder:

```bash
cmake -S . -B build
cmake --build build --parallel 2
ctest --test-dir build --output-on-failure
./build/tui
```

<details>
<summary>Build log for tui and results of the existing tests</summary>

```text
[ 33%] Building CXX object CMakeFiles/tui.dir/main.cpp.o
[ 66%] Built target tui
```

```text
100% tests passed out of 2
```

</details>

![The decoder prints `等待` (Waiting) twice in a row, gets `中` on the third try, then recognizes Up and Esc](../images/terminal/decoder.png)

See how the program ran straight through? `等待` is the text `value_or` chose to print, meaning we can't take out a complete code point just yet. The program itself didn't stop and wait. Thanks to that distinction, even if we're left holding half a Chinese character later, the interface will still have time to draw the next frame.

::: warning 40 is the threshold for giving up on waiting
This code scans the CSI bytes we've already received first. If it can't find the end, it waits only if the timeout hasn't expired and the total length is under 40 bytes. Otherwise it hands over the entire sequence so far. One `push` can bring in more than 40 bytes, so it doesn't cut the sequence off at exactly 40. Nor does it cover every xterm mode. For instance, `ESC O A` in application cursor key mode won't be combined into an up arrow. When comparing [the four finished programs](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/tree/main/code/volumn_codes/vol8-labs/cpptui/ch10-showcase), pay attention to which keys and sequences each one supports.
:::

Try creating another `Decoder` and pushing only `"\xe4\xb8"` into it. An ordinary `pop()` keeps waiting, but `pop(true)` gives you a replacement character. Now ask `pending()`. Why is there still a byte left? Look back at `rune.bytes` for malformed input and you'll know what you'll get if you try again.

Next, replace `"A\x1b"` in the main program with `"A\x1b["`, rebuild, and run. This time the timeout gives us `ESC [`, so the original check for a lone Esc will fail and you won't see `Up, Esc`. Restore the original when you're done.

The complete example is in [`examples/lesson19.cpp`](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch04-events/examples/lesson19.cpp) and [`terminal/decoder.hpp`](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch04-events/terminal/decoder.hpp). There's another kind of input that starts with `ESC [` but ends in `M`, with several numbers in between. That's [you clicking the mouse in the window](./21-mouse.md).

## References

- [termios(3) — Linux man page](https://man7.org/linux/man-pages/man3/termios.3.html)
- [poll(2) — Linux man page](https://man7.org/linux/man-pages/man2/poll.2.html)
- [Xterm control sequences](https://invisible-island.net/xterm/ctlseqs/ctlseqs.html)
