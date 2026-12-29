---
title: "31 · Press Add one, Release over Reset"
chapter: 6
order: 31
description: "Both times we release over Reset, the screen shows 0. We'll count calls to the callback to see when hit testing, pointer capture, and the button action each come into play."
tags: [host, cpp-modern, intermediate, 回调机制]
difficulty: intermediate
platform: host
cpp_standard: [23]
prerequisites: ["30 · Who Owns the Buttons and Who Owns the Count"]
related: ["32 · Using TinyCounter with Tab and Enter"]
current_status:
  title: Work in progress
  detail: This early draft was written with an LLM. We’re sharing it now to get feedback.
  variant: polishing
translation:
  source: documents/vol8-domains/gui-graphics/cpptui/06-widgets/31-capture.md
  source_hash: 82d9694d068bbc3e30e2c823e969a6cd4cff3df4f7609622c6f6c69cd13baefc
  translated_at: '2026-12-29T06:05:22+00:00'
  engine: anthropic
  token_count: 1685
---

# 31 · Press Add one, Release over Reset

Find any desktop application with a button. Oh, on second thought, if you picked a “Delete” button I'd have some explaining to do after this next bit. Let's stick to the two below.

Press the left mouse button on “Add one” and hold it down. Move slowly over to “Reset” next door, then release. Look at the numbers first. The counts on both sides are still 0. Good, neither button fired.

Hang on. What was the count before?

Also 0. If I'd quietly slipped in a reset on your behalf, could you tell from the number? Click “Try again with 7” and see what the very same drag does.

<CppTuiCapture />

## Are the release coordinates enough

Put the [two buttons we drew last time](./30-ownership.md) back in a 52-column, 8-row terminal. Counting from 0, the rectangle for “Add one” starts at `(1, 3)` and is 10 cells wide. “Reset” starts at `(12, 3)` and is just as wide. Press in column 11 and you're right between the buttons. You haven't pressed either one.

Suppose the terminal has just told you the left mouse button was released at `(12, 3)`. Did I drag over from “Add one,” or did I simply click “Reset”?

No matter how carefully you write `contains`, it can't answer that. The two releases can have exactly the same coordinates. To tell them apart, we have to look at the time of the **press** and remember which button we hit. Looking up a widget by coordinates is called hit testing. We did it back when we [hooked up mouse input for the channels](../05-scope/25-hit-test.md). There we could toggle a switch as soon as you pressed it. This time I'd like to give you a chance to change your mind.

Try it again. Press and hold “Add one,” move off the button, and don't let go just yet. See how the highlighted background has gone? Can we forget which button we were keeping track of now too?

Try moving back onto it. It lights up again. If we'd thrown away the record when you moved off it, how would we know whether to light it back up now or whether you just happened to be passing by while dragging something else?

So we have two pieces of state with different lifetimes. `owner_` remembers where the gesture started until you release or cancel. The button's `pressed` flag determines whether we draw it highlighted right now. Move back and forth as often as you like and it'll change right along with you.

## Who gets the events once the pointer moves next door

We'll let the button we pressed originally keep handling subsequent moves and the release. GUI programmers call this **pointer capture**. There's a line for it in the web demo you just tried too. I had the button you pressed call the browser's `setPointerCapture`. Even when the pointer has moved next door, the browser still sends subsequent events for that pointer to the original button. <RefLink :id="1" preview="Capture changes the target of subsequent pointer events until capture is released." />

Interestingly, if we now ask which element an event targets, we get the original button. To show you both “Under pointer” and “Capture” above, the demo has to do a separate lookup with `elementFromPoint` at the current coordinates. <RefLink :id="2" preview="Find the topmost element at a point given in viewport coordinates." />

Back in our program, the terminal reports only mouse actions and coordinates. How would it know there's a button called “Add one”? This time `Press` keeps track for itself. Create `press.hpp` in `~/my-tui/ui/`, using the `Row` and `Button` we already have in `buttons.hpp`.

```cpp
#pragma once
#include "buttons.hpp"

namespace tui {
class Press {
    Button* owner_ = nullptr;

public:
    void cancel() {
        if (owner_) owner_->pressed = false;
        owner_ = nullptr;
    }
    void send(Row& row, Pointer p) {
        if (p.action == Pointer::down) {
            cancel();
            for (auto& b : row.children) {
                if (b->box.contains(p.x, p.y)) {
                    owner_ = b.get();
                    break;
                }
            }
        }
        if (!owner_) return;
        owner_->pressed = owner_->box.contains(p.x, p.y);
        if (p.action == Pointer::up) {
            Button* clicked = owner_->pressed ? owner_ : nullptr;
            cancel();
            if (clicked) clicked->action();
        }
    }
};
}  // namespace tui
```

