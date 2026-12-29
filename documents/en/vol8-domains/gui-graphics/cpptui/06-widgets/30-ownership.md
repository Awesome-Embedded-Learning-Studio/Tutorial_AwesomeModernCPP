---
title: "30 · Who Owns the Buttons and Who Owns the Count"
chapter: 6
order: 30
description: "We'll have Add one and Reset work on the same number, follow the widget tree to see who destroys the buttons, then trace `this` in the callback to see which counter it changes."
tags: [host, cpp-modern, intermediate, 实战]
difficulty: intermediate
platform: host
cpp_standard: [23]
prerequisites: ["29 · If We Redraw Every Frame, Why Keep the Button Around"]
related: ["31 · Press Add one, Release over Reset"]
current_status:
  title: Work in progress
  detail: This early draft was written with an LLM. We’re sharing it now to get feedback.
  variant: polishing
translation:
  source: documents/vol8-domains/gui-graphics/cpptui/06-widgets/30-ownership.md
  source_hash: 87013315198f43d9f5e8e0db8179fef26665d7ad2466b3427c9968fa78affeab
  translated_at: '2026-12-29T06:05:22+00:00'
  engine: anthropic
  token_count: 1838
---

# 30 · Who Owns the Buttons and Who Owns the Count

Let's write a counter. Each time you press “Add one,” the number above it goes up by one. If I asked you to write a struct for that button, would you be tempted to put an `unsigned value` in it while you're at it?

Right, now here's a “Reset” button too. This gets a bit awkward. When you click “Reset,” does it have to find “Add one” next door and reach into its members to change the number?

Why should the two buttons have to find each other, you might ask, when we can just keep the number in the counter outside them? That's what I'd like to do too. But here's where it gets interesting. The counter looks after both buttons, and the buttons have to find their way back to the counter. When we draw the relationships between these objects, do we get a tree or a cycle?

## If we took this row out of the window

When we [keep buttons around between redraws](./29-widget-state.md), each button has a lifetime of its own. Let's start with a question. If we removed the entire row of buttons, what should disappear with it?

“Add one” and “Reset” should both go. The count, though, I'd like to keep. If we replace the two buttons with keyboard shortcuts someday, surely you shouldn't lose that 137 you worked so hard to count up to.

With that in mind, let's draw just the relationships that tell us who owns what:

```text
Counter
├── value   Current count
└── row     A row of buttons
    ├── Button  Add one
    └── Button  Reset
```

`row` and the two buttons under it already form a tiny **widget tree**. The container groups widgets together so we can visit them in order when drawing and destroy them together when we no longer need the row. Look at Qt's object trees and you'll see that a `QObject` can have a parent, which deletes its children when it's destroyed. The same documentation points out something rather interesting. In Qt Quick, the parent item that determines where something appears and the parent object responsible for its lifetime can be two different objects. <RefLink :id="1" preview="In Qt Quick, the visual parent can differ from the QObject parent." /> For now, having the same `Row` look after both buttons saves us quite a bit of work.

Keep the logic analyzer files in `~/my-tui`. We'll still need them for `keyboard_test.cpp`. Add `buttons.hpp` to the `ui` directory we created for the [divider](../05-scope/26-splitter.md):

```cpp
#pragma once
#include "../app/run.hpp"
#include <functional>
#include <memory>

namespace tui {
struct Rect {
    int x, y, w, h;
    bool contains(int col, int row) const {
        return x <= col && col < x + w && y <= row && row < y + h;
    }
};

struct Button {
    Rect box;
    std::string label;
    std::function<void()> action;
    bool pressed = false;
};

struct Row {
    std::vector<std::unique_ptr<Button>> children;
    void add(Rect box, std::string label, std::function<void()> action) {
        children.push_back(std::make_unique<Button>(box, std::move(label), std::move(action)));
    }
};
}  // namespace tui
```

The first two numbers in `Rect` are the coordinates of the top-left corner. The other two are the width and height. With `x = 1` and `w = 10`, for example, columns 1 through 10 belong to the button and 11 is outside. All a `Button` knows is how much space it occupies, what text it bears, and whether it's currently pressed. For what to do when you press it, it waits for someone outside to pass in a callable `action`. A bit of code we call back into later when something happens is called a **callback**.

## Why not just put the buttons in a vector

We certainly could. If we never add another button once the UI is built, or if we only look up buttons by index, `std::vector<Button>` works nicely. I'm paying for an extra level of indirection here to get something else in return.

Next time we'll need to save a `Button*` to the button under the pointer when you press the mouse. Suppose we happen to append a button just then and the `vector` runs out of capacity and has to reallocate its storage. If we stored the `Button` objects directly in it, we could no longer use the pointers we had to those elements. <RefLink :id="2" preview="In C++23, when push_back causes a reallocation, existing references and iterators to elements are invalidated." />

As written, what moves inside the `vector` is a `std::unique_ptr<Button>`. The `Button` it manages separately stays put. When the `Row` is destroyed, each `unique_ptr` left in it takes care of destroying the button it manages. <RefLink :id="3" preview="A unique_ptr owns its object exclusively. Ownership can be transferred, but the pointer can't be copied." /> That means a separate allocation for each button, so we can't count on the `Button` objects sitting side by side in memory. In a little two-button program, I'm happy to make that trade for convenience.

