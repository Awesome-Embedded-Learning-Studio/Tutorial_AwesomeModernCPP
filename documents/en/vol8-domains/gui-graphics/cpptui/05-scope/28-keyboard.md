---
title: "28 · Using the Logic Analyzer Without Color or a Mouse"
chapter: 5
order: 28
description: "Turn off MOSI with the keyboard and check where Space will go without color cues. Then erase the focus arrow to see what a test of the program's numbers alone would miss."
tags: [host, cpp-modern, intermediate, 实战]
difficulty: intermediate
platform: host
cpp_standard: [23]
prerequisites: ["27 · Changing TinyScope's Colors"]
related: ["29 · If We Redraw Every Frame, Why Keep the Button Around"]
current_status:
  title: Work in progress
  detail: This early draft was written with an LLM. We’re sharing it now to get feedback.
  variant: polishing
translation:
  source: documents/vol8-domains/gui-graphics/cpptui/05-scope/28-keyboard.md
  source_hash: 590680a1ec21243d07ac2502e1db3fe8c35ef4493421031b99d24e6b7c45f17b
  translated_at: '2026-12-29T06:16:34+00:00'
  engine: anthropic
  token_count: 1421
---

# 28 · Using the Logic Analyzer Without Color or a Mouse

Here are two pictures. Ignore the waveforms on the right and look at the switches on the left. Which channel just went off? If you pressed Space now, which channel would change?

![The channel lists before and after: focus is on SCK both times, but the check mark on MOSI and the count at the top left have changed](../images/lesson27-focus.png)

For the first question, look for the missing `x` beside MOSI. For the second, find the little `>` to the left of SCK. Suppose I decide that `>` is taking up too much room and remove it. Space still works. The program knows it should turn off SCK. But how would *you* know?

## Take your hand off the mouse

Go back to `~/my-tui` and keep [the TinyScope we just gave a choice of colors](./27-themes.md). Make the terminal at least 48 columns wide by 14 rows high and run:

```bash
cmake -S . -B build
cmake --build build --parallel 2
./build/tui
```

Press T twice so all four signals use the terminal's default style. Then press ↓, Space, and ↑, and stop there. Your screen should match the right half of the picture above. You can answer both questions from that screen. Press ← once to move the divider one cell to the left. When you've had a look, press Q to quit. Ctrl+C also works.

When we clicked MOSI, focus moved there and the channel switched off. With the keyboard, we press ↓ and then Space. If all you wanted was to take a look at the next row, you can stop after ↓ and MOSI stays on. The keyboard actually gives you an extra choice here.

| What you want to do | Mouse | Keyboard |
| --- | --- | --- |
| Move focus without changing any switches | In this version, clicking a name also toggles the switch | Press ↑ or ↓ |
| Turn a channel on or off | Press in its name area on the left | Move to the channel and press Space |
| Give the waveforms one more column | Drag the divider one column left and release | Press ← once, or → to put it back |
| Change the palette | No corresponding button | Press T or t |

When testing an interface, I prefer to start with what people want to do. Had we written “click equals Space,” we'd have missed the difference in the first row.

## Get the same screen back without anyone pressing keys

Remember `./build/tui --plain 48 14` from [previewing a frame](../04-events/23-preview.md)? Run it now. Hey, why is MOSI back on? The command creates a new `TinyScope` and immediately asks it for the first frame. Nobody kept a record of the keys you pressed in the last process.

Fortunately, `update` only asks for an event and a window size. Create [`keyboard_test.cpp`](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch05-scope/keyboard_test.cpp) in `~/my-tui`. Let's have a little program repeat the actions we just took. We'll put the color change last this time to check whether switching themes also changes the channel we chose. Keep the existing `main.cpp`.

```cpp
#include "tiny_scope.hpp"

int main() {
    TinyScope scope;
    tui::Size size{48, 14};
    for (auto key : {"\x1b[B", " ", "\x1b[A", "\x1b[D", "T", "T"}) {
        scope.update({tui::Event::key, key}, size);
    }
    auto c = scope.frame(size);
    std::cout << c.plain();
    if (scope.focus != 0 || scope.enabled[1] || scope.split != 16) return 1;
    if (!c.plain().contains("通道  3/4") || !c.plain().contains("[ ] MOSI")) return 1;
    return c.at(0, 1).text == ">" && c.at(5, 1).ink == 0 ? 0 : 1;
}
```

