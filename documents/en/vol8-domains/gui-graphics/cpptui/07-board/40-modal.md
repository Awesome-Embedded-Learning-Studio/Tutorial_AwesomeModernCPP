---
title: "40 · Why Can't We Click Buttons Outside the Confirmation Dialog"
chapter: 7
order: 40
description: "We'll open a confirmation dialog and a History window over the same TinyBoard form and compare how clicks inside and outside a floating window make their way to the list."
tags: [host, cpp-modern, intermediate, 实战]
difficulty: intermediate
platform: host
cpp_standard: [23]
prerequisites: ["39 · Is the Selected Row Still There After We Scroll Away"]
related: ["41 · Who Handles Esc When We Move or Resize a Window"]
current_status:
  title: Work in progress
  detail: This early draft was written with an LLM. We’re sharing it now to get feedback.
  variant: polishing
translation:
  source: documents/vol8-domains/gui-graphics/cpptui/07-board/40-modal.md
  source_hash: 14a3a7c9b23323633c375f7237f6f89a683f23afe55fbb36fe7c7df10a88712b
  translated_at: '2026-12-29T06:11:22+00:00'
  engine: anthropic
  token_count: 1783
---

# 40 · Why Can't We Click Buttons Outside the Confirmation Dialog

Last time we left 14 columns for the [model list](./39-scrolling.md), from column 2 through column 15. Today I want to put a window over the form, deliberately placing its left edge at column 18. See? It doesn't even touch the blank space to the right of the list.

“Confirm configuration” is already open below. Click F407VE on the left, then “History” at the bottom. If neither responds, leave the window open, uncheck “Limit input to the dialog” above the demo, and click F407VE again. Take a look. Does the model in the confirmation dialog still match the “Selected” line underneath?

<CppTuiWindows />

Switch to “History” above the demo and click another model. This time the window closed and the chip changed too. You only pressed the mouse button once!

The switches above are there for you to experiment with. The actual terminal program has only the two buttons at the bottom of the form. Normally we can't let users turn off the confirmation dialog's input restrictions themselves.

## Why block input when we've already drawn the window on top

Think about what's in `Canvas`. If we write a few spaces over the USART line, the serial port text disappears the next time we hand that frame to the renderer. But click there and what we receive is still a press and a pair of coordinates. The canvas hasn't given that space a field that says “I belong to the confirmation dialog.” It certainly can't tell the program whether you're allowed to change the chip way over in column 2.

In a GUI, the order that determines what covers what at the same location is the **stacking order**, often called `z-order`. We have only two layers. We draw back to front, starting with the form underneath and adding the floating window. For clicks we go the other way, asking the topmost window first. Suppose you click a blank patch in the History window. If we keep searching underneath just because “there's no button here” and there happens to be a slider underneath, you clicked empty space and changed the sampling rate.

But that still doesn't explain F407VE on the left. The spot you clicked was never covered at all.

Preview has a requirement. The configuration you're looking at when you confirm has to be the one Enter applies. I've chosen to put the form on hold until you confirm or cancel, then let you keep editing. When opening a dialog temporarily stops you from operating the UI behind it, we call the interaction **modal**. History is just for viewing. With History open, you can go right back to working on the form without having to give the window an answer first.

## Can one mouse press do two jobs

Back in `~/my-tui`, create `dialogs.hpp` next to `list_form.hpp`. Here's a decision that saves us some work. We'll open only one window at a time. `layer` chooses among no window, confirmation, and history, so we don't have to handle the stacking order of two windows on top of each other. `settings()` formats the current contents of the form into one line. The UI says USART, but the summary abbreviates the serial port to UART.

```cpp
#pragma once
#include "list_form.hpp"

struct Dialogs : ListForm {
    enum Layer { none, confirm, history } layer = none;
    tui::Rect window{18, 5, 36, 8};
    bool accepted = false;
    std::string pending, saved = "暂无记录";

    std::string settings() const {
        return std::format("{} {} {}Hz {}{}", name, chips[chip], rate.value + 1,
                           uart ? "UART " : "", spi ? "SPI" : "");
    }
```

For this next bit of `update`, start reading in the middle at `layer == history`. See if you think there's a `return` missing after a press outside the window.

```cpp
    bool update(const tui::Event& e, tui::Size s) {
        using namespace tui;
        accepted = false;
        if (e.kind == Event::resize) {
            layer = none;
            return ListForm::update(e, s);
        }
        if (!fits(s)) return ListForm::update(e, s);
        auto m = e.mouse;
        bool press = e.kind == Event::pointer && m.action == Pointer::down;
        if (layer != none && e.text == "\x1b") {
            layer = none;
            return true;
        }
        if (layer == confirm) {
            if (e.text == "\r") {
                accepted = true;
                layer = none;
            }
            return true;
        }
        if (layer == history && e.kind == Event::pointer) {
            if (window.contains(m.x, m.y)) return true;
            if (press) layer = none;
        }
        if (press && Rect{2, 17, 6, 1}.contains(m.x, m.y)) focus = preview;
        if (press && Rect{16, 17, 6, 1}.contains(m.x, m.y)) focus = records;
        bool button = press && m.y == 17 && ((m.x >= 2 && m.x < 8) || (m.x >= 16 && m.x < 22));
        if ((button || e.text == "\r") && (focus == preview || focus == records)) {
            layer = focus == preview ? confirm : history;
            if (layer == confirm) pending = settings();
            return true;
        }
        return ListForm::update(e, s);
    }
```