You may still be looking for the `Button` constructor. We didn't write one. Here [`std::make_unique`](https://en.cppreference.com/w/cpp/memory/unique_ptr/make_unique.html) forwards its three arguments to `Button`. Since C++20, [an aggregate can be initialized with parentheses](https://wg21.link/P0960R3). Our project uses C++23, so the first three arguments initialize `box`, `label`, and `action` in that order, and `pressed` takes its default member initializer, `false`.

## What `this` points to in the callback

Back in the project root, create `counter.hpp`. Read through the constructor, paying particular attention to the last argument in each call to `row.add`. Here's the cycle we were looking for.

```cpp
#pragma once
#include "ui/buttons.hpp"

struct Counter {
    unsigned value = 0;
    tui::Row row;

    Counter() {
        row.add({1, 3, 10, 1}, "加一", [this] { ++value; });
        row.add({12, 3, 10, 1}, "清零", [this] { value = 0; });
    }
    Counter(const Counter&) = delete;
    Counter& operator=(const Counter&) = delete;
    std::chrono::milliseconds interval() const { return {}; }
    bool update(const tui::Event& e, tui::Size) {
        if (e.text == "a") row.children[0]->action();
        if (e.text == "z") row.children[1]->action();
        return e.text != "q" && e.text != "Q";
    }
    tui::Canvas frame(tui::Size s) const {
        tui::Canvas c(s.cols, s.rows);
        c.put(1, 1, std::format("计数  {}", value));
        for (auto& b : row.children) {
            auto r = b->box;
            c.put(r.x, r.y, "[ " + b->label + " ]", b->pressed ? 7 : 0, r.w);
        }
        c.put(1, 5, "a 加一   z 清零   Q 退出");
        return c;
    }
};
```

Press lowercase `a` and `update` finds `children[0]` and calls its `action()`. We wrote that lambda in the `Counter` constructor, so `[this]` remembers the address of that particular `Counter` at the time. Read `++value` as `++this->value` and you can see exactly where that 137 lives. We later stored the callback in a `Button`, but `this` didn't magically turn into the button's address.

We can get from the counter to a button, then follow its callback back to the counter. If we draw in all the “can get to” relationships, we really do come full circle. But the button uses that address to change the number and that's it. It isn't responsible for destroying the counter. The lifetime tree we drew at the start still holds.

::: warning Two addresses, each valid for a different lifetime
When we append elements to `children`, the buttons we've already allocated can stay where they are. But if you delete a button outright, the `Button*` you borrowed elsewhere is no longer usable. Conversely, if you copy `action` somewhere else and ask it to change `value` after the `Counter` has been destroyed, you're in trouble too. Under the C++23 [lambda capture rules](https://en.cppreference.com/w/cpp/language/lambda.html#Dangling_references), capturing `this` doesn't extend the lifetime of the object it points to.
:::

Now replace `main.cpp` with the following. This `counter` stays right here until `tui::run` returns.

```cpp
#include "counter.hpp"

int main(int argc, char** argv) {
    Counter counter;
    return tui::run(counter, argc, argv);
}
```

```bash
cmake -S . -B build
cmake --build build --parallel 2
./build/tui --plain 52 8
```

Set your terminal to 52 columns by 8 rows too, then drop the preview arguments. Here's my screen before I pressed a key:

![The counter starts at 0, neither Add one nor Reset is highlighted, and the hints below show a, z, and Q](../images/terminal/counter.png)

Run `./build/tui`, press `a` a few times, then hit `z` once and watch the count above return to 0. If you reach over and click “Add one” now, nothing happens yet. We've even written the reverse video for a pressed button into `frame`, but there's no one to change `pressed` yet.

## What if I want another identical counter

Press Q to quit. Temporarily add `Counter another = counter;` below `Counter counter;`, then run `cmake --build build --parallel 2`. You'll run into the `= delete` we deliberately put there. Curiously, even when I comment out both lines that disable copying and ask for a copy again, it still won't compile here. This time the diagnostic leads all the way to the `vector` of `unique_ptr` objects. Copying the row requires copying its elements, and `unique_ptr` doesn't allow copying.

Why write those two lines, then? For one thing, I want you to know just from reading its declaration that `Counter` doesn't support copying. For another, suppose you decided to write a deep copy yourself, allocating fresh memory for every button and copying over the old `action`. Guess which `value` pressing a button on the copy would change. The copied callback still remembers the original address. For now, the easiest way to get two independent counters is to construct each separately. Each constructor passes its own `this` to its buttons.

Remove the temporary line, restore the two `= delete` lines, and rebuild. Time to put `pressed` to work. When you [press Add one, drag over to Reset, and release](./31-capture.md), which `action` should we call?

::: details Compare with the reference project
[Buttons and container](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch06-widgets/ui/buttons.hpp), [counter](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch06-widgets/counter.hpp), [program entry point](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch06-widgets/examples/lesson28.cpp).
:::

<ReferenceCard title="From the object tree to a button's lifetime">
  <ReferenceItem :id="1" author="Qt Project" title="Object Trees &amp; Ownership" url="https://doc.qt.io/qt-6.8/objecttrees.html" />
  <ReferenceItem :id="2" author="cppreference" title="std::vector::push_back" url="https://en.cppreference.com/w/cpp/container/vector/push_back.html" />
  <ReferenceItem :id="3" author="cppreference" title="std::unique_ptr" url="https://en.cppreference.com/w/cpp/memory/unique_ptr.html" />
</ReferenceCard>
