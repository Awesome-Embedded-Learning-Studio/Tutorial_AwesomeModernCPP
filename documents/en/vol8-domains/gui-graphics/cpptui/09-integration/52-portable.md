---
title: "52 · Feeding Keystrokes from Different Systems to the Same UI Code"
chapter: 9
order: 52
description: "For the same down arrow, a terminal sends ESC [ B and the Windows console can also report a release. Let's make both kinds of input move the list down just one row."
tags: [host, cpp-modern, intermediate, 实战]
difficulty: intermediate
platform: host
cpp_standard: [23]
prerequisites: ["51 · Checking the Screen and Input After Exit with a Pseudoterminal"]
related: ["53 · Turning an Interaction into a Repeatable Test"]
current_status:
  title: Work in progress
  detail: This early draft was written with an LLM. We’re sharing it now to get feedback.
  variant: polishing
translation:
  source: documents/vol8-domains/gui-graphics/cpptui/09-integration/52-portable.md
  source_hash: 713121028f1519f6b1aefd4475d4d2bd728ee936e176962a7a4850f58df59d56
  translated_at: '2026-12-29T06:22:06+00:00'
  engine: anthropic
  token_count: 1639
---

# 52 · Feeding Keystrokes from Different Systems to the Same UI Code

Here's an idea. If you want to bring TinyScope to Windows, just add another check in `Scope::update`. Where we recognize `"\x1b[B"` now, recognize `0x28` as well, and we'll be able to move down and select MOSI.

If you've already opened your editor, hold on a second. Write `0x28` into a string as a byte and do you know what other key will make the cursor move down?

The opening parenthesis, `(`.

You can check that in a Linux terminal with `printf '(' | od -An -tx1`. So where did `0x28` come from? In Microsoft's virtual-key code table, `VK_DOWN` really is `0x28`, and `VK_UP` is `0x26`. But that's the value of a field in a keyboard event, and we just tried to compare it with a piece of text. <RefLink :id="1" preview="Windows identifies keys by virtual-key codes. The value of VK_DOWN is 0x28." />

## How many things can the program receive for one press of Down

In [the terminal we used earlier](../04-events/20-decoder.md), with cursor keys in normal mode, press `↓` and the program can read three bytes: `Esc`, `[`, and `B`. Together the first two are one spelling of the Control Sequence Introducer, abbreviated CSI, so you'll also see `CSI B`. Switch to application cursor key mode and xterm can send `Esc O B` instead. We haven't even changed operating systems and we already have two spellings for the same key. <RefLink :id="2" preview="The Cursor Keys table in XTerm Control Sequences lists the different prefixes for normal and application modes." />

Let's read input another way. On Windows, use `ReadConsoleInputW` to read input records from the console. When you come across a keyboard event, you can get `wVirtualKeyCode` from its `KEY_EVENT_RECORD`. Check `bKeyDown` next to it, too. It tells you whether the key went down or came up. As your finger presses and releases the key, the program can see `0x28` twice. <RefLink :id="3" preview="KEY_EVENT_RECORD stores the press or release flag, repeat count, virtual-key code, and translated character separately." />

If we move down the list both times, we start at SCK and by the time you lift your finger we're at MISO. You pressed the key just once, but we've managed to skip right over MOSI in the middle.

I'd like to give the person writing the list a little less to worry about. Can we agree that whoever has the byte string interprets the byte string, and whoever has the console record interprets the record? By the time we reach the list, all it needs to know is whether you want to go up, go down, or stay put.

## Where to translate keystrokes into actions

Create `keys.hpp` in `~/my-tui/terminal`. Leave the running dashboard alone this time. We'll take the four-row channel list out and try it on its own first.

```cpp
#pragma once
#include <string_view>

namespace tui {
enum class Arrow { up, down, other };

inline Arrow from_sequence(std::string_view s) {
    if (s == "\x1b[A") return Arrow::up;
    if (s == "\x1b[B") return Arrow::down;
    return Arrow::other;
}

inline Arrow from_virtual_key(unsigned key, bool pressed) {
    if (!pressed) return Arrow::other;
    if (key == 0x26) return Arrow::up;
    if (key == 0x28) return Arrow::down;
    return Arrow::other;
}

inline int select(int row, Arrow key) {
    if (key == Arrow::up) return (row + 3) % 4;
    if (key == Arrow::down) return (row + 1) % 4;
    return row;
}
}  // namespace tui
```

Read backward from `select` at the bottom. Moving up from row 0 wraps to row 3. Moving down from the last row wraps back to row 0. There's no `Esc` in sight anymore, so why is there still a 4 in here?

Because all we've changed is **how the input is represented**. The number of rows in the list and whether it wraps are still up to the person writing this interface. Put the wrapping logic into `from_virtual_key` as well and the Windows side would have to know whether you're selecting a channel or [choosing a chip in the configurator](../07-board/39-scrolling.md). There are five chips over there! If we really wanted to share this header across several programs, I'd move `select` next to the list and leave only the two translation functions for the platform-specific code.