With History open, the mouse could be at `(4, 10)` when you press F407VE in the initial list. `window.contains` finds the point outside the window, so `layer` changes to `none`. I deliberately didn't return here. Further down, the mouse isn't on row 17 either, so neither button is involved and `ListForm::update` at the end gets the very same press event. It works out `0 + 10 - 8 = 2`, changing the selection to F407VE.

If you'd prefer the first click to close the window and the second to select, just return as soon as you close the window inside the braces of `if (press)`. On this form I like saving a click. But if “Delete record” sat just outside the window, a slight slip while closing it would have consequences beyond switching models. **How to handle a click outside is a design choice for each window.** For example, when you scroll outside the window now, `press` is false, so the list can scroll and History can stay open.

Now look back at `confirm`. Enter sets `accepted` to true, then closes the window. Even if you type an ordinary letter, press Tab, or scroll over the list, the outer `return true` still runs. Here `true` asks the event loop to keep running. What keeps the message from reaching the form is that the function has already returned before the call to `ListForm::update`.

::: warning Blocking the mouse isn't enough
If we check only pointer coordinates, you can still Tab to the chip list behind the dialog and use the arrow keys to change the model. Compare the [W3C guidance on modal dialogs](https://www.w3.org/WAI/ARIA/apg/patterns/dialog-modal/). A dialog with multiple widgets needs to move keyboard focus inside, keep Tab within the dialog, and consider where focus goes when it closes. TinyBoard's confirmation dialog takes only Enter and Esc. There's no internal focus order, and `focus` underneath stays on the Preview button. The web demo simulates only dispatch inside the program. It won't trap your browser focus in the article.
:::

We handle Esc in one place before either window's own logic, and a single press just closes the window. A terminal resize still needs to tell the underlying editor and slider to end any drag, so we continue on to `ListForm::update` after closing the window. As for Ctrl+C, the outer [event loop](../04-events/22-loop.md) has already handled it before handing keystrokes to the form.

## Even the blank parts of the window need drawing

Add this after `update`. You can skip the loop that writes spaces for a moment and put it back once the program is running.

```cpp
    tui::Canvas frame(tui::Size s) const {
        auto c = ListForm::frame(s);
        if (!fits(s) || layer == none) return c;
        auto [x, y, w, h] = window;
        for (int i = 0; i < h; ++i) c.put(x, y + i, std::string(w, ' '));
        c.put(x, y, layer == confirm ? "确认配置" : "查看记录", 7);
        c.put(x + 1, y + 2, layer == confirm ? pending : saved, 0, w - 2);
        c.put(x + 1, y + h - 2, layer == confirm ? "Enter 应用  Esc 取消" : "Esc 关闭", 0, w - 2);
        c.put(x + w - 1, y + h - 1, "+");
        return c;
    }
};
```

In a 68-column terminal, the `[x]` for USART starts in column 36 on row 8, right in the middle of the window. If you don't lay down a layer of spaces first, the title goes on row 5, the summary on row 7, and the hints on row 11. Nobody has touched row 8. It looks as though USART is a checkable option in the dialog. Restore the loop and it disappears. To close the window, though, we don't have to save a copy of the old display and paste it back. The next `ListForm::frame` will draw it again for us.

`w - 2` leaves one column on each side, so the initial window can display 34 columns of summary. With a long project name, the end of the summary may not fit, though `pending` still has the full text. If we were really using this dialog to decide whether to write a configuration to a device, I'd rather wrap the summary than have you hit Enter without seeing the peripheral options at the end.

Change `main.cpp` to:

```cpp
#include "dialogs.hpp"

int main(int argc, char** argv) {
    Dialogs form;
    return tui::run(form, argc, argv);
}
```

```bash
cmake -S . -B build
cmake --build build --parallel 2
./build/tui --plain 68 24
./build/tui
```

In interactive mode, click “Preview” at the bottom left, or Tab four times from the initial chip field and press Enter. The window below is 36 columns wide and 8 rows high, with “Confirm configuration” at the top left and a `+` at the bottom right.

![The confirmation dialog covers some settings on the right. The project name and chip list are still visible on the left, and the dialog says Enter applies and Esc cancels](../images/terminal/modal.png)

Click the project name outside the window, type an `A`, then press Esc. The name should be unchanged. Open “History” instead and click the same spot. This time the window closes and you can type `A` into the name. You can also temporarily comment out the whole `if (layer == confirm)` block, rebuild, and repeat the opening experiment. Restore it when you're done.

You may have noticed two more oddities. Confirm, then open History and it still says “No history yet.” For now `accepted` just carries your decision out of this call. No one follows up on it until we [write the progress bar](./42-snapshot.md). Then there's that `+` at the bottom right. Press it with the mouse and nothing happens. I've saved you [a place to grab the window and resize it](./41-drag-window.md).

Compare with the source: [drawing floating windows and dispatching events](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch07-board/dialogs.hpp), [program entry point](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch07-board/examples/lesson38.cpp).
