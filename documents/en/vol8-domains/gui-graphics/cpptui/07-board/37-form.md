---
title: "37 · Laying Out a Configuration Form for TinyBoard"
chapter: 7
order: 37
description: "We'll put the slider and two peripheral switches in TinyBoard, then hold the slider down and Tab away to see who should get the release and Esc."
tags: [host, cpp-modern, intermediate, 实战]
difficulty: intermediate
platform: host
cpp_standard: [23]
prerequisites: ["36 · Release to Commit or Press Esc to Undo"]
related: ["38 · Select One Chinese Character: Which Bytes Do We Replace"]
current_status:
  title: Work in progress
  detail: This early draft was written with an LLM. We’re sharing it now to get feedback.
  variant: polishing
translation:
  source: documents/vol8-domains/gui-graphics/cpptui/07-board/37-form.md
  source_hash: 2c4c4c29fbe822c1f4887f2032545450385f1fa85e9fa2e1a77fe601d8ab6b69
  translated_at: '2026-12-29T06:11:22+00:00'
  engine: anthropic
  token_count: 1823
---

# 37 · Laying Out a Configuration Form for TinyBoard

Take a look at these two lines for me.

```text
[x] USART
[ ] SPI
```

The serial port is on and SPI is off. I'd like to turn SPI on too, and I've got my finger on the space bar. Can I press it?

From those two lines alone, you really can't tell me. If keyboard focus happens to be on USART, I'll have just turned off the serial port too.

The [slider we wrote last time](../06-widgets/36-slider.md) had the whole screen to itself. When you pressed the left or right arrow, the program didn't have to ask what you wanted to adjust. Today let's give it some neighbors. I'd like to make a little tool called TinyBoard to pick a chip for a temperature logger, enable a few peripherals, and set the sampling rate with this slider. Don't worry if you don't have a development board handy. The chip models and peripherals are all simulated. We won't check for pin conflicts, much less write a configuration to a board.

## What would you send to the board once you've filled out the form

I like using that question to decide what to store in a form. We pick one target chip out of five, so one index is enough. If we gave each model a switch, we'd also have to worry about what to do if someone picked two chips at once. USART and SPI, on the other hand, really might be used together, so a switch apiece is just right.

The board has no interest in where the highlight was when you pressed the space bar. The UI does need to remember it, because that's how it finds a destination for the next keystroke. This is **keyboard focus**. The [W3C keyboard interaction guide](https://www.w3.org/WAI/ARIA/apg/practices/keyboard-interface/) has a whole section on whether people can see where focus is and tell it apart from selection. In a moment you can try taking away reverse video to see whether that `[x]` helps you find focus again.

We'll keep using `~/my-tui` on Linux and C++23. Create `form.hpp` next to `main.cpp` and write this much for now. We haven't finished the struct yet.

```cpp
#pragma once
#include "ui/icon.hpp"
#include "ui/painter.hpp"
#include "ui/slider.hpp"

struct Form {
    std::string name = "温度记录仪";
    std::vector<std::string> chips{"F103C8", "F103RB", "F407VE", "F407ZG", "F411CE"};
    int chip = 0;
    bool uart = true, spi = false;
    tui::Slider rate;
    enum Field { project, device, serial, bus, frequency, preview, records };
    int focus = device;
    static bool fits(tui::Size s) { return s.cols >= 68 && s.rows >= 24; }
    static tui::Rect right(tui::Size s) { return {s.cols / 2, 3, s.cols - s.cols / 2 - 2, 13}; }
    static tui::Rect track(tui::Size s) {
        auto r = right(s);
        return {r.x + 2, r.y + 10, r.w - 4, 1};
    }
    std::chrono::milliseconds interval() const { return {}; }
```

`Field` happens to give us a traversal order for the form too. Tab takes us from the project name to the chip, then over to the right column for peripherals and frequency, and finally back to Preview and History below. All five chips together take up just one stop. If all you want is to adjust the frequency, you shouldn't have to visit every one of the five models, should you? So Tab switches widgets and we leave navigation within a widget to the arrow keys. I've put focus on `device` when we first open the form so you can change models right away.

## We need to find the same track twice

Set the terminal to 68 columns. In zero-based coordinates, the left edge of `right` is at column 34. We leave two columns free at the right edge of the terminal, giving a width of 32 columns. The track leaves another two columns on each side inside this rectangle. It starts at column 36 and is 28 columns wide, extending through column 63. It's just one row high, at row `3 + 10 = 13`.

Why give `track` a function of its own? We need to find it once to draw the slider and again on a mouse press. Now stretch the terminal to 88 columns and the left end of the track goes to column 46. If we changed only the drawing coordinates, you could click a blank patch on the left and set the slider moving on the right. Have both places ask the same function and we just need to pass in the window size. There's no need to keep a separate rectangle that can go stale.

Continue writing `Form`:

```cpp
    bool update(const tui::Event& e, tui::Size s) {
        using namespace tui;
        if (e.text == "q" || e.text == "Q") return false;
        if (e.kind == Event::resize) rate.input(e, track(s));
        if (!fits(s)) return true;
        if (e.text == "\t") focus = (focus + 1) % 7;
        if (e.text == "\x1b[Z") focus = (focus + 6) % 7;
        if (e.kind == Event::pointer && e.mouse.action == Pointer::down &&
            track(s).contains(e.mouse.x, e.mouse.y))
            focus = frequency;
        if (rate.start || focus == frequency) rate.input(e, track(s));
        if (focus == device && e.text == "\x1b[B") chip = (chip + 1) % int(chips.size());
        if (focus == device && e.text == "\x1b[A")
            chip = (chip + int(chips.size()) - 1) % int(chips.size());
        if (focus == serial && e.text == " ") uart = !uart;
        if (focus == bus && e.text == " ") spi = !spi;
        return true;
    }
```

