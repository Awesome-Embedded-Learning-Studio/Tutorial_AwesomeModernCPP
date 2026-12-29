---
title: "38 · Select One Chinese Character: Which Bytes Do We Replace"
chapter: 7
order: 38
description: "We'll change `海风路` to `海滨路`, follow the mouse column to a UTF-8 byte boundary, then work backward to draw the selection and cursor."
tags: [host, cpp-modern, intermediate, 实战]
difficulty: intermediate
platform: host
cpp_standard: [23]
prerequisites: ["37 · Laying Out a Configuration Form for TinyBoard"]
related: ["39 · Is the Selected Row Still There After We Scroll Away"]
current_status:
  title: Work in progress
  detail: This early draft was written with an LLM. We’re sharing it now to get feedback.
  variant: polishing
translation:
  source: documents/vol8-domains/gui-graphics/cpptui/07-board/38-editing.md
  source_hash: 9f4a2142581f7f8a41b2717379e4118ce699e9e723b187a702cf3907f90cf241
  translated_at: '2026-12-29T06:11:22+00:00'
  engine: anthropic
  token_count: 2107
---

# 38 · Select One Chinese Character: Which Bytes Do We Replace

`海风滨风路`.

You read that right. We started with `海风路` (“Sea Breeze Road”). I meant to replace the middle character `风` (“wind”) with `滨` (“shore”), and somehow we got a second gust of wind for our trouble. More curious still, drag from right to left to select that `风` and the very same replacement code gives us a perfectly good `海滨路` (“Seaside Road”).

This is an example we'll deliberately break later so you can see it happen. For now, look at the [form we just laid out](./37-form.md). We start drawing the project name at column 2 of the canvas. If we replace `温度记录仪` with `海风路`, where should you press the mouse and where should you release it to select just `风`?

## The mouse lands on a character, the cursor goes between characters

We're still counting from 0. With our earlier width table, each Chinese character takes exactly two columns. Subtract 2, the left edge of the editor, from the mouse x-coordinate to get the column inside the field. Let's write down the possible insertion points between characters too:

| Insertion point | Canvas x-coordinate | Column in field | UTF-8 byte offset |
| --- | ---: | ---: | ---: |
| Before `海` | 2 | 0 | 0 |
| Between `海` and `风` | 4 | 2 | 3 |
| Between `风` and `路` | 6 | 4 | 6 |
| After `路` | 8 | 6 | 9 |

Drag from 4 to 6 on the canvas and you've selected two columns on screen. In the string we need to replace the three bytes starting at offset 3 and stopping just before offset 6, the interval `[3, 6)`. What if someone presses in column 5, on the right half of `风`?

I've picked a simple rule for this little editor. The left half of a wide character counts as before it and the right half as after it. So a click in column 5 also puts the cursor at offset 6. You can pick a different rule, but you must land somewhere we allow an insertion.

Remember `next_glyph` from [the article on graphemes](../02-text/10-clusters.md), where we stepped over a letter and its following combining accent together? We'll reuse its grouping here. The [Unicode text segmentation specification, UAX #29](https://www.unicode.org/reports/tr29/#Grapheme_Cluster_Boundaries), discusses how to delimit what users perceive as one character. How many columns it takes in a terminal is a separate question. As it happens, we already have a function that both consumes the bytes in a group and tells us how many columns it occupies.

## Give the selection one fixed endpoint

Create `editor.hpp` under `~/my-tui/ui/`. We call `anchor` the anchor because it stays where we pressed the mouse. The other endpoint, `cursor`, follows the mouse. We store both as byte offsets.

```cpp
#pragma once
#include "buttons.hpp"

namespace tui {
struct Editor {
    std::size_t anchor = 0, cursor = 0;
    bool dragging = false;

    static std::size_t index(std::string_view s, int col) {
        auto length = s.size();
        while (!s.empty() && col > 0) col -= next_glyph(s).width;
        return length - s.size();
    }

    void replace(std::string& s, std::string_view text) {
        auto first = std::min(cursor, anchor);
        auto last = std::max(cursor, anchor);
        std::string next = s.substr(0, first) + std::string(text) + s.substr(last);
        if (width(next) > 27 || next.size() > 128) return;
        s = std::move(next);
        cursor = anchor = first + text.size();
    }
```

