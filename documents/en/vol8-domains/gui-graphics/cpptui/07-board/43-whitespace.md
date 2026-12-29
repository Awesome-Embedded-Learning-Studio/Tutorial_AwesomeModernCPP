---
title: "43 · Which Lines Can We Remove from the Form"
chapter: 7
order: 43
description: "We'll leave TinyBoard's text and hit areas where they are, use Ctrl+L to switch among heavy lines, light lines, and whitespace, then move one readout to see how it affects grouping."
tags: [host, cpp-modern, intermediate, 实战]
difficulty: intermediate
platform: host
cpp_standard: [23]
prerequisites: ["42 · The Progress Bar Is Still Moving, but the Project Name Has Changed"]
related: ["44 · Two Redraws: How Far Should the Spinner Turn"]
current_status:
  title: Work in progress
  detail: This early draft was written with an LLM. We’re sharing it now to get feedback.
  variant: polishing
translation:
  source: documents/vol8-domains/gui-graphics/cpptui/07-board/43-whitespace.md
  source_hash: 0ea0e21c38274e6957ac230313e64f42e78ea88b61aa88e6d58aadb4d85440c2
  translated_at: '2026-12-29T06:13:41+00:00'
  engine: anthropic
  token_count: 1438
---

# 43 · Which Lines Can We Remove from the Form

I'm putting the pictures first this time. See if you can tell whether USART is on, then check the sampling rate. Take your pick of the three pictures.

![The same area of TinyBoard in three layouts. The heavy and light versions both separate the columns with a vertical line. The whitespace version removes the divider but keeps the slider track below 21 Hz](../images/lesson41-frames.png)

Right, now could you find me a horizontal line in the bottom picture?

There really is one, just below 21 Hz. If I decided there were too many horizontal lines on screen and erased that one too, where would you go to drag the `#`?

## Who is that line for

The [TinyBoard we just finished](./42-snapshot.md) looks more like the bottom picture. I deliberately put the lines back in the other two this time. Two horizontal lines span the form, enclosing the settings between them, with Preview and History below. The vertical line in the middle separates the left and right columns. They're all there to tell you what belongs together. Take them away and no widget loses any of its clickable area.

The dashes on the slider track are rather interesting. Even if you delete just the statement in `Slider::paint` that draws them, the program still uses `track(s)` to decide whether you clicked the track. You just can't see where to click anymore. The `+` at the bottom right for resizing the window is much the same. Remove it and you can still drag the window bigger with the mouse, provided you know which cell to grab.

I'd keep the symbols that tell people where they can interact for now. For the lines that group things together, we've got other options to try.

## Move 21 Hz a little further away

Look at the third picture. “Selected F103C8” on the left and “Sampling rate 21 Hz” on the right happen to line up on the same row. Why is it still so easy to see 21 Hz as belonging with the slider below it rather than as a description of the chip model on the left?

On this 68-column form, the text on the left starts in column 2 and the group on the right starts in column 36. The left edges of the frequency and track line up exactly, on rows 12 and 13, without so much as one blank row between them. Look up at SPI on row 9 and there's a gap of two rows, 10 and 11.

