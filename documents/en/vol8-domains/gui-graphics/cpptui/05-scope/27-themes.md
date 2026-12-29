---
title: "27 · Changing TinyScope's Colors"
chapter: 5
order: 27
description: "Switch the labels and traces together, compare the default foreground with palette white, and see if the renderer notices a change in color alone."
tags: [host, cpp-modern, intermediate, 实战]
difficulty: intermediate
platform: host
cpp_standard: [23]
prerequisites: ["26 · Where the Divider Goes When You Press Esc Mid-Drag"]
related: ["28 · Using the Logic Analyzer Without Color or a Mouse"]
current_status:
  title: Work in progress
  detail: This early draft was written with an LLM. We’re sharing it now to get feedback.
  variant: polishing
translation:
  source: documents/vol8-domains/gui-graphics/cpptui/05-scope/27-themes.md
  source_hash: 91b3fb5426d217bcc2990bec71fe71fdef42e0756fcdecd1cd26ea04f027ab9d
  translated_at: '2026-12-29T06:16:34+00:00'
  engine: anthropic
  token_count: 1352
---

# 27 · Changing TinyScope's Colors

What's the difference between white text in a terminal and white text in a terminal?

No, that's not a typo. If you use a light terminal background, this one command might do a better job of explaining it than I could. Quit TinyScope first, then try this in Bash:

```bash
printf '\033[0mSCK  默认样式\033[37m    SCK  白色\033[0m\n'
```

Are both copies of SCK equally bright? Even if they look identical this time, switch to a terminal theme with the opposite background and try again.

The `0` on the left resets the character attributes, so the text takes the terminal's default foreground color. The `37` on the right selects the palette entry called white. A light theme can have a dark default foreground and still use a very light color for white. If the program helpfully paints all your text white, you may find yourself squinting to see it.

## Give the clock drawing code one less decision

Open `scope.hpp` and look for `colors[i]` in `frame`. The first occurrence is in `c.put` to color the channel name. A couple of lines later, we pass it to `wave` to draw the trace. Give those two places separate color settings, and one day you'll remember to change only one of them. You'll have a cyan label on the left and be looking for a green line on the right.

I'd rather the waveform function concern itself with high and low levels. Let's name a color by its job, say, the color for the clock trace. To find out whether that means cyan or bright green in this theme, look in a shared table. GUI toolkits call this job a **color role**. Look at [Qt's QPalette](https://doc.qt.io/qt-6.8/zh/qpalette.html) and you'll see `Button` and `ButtonText` for the button background and its text. The application can swap out the whole palette, and the code drawing the label can keep asking for `ButtonText`.

We don't need that many roles. TinyScope's four signals have a fixed order, so we'll reuse the indices into `tui::names`. For SCK, the first signal, take the first number from each table. These are terminal SGR codes for character attributes. Look up `Character Attributes` in the [xterm control sequences](https://invisible-island.net/xterm/ctlseqs/ctlseqs.html).

| Channel | Initial colors | One press of T | Two presses of T (default style) |
| --- | --- | --- | --- |
| SCK clock | 36 cyan | 92 bright green | 0 |
| MOSI transmit | 33 yellow | 96 bright cyan | 0 |
| MISO receive | 35 magenta | 93 bright yellow | 0 |
| CS chip select | 34 blue | 95 bright magenta | 0 |

The second theme even changes the hues. If you memorized “cyan means SCK” from the first theme, after the switch you'll end up on MOSI. We'd better keep the channel names.

## Why three presses of T might not restore the original colors

Starting from [the version with a draggable divider](./26-splitter.md), create `tiny_scope.hpp` in `~/my-tui`:

```cpp
#pragma once
#include "ui/splitter.hpp"

struct TinyScope : DragScope {
    int theme = 0;
    bool update(const tui::Event& e, tui::Size size) {
        if (e.text == "T" || e.text == "t") {
            constexpr std::array<int, 4> styles[] = {
                {36, 33, 35, 34}, {92, 96, 93, 95}, {0, 0, 0, 0}};
            theme = (theme + 1) % 3;
            colors = styles[theme];
            return true;
        }
        return DragScope::update(e, size);
    }
    tui::Canvas frame(tui::Size s) const {
        auto c = Scope::frame(s);
        if (s.cols >= 46 && s.rows >= 14) c.put(27, 13, "←→ 调宽  T 换色");
        return c;
    }
};
```

On `T` or `t`, `theme` goes from 0 to 1, and `Scope`'s `colors` gets `styles[1]`. Press twice more and we get 2, then 0 again. Other inputs still go to `DragScope::update`, and there's no need to move the divider back just to change colors.

Didn't we just say, when we [wrote the channel switches](./24-channels.md), that we should avoid storing something twice if we can derive it? Now that we have `theme`, why keep `colors` as well?

Because `Scope::frame`, which we're reusing, already reads `colors`. I wanted to leave most of the old code alone, and that has a price. If you edit `styles[0]` but forget the initial value of `colors` in `Scope`, startup and three presses of T both give you theme 0, yet the colors can differ. Try temporarily replacing 36 with 31 in `styles[0]`. If we let users customize themes later, I'd keep the table and the active theme together and have the drawing code look up colors by theme number.

`Scope::frame` still redraws the traces from the same simulated data in `wave.hpp`. I've left a little extra space in the footer. The hint about switching colors appears only when the window is at least 46 columns by 14 rows. Shrink it to 45 columns and the hint goes away. T still works. Would you discover that shortcut in a narrow window if you hadn't read this article? Once we have a few more keys, we'll probably need help you can bring up at any time.

## Can a differential renderer spot a change when the text stays put

Replace `main.cpp` with this version:

```cpp
#include "tiny_scope.hpp"

int main(int argc, char** argv) {
    TinyScope scope;
    return tui::run(scope, argc, argv);
}
```

Run the following from the project root:

```bash
cmake -S . -B build
cmake --build build --parallel 2
ctest --test-dir build --output-on-failure
```

```text
100% tests passed out of 2
```

Use `./build/tui --plain 48 14` to see the extra hint at the bottom.

If you save a plain-text copy of each theme and compare them, you probably won't find a difference. `plain()` just concatenates the `text` in each cell. The [differential renderer](../03-canvas/15-delta.md) compares the entire `Cell`. If `ink` changes, even the very same `─` has to go back to the terminal.

![One press of T in interactive mode turns SCK bright green and MOSI bright cyan. Labels and traces change together](../images/terminal/theme.png)

Run `./build/tui` directly. With the unmodified code above, I pressed T three times in a pseudoterminal. The first press switched to bright colors, the second gave all four channels the default style, and the third restored the original palette. Try turning SCK off with Space before changing themes. Do the three letters SCK on the left still change color? The channel-off message on the right never gets `colors[i]`, so it keeps the default style. The disabled channel still takes up its three rows. To give the traces more horizontal space, press ← or drag the divider to the left.

::: warning No visible difference doesn't mean the program didn't change colors
Press Q to quit. Temporarily change the third palette to `{37, 37, 37, 37}`, rebuild, and press T twice. Compare that with our opening command. The two colors can look very similar on screen. Conversely, using two different codes in `ink` doesn't guarantee that text will stand out against the background. Restore `{0, 0, 0, 0}` and any initial colors you changed, then rebuild.
:::

There's another reason to keep the third palette. With all four traces in one color and only the keyboard to work with, can you tell at a glance which one Space will turn off? Let's [write a test for that screen](./28-keyboard.md).

Compare with [`tiny_scope.hpp`](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch05-scope/tiny_scope.hpp) and [`main.cpp`](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch05-scope/main.cpp).