The first sequence, `"\x1b[B"`, represents ↓ here. After that come Space, ↑, ←, and two presses of T. We construct `Event::key` directly, bypassing both the decoder and the terminal. This test won't catch a terminal sending arrow key sequences our code doesn't recognize. That's why we still need the hands-on run at the beginning.

Look at the line with `scope.focus != 0`. Down followed by Up should put us back on SCK, `enabled[1]` should now be off, and the divider should have moved from 17 to 16. Up to this point I could erase the whole screen and the checks would still pass as long as those member values didn't change.

So next we look for `通道  3/4` and `[ ] MOSI` in `plain()`. As for the arrow, finding a `>` somewhere isn't good enough. Put it at the start of the MISO row and you'd be looking at the wrong channel. We check `c.at(0, 1)`, the first cell on the SCK row. Nearby, `c.at(5, 1)` holds the S in SCK. With the third theme its `ink` should be 0. Color codes don't appear in plain text. We have to check the canvas itself.

## Which check catches a missing arrow

Add these two lines at the end of the project's `CMakeLists.txt` so the new target gets the include path and C++23 settings from `base`:

```cmake
add_executable(keyboard_test keyboard_test.cpp)
target_link_libraries(keyboard_test PRIVATE base)
```

Build and run it separately in `~/my-tui`. Run the last line immediately after the test to see its exit status.

```bash
cmake -S . -B build
cmake --build build --target keyboard_test
./build/keyboard_test
echo $?
```

![Keyboard replay in the terminal: MOSI is off, the arrow is back on SCK, the divider has moved one cell left, and echo prints exit status 0](../images/terminal/keyboard.png)

I got a 0 after that screen. Now open `scope.hpp` and find the line that draws focus:

```cpp
c.put(0, y, i == focus ? ">" : " ");
```

Temporarily replace it with:

```cpp
c.put(0, y, " ");
```

You don't have to reconfigure CMake this time. Rebuild `keyboard_test`, run it, and immediately type `echo $?`. Compare this output with the screenshot. The channel count hasn't changed, MOSI is still off, and even the traces look fine. Only `c.at(0, 1).text == ">"` fails. The exit status should change to 1. Put the original line back, rebuild, and check that you're back to 0.

::: warning Running ctest alone won't check that arrow in your own project yet
Those two lines told CMake how to build `keyboard_test`. You haven't registered it with CTest using `add_test`, and neither of the two old tests runs it for you. The reference project already registers `ui.keyboard`, so the test counts differ.
:::

We've borrowed two questions from web accessibility guidance. The W3C advises against relying on color alone to convey information and discusses the visibility of focus separately in its guidance on keyboard interaction.<RefLink :id="1" preview="Shape, text, or another cue should communicate state as well as color." /><RefLink :id="2" preview="Keyboard users need to see focus and distinguish it from selection." /> If we drew `[x]` on all four switches and used red and green to tell on from off, the third theme would make the whole thing unreadable. And you've just seen the reverse: you can tell which switches are on, but you have no idea which one Space will change.

One more question the test can't answer: even if `>` is right there in the first cell, can you see it clearly with your font and palette? Switch to another terminal theme you use and try to spot it again.

Every time TinyScope redraws, it creates a new `Canvas` and draws `>` again based on `focus`. We're about to write two buttons. [If we draw them every time, why keep them around](../06-widgets/29-widget-state.md)?

<ReferenceCard title="Can you see focus without color?">
  <ReferenceItem :id="1" author="W3C" title="Understanding SC 1.4.1: Use of Color" url="https://www.w3.org/WAI/WCAG22/Understanding/use-of-color.html" />
  <ReferenceItem :id="2" author="W3C" title="Developing a Keyboard Interface" chapter="Discernible and Predictable Keyboard Focus" url="https://www.w3.org/WAI/ARIA/apg/practices/keyboard-interface/" />
</ReferenceCard>