At last we have somewhere to send that space we were about to type. Tab once to go from `device` to `serial` and once more to reach `bus`. Overshoot by one and you can back up with Shift+Tab. In this terminal setup Shift+Tab sends `\x1b[Z`. In a cycle of seven positions, going forward six steps takes us back one. If you ever add a field to the enum, remember that two expressions here calculate positions using the total field count.

There's one line I'd like you to look at again, though. Why check `rate.start` as well before forwarding to the slider? Leave that line in for now. Once we have the display up, we'll try it with both hands.

## The frequency changed, so why hasn't the slider moved

Append the following after `update` and close the brace for `Form`.

```cpp
    tui::Canvas frame(tui::Size s) const {
        tui::Canvas c(s.cols, s.rows);
        if (!fits(s)) {
            c.put(0, 0, "Q 退出  请放大到 68x24");
            return c;
        }
        auto r = right(s);
        tui::Painter{c, {0, 0, s.cols, 1}}.centered(0, "TinyBoard  模拟配置", 7);
        c.put(2, 3, "工程名");
        c.put(2, 4, name, focus == project ? 7 : 0, 28);
        c.put(2, 7, "目标芯片");
        c.put(2, 8, chips[chip], focus == device ? 7 : 0);
        tui::icon(c, r.x + 2, r.y, 36);
        c.put(r.x + 2, 8, uart ? "[x] USART" : "[ ] USART", focus == serial ? 7 : 0);
        c.put(r.x + 2, 9, spi ? "[x] SPI" : "[ ] SPI", focus == bus ? 7 : 0);
        c.put(r.x + 2, 12, std::format("采样频率  {} Hz", rate.value + 1),
              focus == frequency ? 7 : 0);
        rate.paint(c, track(s));
        c.put(2, 17, "[预览]", focus == preview ? 7 : 0);
        c.put(16, 17, "[记录]", focus == records ? 7 : 0);
        c.put(2, 22, "Tab 切换   空格勾选   方向键调整   Q 退出");
        return c;
    }
};
```

Replace `main.cpp` with these lines. The existing build target will do.

```cpp
#include "form.hpp"

int main(int argc, char** argv) {
    Form form;
    return tui::run(form, argc, argv);
}
```

```bash
cmake -S . -B build
cmake --build build --parallel 2
./build/tui --plain 68 24
```

You can still find those two lines from the start in the `--plain` output. Looking at this form alone, we still can't tell what the space bar would change. It keeps only the text in the cells, losing the very thing we used to indicate focus: reverse video.

Set the terminal to 68 columns by 24 rows and run `./build/tui`. Starting on the target chip, press Tab twice and the space bar once. Try answering the opening question again. What would the space bar change now?

![TinyBoard in an interactive terminal with both USART and SPI checked, but only the SPI line in reverse video](../images/terminal/form.png)

Both switches are checked, yet only SPI is highlighted. Press Tab again and reverse video follows focus. The check mark stays put.

Focus is now on the frequency. The slider's internal value ranges from 0 to 100 and the form adds one to represent 1 to 101 Hz. The initial value is 20, so the readout is 21 Hz. Press the right arrow once in a **68-column** window and the readout reaches 22 Hz while `#` stays put. Try the formula from last time. A 28-column track has only 27 intervals from left to right. Multiply 20 and 21 each by 27 and divide by 100, and both truncate to an offset of 5. If I decided the line of numbers took up too much room and removed it, you'd probably start to suspect your keyboard wasn't working.

## Hold the mouse with your right hand and press Tab with your left

Drag the slider to the right and don't let go yet. Press Tab now and reverse video jumps to Preview. Move the mouse a little way back to the left. Do you expect the frequency to keep changing with it?

I do. You're still dragging, and someone has to be waiting for that mouse button to come up. Keyboard focus has moved on, but the drag is still with the slider. `rate.start` holds the value from before the press. Even when that value happens to be 0, `if (rate.start)` can tell that the drag isn't over yet. We're using the [check for a value in `std::optional`, available since C++17](https://en.cppreference.com/w/cpp/utility/optional/operator_bool.html).

Temporarily change the condition to check just `focus == frequency` and rebuild. Press Tab halfway through a drag, then Esc. The frequency won't go back. Even if you release the mouse button, the slider doesn't get the release event. Restore the original condition and try again. To get back to the starting point, you have to press Esc **before releasing**. Once you release, you've committed the adjustment.

::: warning Not every keystroke during a drag belongs to the slider
As long as `rate.start` holds a value, we currently pass the entire event to `Slider::input`. Even after focus moves away, the left and right arrow keys can still change the frequency. If the widget next door also used those keys for adjustments, I'd narrow what we forward during a drag to mouse events, Esc, and resizes, leaving ordinary keystrokes to the widget with focus. When the window shrinks below 68×24, we still need to tell the slider to cancel first. That's why resize events come before the `fits` check.
:::

For now Preview and History can only take focus. We haven't wired up Enter yet. The project name is much the same. Shift+Tab back to `温度记录仪` (“Temperature Logger”), type a `q`, and the entire program exits. Once we give it [an editor that can select a single Chinese character](./38-editing.md), we'll have to save that very same `q` for the project name.

Compare with the source: [form and layout](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch07-board/form.hpp), [program entry point](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch07-board/examples/lesson35.cpp).