Count the occurrences of `contains` here. There are two. The first is in the loop, where we look for a button only on a press. There's no loop at all the second time. We just take the one rectangle we remembered and ask, “Am I still inside you?” If you press at `(1, 3)` and release at `(12, 3)`, the second check still uses the rectangle for “Add one.” The answer is false, so “Add one” doesn't run. And “Reset”? It never got the press in the first place.

One more detail. If the terminal didn't get around to reporting the intervening moves and sent us only a press and a release, would this code still work? Follow the `up` path. The release coordinates go through the second check too, so we don't depend on where the last reported move happened to end.

::: warning This `owner_` doesn't free the button
`Row` still owns the buttons. `Press` has only borrowed an address. For now, all buttons live until we exit the counter. If we allow dynamic removal later, we'll have to cancel capture before destroying a button that holds it. Calling `cancel()` after destruction would be too late because `cancel()` itself needs to change `pressed`. Here we clear the state before calling `action()` and don't touch the button again after the callback returns.
:::

## How to cancel after pressing

You've already tried one way to cancel: drag outside the button and release. Another is to press Esc. Resizing the window can move the buttons too, and I'd rather ask you to click again in that case. Create `click_counter.hpp` in the project root:

```cpp
#pragma once
#include "counter.hpp"
#include "ui/press.hpp"

struct ClickCounter : Counter {
    tui::Press press;

    bool update(const tui::Event& e, tui::Size s) {
        if (e.kind == tui::Event::pointer) press.send(row, e.mouse);
        if (e.kind == tui::Event::resize || e.text == "\x1b") press.cancel();
        return Counter::update(e, s);
    }
};
```

We'll still leave `a` and `z` to `Counter`. Change the entry point in `main.cpp`:

```cpp
#include "click_counter.hpp"

int main(int argc, char** argv) {
    ClickCounter counter;
    return tui::run(counter, argc, argv);
}
```

```bash
cmake -S . -B build
cmake --build build --parallel 2
./build/tui --plain 52 8
```

The preview looks exactly as it did last time. Run `./build/tui` without arguments and press `a` seven times. Then press “Add one” and hold it down.

![The count is still 7, Add one is in reverse video, and Reset beside it still has a dark background](../images/terminal/pressed.png)

See how the button has lit up but the number hasn't reached 8 yet? Drag over to “Reset” and release. The count should stay at 7. Do that again, but this time drag back before you release. It should change to 8. Finally, hold down “Add one” and press Esc. Wait for the highlighted background to disappear before releasing, then check whether the 8 is still there. Press `Q` to quit.

## Let Reset count its own calls

I'm still thinking about that 0 at the start. If “Reset” also logged each operation to a file, seeing the number stay the same wouldn't give us much confidence that the file was untouched.

So in a [little standalone experiment](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch06-widgets/examples/gesture.cpp), I wrapped the original reset action. Each time we enter the wrapper, we increment `clears` before calling the original action. Run these two lines in `code/volumn_codes/vol8-labs/cpptui/ch06-widgets` in the repository. The experiment also borrows layout code we'll write later, so there's no need to add this file to your own project now.

```bash
g++ -std=c++23 -I. examples/gesture.cpp -o /tmp/tui-gesture
/tmp/tui-gesture
```

Once it compiles, you can run `/tmp/tui-gesture` from any directory. I ran it from the repository root this time, hence the branch name in the prompt. Look at the first four lines of output. Both of the first two releases are over Reset. The first time we drag over from Add one, the second time we press Reset directly. The last two runs start at 7, and in the very last one we drag back to Add one. We'll come back to the three `cols` lines below when we [divide the width among the buttons](./33-flex.md).

![Both runs go from 0 to 0, but Reset gets 0 calls the first time and 1 the second. The next two runs go from 7 to 7 and from 7 to 8](../images/terminal/gesture.png)

Now we can point to those first two lines and tell which run actually executed Reset. If you remove `send(Pointer::move, 12)` and run it again, the check on release is still there, so all four lines of numbers should stay exactly the same.

Put the mouse aside for a moment. When you press `a` or `z`, you know which button you've picked. But if all the keyboard gives you is Enter, which button's `action()` should the program look up? Let's [add keyboard focus](./32-counter.md).

::: details Compare with the reference project
[Press state](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch06-widgets/ui/press.hpp), [wiring it into the counter](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch06-widgets/click_counter.hpp), [program entry point](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch06-widgets/examples/lesson29.cpp).
:::

<ReferenceCard title="Repeat the experiment in a browser">
  <ReferenceItem :id="1" author="MDN" title="Element: setPointerCapture()" url="https://developer.mozilla.org/en-US/docs/Web/API/Element/setPointerCapture" />
  <ReferenceItem :id="2" author="MDN" title="Document: elementFromPoint()" url="https://developer.mozilla.org/en-US/docs/Web/API/Document/elementFromPoint" />
</ReferenceCard>