Plug in that point in the middle of the character. `col` starts at `5 - 2 = 3`. After passing `海` we have 1 left, and after `风` we're at −1. The loop stops. Of the original nine bytes, just the three for `路` remain, so we return 6. Clicking in the empty space at the far right of the field is fine too. We stop when we run out of text.

Now let's track down that extra gust of wind. Suppose we use `cursor` directly for `first` and `anchor` for `last`. After dragging from left to right, the former is 6 and the latter 3. With [the C++23 rules for `substr`](https://cppreference.com/cpp/string/basic_string/substr), `s.substr(0, 6)` gives us `海风`, while `s.substr(3)` takes everything from `风` to the end, giving `风路`. We've kept a copy of `风` on each side. Put `滨` in the middle and there's our string from the start.

Drag the other way and the numbers trade places, hiding the bug. I don't want to swap the endpoints during a drag. When you drag past where you pressed and then pull back, that end still needs to stay in place. So we take the smaller and larger values only when we need an ordered interval. When the endpoints coincide, the range to replace is empty and typing does exactly what we want: insertion.

`replace` assembles a candidate name first, then measures it before deciding whether to accept it. The field is 28 columns wide and the cursor at the end needs to borrow one, leaving at most 27 for the name. As for the other limit of 128 bytes, try adding one combining accent after another to a letter and you'll see why. The text on screen needn't get wider, yet the stored byte count keeps growing. Exceed either limit and this replacement leaves the original text alone.

## Why Backspace searches forward from the start of the line

Append this after `replace`:

```cpp
    bool input(std::string& s, const Event& e) {
        if (e.kind == Event::resize) dragging = false;
        if (e.kind == Event::pointer) {
            auto m = e.mouse;
            if (m.action == Pointer::down && Rect{2, 4, 28, 1}.contains(m.x, m.y)) {
                anchor = index(s, m.x - 2);
                dragging = true;
            }
            if (!dragging) return false;
            cursor = index(s, m.x - 2);
            if (m.action == Pointer::up) dragging = false;
            return true;
        }
        if (e.kind != Event::key) return false;
        if (e.text == "\x7f" || e.text == "\b") {
            if (cursor == anchor && cursor > 0) {
                auto before = std::string_view(s).substr(0, cursor);
                while (!before.empty()) {
                    anchor = cursor - before.size();
                    next_glyph(before);
                }
            }
            replace(s, "");
        } else if (e.text == "\x1b[H") cursor = anchor = 0;
        else if (e.text == "\x1b[F") cursor = anchor = s.size();
        else if (e.text == "\x01") {
            anchor = 0;
            cursor = s.size();
        } else if (!e.text.empty() && static_cast<unsigned char>(e.text[0]) >= 32)
            replace(s, e.text);
        else return false;
        return true;
    }
```

A drag selection starts only on a press inside the field. Afterward, even if the mouse moves outside, we can still pass the x-coordinate to `index` and calculate the endpoint once more on release. Resize the terminal mid-drag and we clear `dragging`.

Suppose the cursor is after `风` with no selection and you press Backspace. How much are you going to subtract from 6? Subtract one and you leave broken UTF-8. Searching backward for the start of a code point may not be enough either. For example, with an `e` followed by a combining accent, our current grouping calls for one Backspace to delete both together.

So we let `before` look only at the text to the left of the cursor and walk forward from the start. **Before taking each glyph**, we save its starting position in `anchor`. At the end, the last position we saved is exactly the start of the group to delete. This means reading the text before the cursor again on every Backspace. With only 128 bytes allowed for the whole project name, I'm happy to have one less table of boundaries to maintain. If you're writing an editor that can open lines tens of thousands of characters long, then we can talk about indexing those positions.

If we've already selected some text, it's even easier. Just replace it with an empty string. Home and End move both endpoints together to the start and end of the line respectively. Ctrl+A pulls them as far apart as they'll go. The Home and End sequences we recognize here are `Esc [ H` and `Esc [ F`. If your terminal sends something else, you'll need to add that to the branches. We haven't implemented moving the insertion point with the left and right arrow keys in this version.

