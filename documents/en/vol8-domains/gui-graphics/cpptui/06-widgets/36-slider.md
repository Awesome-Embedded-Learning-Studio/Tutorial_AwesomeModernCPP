---
title: "36 · Release to Commit or Press Esc to Undo"
chapter: 6
order: 36
description: "We'll represent 0 through 100 on a 21-cell track, compare mouse dragging with fine adjustments using the arrow keys, and see what the last move, release, and cancellation each decide."
tags: [host, cpp-modern, intermediate, 实战]
difficulty: intermediate
platform: host
cpp_standard: [23]
prerequisites: ["35 · Drawing Two Lights in One Character, One Above the Other"]
related: ["37 · Laying Out a Configuration Form for TinyBoard"]
current_status:
  title: Work in progress
  detail: This early draft was written with an LLM. We’re sharing it now to get feedback.
  variant: polishing
translation:
  source: documents/vol8-domains/gui-graphics/cpptui/06-widgets/36-slider.md
  source_hash: afb51be0e00d8c8d87b1e6c93fed746a254b02c220557747ae021e2f760b65a7
  translated_at: '2026-12-29T06:08:19+00:00'
  engine: anthropic
  token_count: 1780
---

# 36 · Release to Commit or Press Esc to Undo

Ever dragged a media player's seek bar to find a line you didn't quite catch? Suppose I made you keep the pointer on that thin line the whole time. Stray even a little and playback resumes from the old position when you let go. I doubt you'd feel much like dragging after a few tries.

Yet when we wrote the [buttons](./31-capture.md) last time, we went to quite a bit of trouble to make sure that dragging off a button and releasing wouldn't activate it. For a slider, though, I'd like you to keep dragging even if the pointer leaves the track. Even overshooting and releasing should count. If you really don't want the value you just picked, press Esc to undo it.

It's the same gesture, holding the mouse button down and dragging outside. Why the change of heart?

## The x-coordinate still matters when we release outside the track

The “Add one” button needs to know whether you still want to press it. A slider needs to work out a number from the pointer position. Suppose this is a volume control. If you drag too far to the right, I've got a pretty good idea what you want. I'll give you the maximum. Move your hand down a little and the x-coordinate is still there, just as useful for working out the volume.

Let's check both coordinates only on the initial press, then. You have to hit the track first before it gets to handle subsequent x-coordinates. As with the [divider in TinyScope](../05-scope/26-splitter.md), we need to save the value from before the press. There's a little detail here, though. When the volume happens to be 0, we still have to be able to undo back to 0.

Create `ui/slider.hpp` in `~/my-tui`, using the `Rect` we wrote for the buttons. Try following the member `start` first. When do we put a value in it and when do we clear it?

```cpp
#pragma once
#include "buttons.hpp"

namespace tui {
struct Slider {
    int value = 20;
    std::optional<int> start;

    bool input(const Event& e, Rect box) {
        if (start && (e.text == "\x1b" || e.kind == Event::resize)) {
            value = *start;
            start.reset();
            return true;
        }
        if (e.text == "\x1b[D" || e.text == "\x1b[C") {
            value = std::clamp(value + (e.text == "\x1b[D" ? -1 : 1), 0, 100);
            return true;
        }
        if (e.kind != Event::pointer || box.w < 2) return false;
        auto p = e.mouse;
        if (p.action == Pointer::down && box.contains(p.x, p.y)) start = value;
        if (!start || p.action == Pointer::wheel_down || p.action == Pointer::wheel_up)
            return false;
        value = 100 * std::clamp(p.x - box.x, 0, box.w - 1) / (box.w - 1);
        if (p.action == Pointer::up) start.reset();
        return true;
    }
    void paint(Canvas& c, Rect box) const {
        if (box.w < 2) return;
        c.put(box.x, box.y, std::string(box.w, '-'));
        c.put(box.x + value * (box.w - 1) / 100, box.y, "#", 36);
    }
};
}  // namespace tui
```