In a GUI with several widgets, moving focus changes what a key does. Press `↓` with focus on the channel list and we want to select the next row. With focus in a multiline text field, you probably want to move the insertion cursor down instead. Both widgets recognize the same key, but what each should do depends on which one the interface delivers the event to. That's why I called it `Arrow::down`. I didn't dare call it “select next row.”

## Include the release even without a Windows computer

Create `keys_test.cpp` in `~/my-tui`. `a` is the row number after the terminal sends a complete sequence. `b` starts in the same place but goes through one extra step to handle the key release.

```cpp
#include "terminal/keys.hpp"
#include <iostream>

int main() {
    int a = tui::select(0, tui::from_sequence("\x1b[B"));
    int b = tui::select(0, tui::from_virtual_key(0x28, true));
    b = tui::select(b, tui::from_virtual_key(0x28, false));
    if (a != 1 || b != a) return 1;
    if (tui::select(0, tui::from_sequence("\x1b[A")) != 3) return 1;
    if (tui::select(0, tui::from_virtual_key(0x26, true)) != 3) return 1;
    std::cout << "CSI B and VK_DOWN: row " << a << '\n';
}
```

One check I'm not willing to leave out is `a != 1`. If all we asked was whether `b` equaled `a`, we could change both translation functions to always return `Arrow::other`. Neither side would move and the comparison would still pass. We know MOSI is on row 1, so let's put that in the test, too. The next two statements move up from row 0 specifically to check where the ends of the list wrap around.

Add this little program to the end of `CMakeLists.txt` in the project root:

```cmake
add_executable(keys_test keys_test.cpp)
target_link_libraries(keys_test PRIVATE base)
```

```bash
cmake -S . -B build
cmake --build build --target keys_test
./build/keys_test
```

![The key translation test prints CSI B and VK_DOWN: row 1 in a Linux terminal. Both simulated inputs selected index 1](../images/terminal/keys.png)

Now temporarily comment out the line in `from_virtual_key` that filters out releases, rebuild, and run `keys_test`. This time `b` reaches 1 on the press and moves again to 2 on release. The program never makes it to the print statement. Type `echo $?` immediately afterward and the exit status of 1 will reveal the difference. Remember to put the check back, rebuild, and run again.

## Give it another genuine down arrow

Try replacing `"\x1b[B"` on the `a` line with the `"\x1bOB"` we mentioned earlier. That's a down arrow, too, but our little program doesn't recognize it. If we add it to `from_sequence`, is running just this test enough?

Go back to `pop` in `terminal/decoder.hpp`. It looks for the end of a sequence only if `Esc` is followed by `[`. If the second byte is `O`, right now it hands back an `Esc` on its own first. No matter how carefully we write the translation function downstream, it'll never get a complete `Esc O B`. That's why I kept this experiment in `keys_test` rather than announcing the dashboard was ready to run on another system. Restore the original input when you're done.

::: warning We can ignore a release, but what about holding a key down?
A Windows key record also carries `wRepeatCount`. When you hold a key down, several repeats may be reported separately or combined in a single record. We've passed only the key code and the key-down flag. We haven't verified that the two forms of input move through the same number of rows when you hold the key down. If you want continuous scrolling with an arrow key held down, decide where to expand those repeat counts first.
:::

Leave [keys.hpp](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch09-integration/terminal/keys.hpp) and [keys_test.cpp](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch09-integration/keys_test.cpp) where they are and look at the finished project's [terminal adapter code](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/tree/main/code/volumn_codes/vol8-labs/cpptui/ch10-showcase/libs/terminal/src). Find `ReadConsoleInputW` in `windows.cpp`, then `Key::kDown` in `decoder.cpp`. You'll see both normal and application cursor key sequences listed there. Our earlier test simulated only two fields of the input record. We didn't run this code in a Windows console. <RefLink :id="4" preview="Microsoft's example shows how to read records one at a time from the console input buffer and dispatch them by event type." />

If we can manufacture a key release ourselves, could we [record the keys you pressed in TinyScope](./53-replay.md) and have the program press them all over again every time we change the interface?

<ReferenceCard title="References">
  <ReferenceItem :id="1" author="Microsoft" title="Virtual-Key Codes" url="https://learn.microsoft.com/en-us/windows/win32/inputdev/virtual-key-codes" />
  <ReferenceItem :id="2" author="Thomas E. Dickey" title="XTerm Control Sequences" chapter="Cursor Keys" url="https://invisible-island.net/xterm/ctlseqs/ctlseqs.html" />
  <ReferenceItem :id="3" author="Microsoft" title="KEY_EVENT_RECORD structure" url="https://learn.microsoft.com/en-us/windows/console/key-event-record-str" />
  <ReferenceItem :id="4" author="Microsoft" title="Reading Input Buffer Events" url="https://learn.microsoft.com/en-us/windows/console/reading-input-buffer-events" />
</ReferenceCard>