::: warning The limits of grapheme handling here
`next_glyph` only attaches combining marks from U+0300 through U+036F to a suitable preceding character. A family emoji with joiners may take several presses of Backspace to delete. The input decoder also sends events one code point at a time, so when a long paste hits the length limit, the first part may already have been accepted. Undoing a whole paste as a unit would also require knowing where each paste begins and ends.
:::

## Is that `风` in reverse video actually selected

Finish the drawing function for `Editor`. Notice that `i` and `x` in the loop use different units.

```cpp
    void paint(Canvas& c, std::string_view s) const {
        c.put(2, 4, std::string(28, ' '));
        int x = 2;
        auto length = s.size();
        while (!s.empty()) {
            auto i = length - s.size();
            bool on = cursor == anchor
                          ? i == cursor
                          : i >= std::min(anchor, cursor) && i < std::max(anchor, cursor);
            auto g = next_glyph(s);
            c.put(x, 4, g.text, on ? 7 : 0);
            x += g.width;
        }
        if (cursor == anchor && cursor == length) c.put(x, 4, "_", 7);
    }
};
}  // namespace tui
```

`i` still counts bytes traversed in the string, while `x` counts columns on the canvas. Before drawing, we have to clear the original 28 columns because the form underneath has already drawn the project name once. At the end of the string there's no next character to put in reverse video, so we add an underscore.

I've left something here for you to find fault with. When the cursor is just before `风`, the program draws `风` in reverse video. What if we've selected exactly `风`? It looks identical. But type an `A` next and the former gives `海A风路`, the latter `海A路`. The same display leads to two quite different edits. If I were going to use this field every day, I'd give the insertion point a different style, perhaps underlining the character at the cursor and saving reverse video for the selection.

## Give the editor first dibs on that q

Back at the project root, create `edit_form.hpp`. The global quit key lives in `Form::update`, so we need to give the editor a chance to handle input first.

```cpp
#pragma once
#include "form.hpp"
#include "ui/editor.hpp"

struct EditForm : Form {
    tui::Editor editor;
    bool update(const tui::Event& e, tui::Size s) {
        if (e.kind == tui::Event::resize) editor.dragging = false;
        if (fits(s)) {
            if (e.kind == tui::Event::pointer && e.mouse.action == tui::Pointer::down &&
                tui::Rect{2, 4, 28, 1}.contains(e.mouse.x, e.mouse.y))
                focus = project;
            if (focus == project && editor.input(name, e)) return true;
        }
        return Form::update(e, s);
    }
    tui::Canvas frame(tui::Size s) const {
        auto c = Form::frame(s);
        if (fits(s) && focus == project) editor.paint(c, name);
        return c;
    }
};
```

When you press the mouse on the project name, the same message first lets the form move focus to `project` and then lets the editor position the cursor. No need to click twice. The editor recognizes `q` and writes it into the name, so `Form` never even sees the key. Tab is left to the form to switch focus. Once focus moves away we stop drawing the cursor on top, but the two endpoints in `editor` are still there.

Replace `main.cpp` with:

```cpp
#include "edit_form.hpp"

int main(int argc, char** argv) {
    EditForm form;
    return tui::run(form, argc, argv);
}
```

```bash
cmake -S . -B build
cmake --build build --parallel 2
./build/tui --plain 68 24
./build/tui
```

In the output of the first run command, the project name is still `温度记录仪`. Focus starts on the chip, so `editor.paint` hasn't even had a turn. Once you're in interactive mode, press Shift+Tab, then use Ctrl+A to replace the project name with `海风路`. On the name line, press on the left half of `风`, drag to the left half of `路`, and release.

![The project name in the terminal is `海风路`, with only the two cells occupied by the middle character `风` in reverse video](../images/terminal/selection.png)

Now type `滨`. Change the name back to `海风路`, swap the press and release positions, and make the replacement again. Both attempts should give `海滨路`. To reproduce the bug from the start, temporarily change `first` and `last` to those two unsorted values from earlier, rebuild, try it out, and restore them afterward.

Now press `q` once and check that it goes into the project name. Tab out of the editor and `Q` will quit. If you'd still like to change the target chip, hang on. We gave you five models, so [why can you only see one on screen](./39-scrolling.md)?

Compare with the source: [single-line editor](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch07-board/ui/editor.hpp), [editor and form](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch07-board/edit_form.hpp), [program entry point](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch07-board/examples/lesson36.cpp).