`start` is a [`std::optional<int>`](https://en.cppreference.com/w/cpp/utility/optional/operator_bool.html). In C++23, which our project uses, `if (start)` asks whether there's a number stored inside. A stored 0 still counts as a value, quite distinct from the empty state after `start.reset()`. If we made 0 double as the marker for “not dragging,” you might turn the volume all the way down and find you couldn't drag it back up next time.

Notice that we don't return immediately after `start = value`. We change `value` based on the new coordinates as soon as you press. You don't have to land right on `#` before dragging. Click the middle of the track and you can jump straight to halfway. Each move we receive after that updates it again. The release message counts as one more update, and only then do we clear `start`. The scroll wheel plays no part.

If Esc or a window resize arrives along the way, the branch at the start restores the old value and immediately clears `start`. It doesn't matter if you're still holding the mouse button down. When the actual release message arrives, `!start` makes us return early so we don't change the number we just restored all over again.

## Why divide by 20 for 21 cells

Put your finger on the far-left cell in a row of 21. One step to the right takes you to the second cell. How many steps to the last one? 20. What `p.x - box.x` counts in the program is exactly those steps, so the far left is 0 and the far right is `box.w - 1`. Multiply that by 100 and divide by 20 and the two ends come out at exactly 0 and 100. Use 21 as the denominator and even dragging all the way to the end only gets you to 95.

Look at that line in reverse. When drawing `#`, we use `value * 20 / 100`. So when you turn 20 up to 21, does the slider move? 20 maps to 4 and 21 maps to 4.2, but there's no position 0.2 of the way into a cell. Under the C++23 [integer division rules](https://en.cppreference.com/w/cpp/language/operator_arithmetic.html#Multiplicative_operators), our nonnegative result loses its fractional part, leaving us at 4. It's only when we reach 25 that `#` moves one cell to the right.

Each cell the mouse moves along this track changes the value by 5. The left and right arrow keys take the branch that subtracts 1 from `value` or adds 1 to it, so we can reach all the numbers in between. To let people know whether that last keystroke did anything, I'm going to print the percentage too.

::: warning A track just one cell wide
At a width of 1, `box.w - 1` becomes 0. `input` checks the width before doing any division with the coordinates, and `paint` doesn't draw a track that short either. The arrow key branch comes before that check, so even when we don't draw the track, the keyboard can still change the number. If you want a widget to stop receiving input as soon as it's hidden, you'll have to let the code dispatching events from outside know it's hidden too.
:::

## Press the right arrow and see what moves first

Replace the `main.cpp` we just used to [draw icons](./35-half-block.md) with the program below. The track starts at `(1, 2)` and is just one row high. The return value of `slider.input` tells us whether this widget handled the input. The return value of the enclosing `Demo::update` determines whether the program keeps running. See why we can't just return the former as the latter here? Press a key the slider doesn't recognize and the entire program would exit.

```cpp
#include "ui/slider.hpp"

struct Demo {
    tui::Slider slider;
    tui::Rect box{1, 2, 21, 1};
    std::chrono::milliseconds interval() const { return {}; }
    bool update(const tui::Event& e, tui::Size) {
        slider.input(e, box);
        return e.text != "q" && e.text != "Q";
    }
    tui::Canvas frame(tui::Size size) const {
        tui::Canvas c(size.cols, size.rows);
        slider.paint(c, box);
        c.put(1, 0, std::format("{}%  Esc 撤销  Q 退出", slider.value));
        return c;
    }
};

int main(int argc, char** argv) {
    Demo demo;
    return tui::run(demo, argc, argv);
}
```

Run the following in `~/my-tui`:

```bash
cmake -S . -B build
cmake --build build --parallel 2
./build/tui --plain 32 5
```

The initial value is 20%. There are four `-` characters to the left of `#`, putting it in the fifth cell of the track. Run `./build/tui`, press → once, and count again.

![After pressing the right arrow, the value is 21% but the cyan slider thumb is still in the fifth cell of the track](../images/terminal/slider.png)

Now click right in the middle of `#` with the mouse. Think the percentage will change? That's the fifth cell from the left end of the track, which the mouse converts back to 20%. Even without dragging a bit, we've lost the extra 1% we just dialed in on the keyboard. To keep the number from jumping when someone grabs the thumb itself, you could remember the value on press and add or subtract according to the distance dragged. Only a click on the bare track would jump directly to the specified position.

You can also hold ← all the way back to 0, drag to the middle, and press Esc without letting go. Release the mouse and see whether it stays at 0. Then drag the volume to 70% and release. On a second drag, go to 90% and press Esc. This time it goes back to 70%, which has nothing to do with the 20% we started the program with. To get back to 20%, just click the fifth cell of the track.

## But the last move message only said 50%

I also tried a gesture in a pseudoterminal that's rather tricky to get exactly right by hand. I pressed at 20%, sent a final move that got only as far as 50%, then supplied release coordinates beyond the right edge of the track. The screen showed 100%. Look back at the line before `Pointer::up`. We ran the calculation once more with the release position, and [`std::clamp`](https://en.cppreference.com/w/cpp/algorithm/clamp.html) limited the overshoot to the last cell. If we'd cleared the starting point and returned as soon as we saw `up`, we'd have stopped at 50% by mistake.

After pressing Q to quit, you can temporarily change the width of `box` from 21 to 101, rebuild, and try again in a terminal at least 102 columns wide. Now every integer has a position of its own. Restore the width to 21 columns and rebuild when you're done. The two existing tests for `status.line` and `text.width` in `ctest --test-dir build --output-on-failure` still pass. To check dragging and undo, we still need the gestures we just tried.

There's one more point I want to be clear about. By “commit” here, we just mean forgetting the old value on release and keeping the current `value`. From the moment you press, outside code can read the changing `value` at any time. For volume, hearing it change as you drag is just right. But suppose we're adjusting the sampling rate of an instrument and sending it a new configuration with every cell we move. Press Esc to put the number on the screen back and the instrument has no idea you've changed your mind.

Take a look at [Qt's QAbstractSlider](https://doc.qt.io/qt-6.8/qabstractslider.html#tracking-prop). It separates the position during a drag, `sliderPosition`, from the `value` and lets you turn off live tracking during the drag. We could also keep a separate copy of the applied value outside the slider. Let the slider change only the on-screen preview and send the configuration out when the user confirms it. In [TinyBoard's configuration form](../07-board/37-form.md), we'll have a chip and peripherals to select as well as numbers to adjust. Would you like to apply each choice as you make it, or look over the whole form before deciding on everything at once?

Compare with the source: [`ui/slider.hpp`](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch06-widgets/ui/slider.hpp), [`main.cpp`](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch06-widgets/main.cpp).