People tend to group things that are close together. In interface design we often call that observation the [principle of proximity](https://lawsofux.com/law-of-proximity/). Enclosing elements within a clear boundary can also suggest a group, the [principle of common region](https://lawsofux.com/law-of-common-region/). The two cues can work together on a form, or get in each other's way. Move the frequency readout to row 10, right next to SPI, and leave the slider track on row 13. The number hasn't changed, but doesn't it read a bit like the operating frequency of SPI now?

I'd like to save that experiment for later and do it separately. If we erased the lines and moved the text at the same time and you found it easier to read, which change helped?

## Will the name we just typed survive a change of layout

Create `study.hpp` in `~/my-tui` and keep the original `board.hpp`. We'll switch layouts on the same running instance of `TinyBoard`. That way you don't have to start over on a half-edited project name or a task in progress just to see the next picture.

```cpp
#pragma once
#include "board.hpp"

struct BoardStudy : TinyBoard {
    int style = 0;
    bool update(const tui::Event& e, tui::Size s) {
        if (e.text == "\x0c" && layer == none) {
            style = (style + 1) % 3;
            return true;
        }
        return TinyBoard::update(e, s);
    }
    tui::Canvas frame(tui::Size s) const {
        auto c = TinyBoard::frame(s);
        if (!fits(s) || layer != none) return c;
        c.put(2, 21, "Ctrl+L 换版式");
        if (style == 2) return c;
        auto vertical = style == 0 ? "┃" : "│";
        auto horizontal = style == 0 ? "━" : "─";
        for (int y = 2; y <= 15; ++y) c.put(s.cols / 2 - 1, y, vertical);
        for (int x = 1; x < s.cols - 1; ++x) {
            c.put(x, 2, horizontal);
            c.put(x, 15, horizontal);
        }
        return c;
    }
};
```

`Ctrl+L` corresponds to `\x0c` here. With no floating window open, `style` goes from 0 to 1, then to 2 and back to 0. `frame` gets a fresh canvas from `TinyBoard::frame` each time, so when we pick 2 we can just return. We don't have to track down the hundred-odd cells we drew lines in last time and change them back to spaces one by one. Remember [why the renderer keeps the previous frame](../03-canvas/15-delta.md)? Now it's the renderer's turn to compare the frames and see what needs erasing.

I put the vertical line one column to the left of the start of the right pane, column 33 at a width of 68. The project name starts at column 2 and takes at most 28 columns. Even the rightmost cell of the editor reaches only 29. The track on the right starts in column 36. Check those two numbers and you'll know whether the vertical line will touch any text in reverse video. We draw the vertical line first and the horizontal ones afterward, so the intersections at the top and bottom keep just the horizontal line. We haven't pieced together any extra junctions.

::: warning With a window open, even the original dividers disappear
The code lets `TinyBoard` finish drawing first. The canvas we get back may already have a History window you've dragged anywhere you like. Add the vertical line last and it could run right through the window. Here we return immediately if there's a floating window, skipping even the hint about changing layouts. Once it's closed we draw according to the previous `style` again. If the background changes too much for your liking when you open and close a window, you'll need to move the dividers in between drawing the form and drawing the floating window.
:::

Let `BoardStudy` take over in `main.cpp`, still using the same C++23 project.

```cpp
#include "study.hpp"

int main(int argc, char** argv) {
    BoardStudy board;
    return tui::run(board, argc, argv);
}
```

```bash
cmake -S . -B build
cmake --build build --parallel 2
./build/tui --plain 68 24
```

I cropped off the rows below the buttons in the comparison at the start. Drop `--plain 68 24` and launch the program in a terminal of that same size. This time you'll see the keyboard hint for changing layouts at the very bottom too.

![The full terminal window with TinyBoard's heavy lines, the slider track on the right, the progress bar below, and the Ctrl+L hint for switching layouts](../images/terminal/frames.png)

## Try keeping the selection too

Run `./build/tui` and press Shift+Tab from the initial chip field to go back to the project name. Use Ctrl+A to select `温度记录仪`, then press Ctrl+L twice. The heavy and light lines are both gone now. Are those characters still in reverse video? Type an `A` directly. If that `A` is all that's left, our Select All really did survive. Open the confirmation dialog and press Ctrl+L again. After you close it, you should still have the whitespace layout.

Now let's try the experiment with the readout from earlier. Find the `c.put` in `form.hpp` that draws `采样频率` (“Sampling rate”) and change only the row number from 12 to 10. Leave `track` alone. Rebuild, switch to the whitespace layout, and press the mouse directly below the frequency readout. That's row 11 now, still two rows away from the track you can drag. Move the readout back when you've finished comparing.

For this form I'd pick the whitespace layout. Even the longest name in the left column still can't reach the right column. Without the center line, I can still follow the two left edges down the page. If we turned the model, package, and frequency into a big table you had to read across, though, I'd try a light line every few rows to see whether it kept me from losing my place.

But if the window is too narrow to fit even those two columns, removing the vertical line in column 33 won't help. That column was empty to begin with. Erase the line and the right pane won't move left all by itself. When we [write a live dashboard](../08-monitor/index.md), we'll come back to [what's worth keeping when we're down to just thirty columns](../08-monitor/50-narrow.md).

Compare with the source: [switching among the three layouts](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch07-board/study.hpp), [program entry point](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch07-board/main.cpp).
