---
title: "10 · Does Adding an Accent Move the Cursor One More Cell"
chapter: 2
order: 10
description: "Two identical-looking é characters differ by one byte in UTF-8. Let's have the editor consume the letter and accent together, then see what to do with an accent on its own."
tags: [host, cpp-modern, beginner, 实战]
difficulty: beginner
platform: host
cpp_standard: [23]
prerequisites: ["09 · Why `A中B` Takes Five Bytes but Only Four Columns"]
related: ["11 · Check Column Widths in Your Own Terminal"]
current_status:
  title: Work in progress
  detail: This early draft was written with an LLM. We’re sharing it now to get feedback.
  variant: polishing
translation:
  source: documents/vol8-domains/gui-graphics/cpptui/02-text/10-clusters.md
  source_hash: 07580e5c5e0ceb66a5ee18e49c8da877d3e28207e179bcfaf414fee89ba326d0
  translated_at: '2026-12-29T06:09:50+00:00'
  engine: anthropic
  token_count: 1533
---

# 10 · Does Adding an Accent Move the Cursor One More Cell

Take a look at the two letters below. I've left a little space between them.

```text
é    é
```

I wouldn't blame you for thinking I'd pasted the same letter twice. The one on the right has a ready-made Unicode code point, U+00E9. The one on the left starts with an ordinary `e`, followed by U+0301, a combining acute accent. When we [drew the vertical bars](./09-width.md), we happened to pick the one on the left, and the program reckoned it needed two cells.

If all we wanted was to line up the bar, we could probably just count one cell less when we see U+0301. But I've got another request. When you write an editor later, could you make the cursor move from the left of the letter to the right of the whole accented letter in one step, without stopping between the letter and the accent?

## Take the `e` and the accent together

Try copying the two letters above into this widget one at a time. Add an `A` after the one on the left and see which byte and which display cell the `A` starts at. You can also try leaving just the accent that follows the `e`.

<CppTuiText />

This little widget groups and counts according to the rules we're about to implement. It simulates how the program assigns cells, without measuring the font on your computer. Your input method may pick one spelling for you, too, so check the UTF-8 bytes shown. `65 cc 81` is the two-part spelling and `c3 a9` the precomposed one.

Unicode devotes a whole annex, [UAX #29, Unicode Text Segmentation](https://www.unicode.org/reports/tr29/), to which code points to group together and treat as a single character. That's where you'll find the term *extended grapheme cluster*. It gives editors a default way to divide text into what users think of as individual characters. How many cells each group takes is a separate measurement. An `e` plus an accent forms one group, for example, and `中` can form a group on its own, yet we want to give them different widths.

I'd like to start with a small requirement. Each time we take an ordinary code point from the start of a piece of text, hold off returning it to the caller. See how many combining marks in the range U+0300 through U+036F follow it. If there are any, take their bytes along, too. That way we can draw the accented `e` just as it was written and put the next `A` right after it.

## We've already seen the `A`. Should we consume it

Create `text.hpp` in `~/my-tui/base`, keeping the `utf8.hpp` and `width.hpp` we wrote earlier. `Glyph` is our name for this little group of text. It stores a copy of the text to draw and the number of columns it occupies. We aren't doing the text-to-glyph conversion involved in font rendering here. If you see a font library use the word glyph later, don't assume the two objects are interchangeable.

```cpp
#pragma once
#include <string>

#include "width.hpp"

namespace tui {
struct Glyph {
    std::string text;
    int width;
};

inline bool accent(char32_t c) {
    return c >= 0x0300 && c <= 0x036f;
}

inline Glyph next_glyph(std::string_view& s) {
    if (s.empty()) return {"", 0};
    auto [c, n] = decode(s);
    auto part = s.substr(0, n);
    s.remove_prefix(n);
    if (c < 32 || (c >= 0x7f && c <= 0x9f) || c == 0xfffd || accent(c)) {
        return {"\ufffd", 1};
    }
    Glyph g{std::string(part), columns(c)};
    while (!s.empty()) {
        auto mark = decode(s);
        if (!accent(mark.value)) break;
        g.text.append(s.substr(0, mark.bytes));
        s.remove_prefix(mark.bytes);
    }
    return g;
}

inline std::size_t width(std::string_view s) {
    std::size_t sum = 0;
    while (!s.empty()) sum += next_glyph(s).width;
    return sum;
}
}  // namespace tui
```

Walk through `éA` from above. The input is `65 cc 81 41`. The first call to `decode` recognizes `65`, the `e`. We keep it in `part` and advance `s` one step, leaving `cc 81 41`. So we construct the `Glyph` from an `e` with a width of 1.

Inside the loop, `decode` sees `cc 81` and recognizes U+0301. Only after `accent` gives the nod do we append those two bytes to `g.text` and advance `s` by two bytes. Notice that not a single line in the loop adds anything to `g.width`.

The next iteration is the interesting one. Even though `decode` has already read `41`, `s` still contains `41` when the function returns. That's because `decode` takes a copy of the [`string_view`](https://en.cppreference.com/w/cpp/string/basic_string_view.html). Peeking at what's at the front doesn't advance the caller's view. Once we find out that `A` has nothing to do with accents, `break` gets us out before `remove_prefix` runs. The next call to `next_glyph` starts right at `A`.

The parameter to `next_glyph`, on the other hand, has an extra `&`. It advances the caller's view. That's why the loop in `width` gets through the whole string even though you never see the loop itself move the starting point.

## What to do with an accent on its own

I don't want an accent at the start of a label attaching itself to the last character of the button to its left. If a combining mark turns up right at the start of `next_glyph`, there's no previous character for it to attach to this time. Let's draw a replacement character, U+FFFD, in one cell to alert whoever's writing the interface that there's a symbol here we haven't handled properly.

Now look back at the checks at the beginning. Along with a stray accent, control characters from `U+0000` through `U+001F` and `U+007F` through `U+009F`, and U+FFFD itself, take this path. Remember the ESC that moved the cursor to row three? If one turns up in a channel name a user chose, I'd like it to sit quietly in one position, not let the channel name order the cursor off somewhere else.

::: warning Measuring the width doesn't change the original string
`width` returns just a number. To display the text after replacement, use the `text` returned by `next_glyph`. The little program below still prints the original strings so we can compare their raw bytes. All the inputs are examples written into the program. Once we start receiving outside text, don't send it straight to the terminal unchanged.
:::

## How many cells each letter takes now

Replace `main.cpp` in the project root with this version. I've used `\u` deliberately to spell out how the first two letters are written, so you won't mix them up copying them into your editor.

```cpp
#include <iostream>

#include "base/status.hpp"
#include "base/text.hpp"

int main() {
    std::cout << status(3, 4) << '\n';
    for (std::string_view s : {"e\u0301", "\u00e9", "\U0001f642", "A中B"}) {
        std::cout << s << " bytes=" << s.size() << " columns=" << tui::width(s) << '\n';
    }
}
```

Compile and run in `~/my-tui` as before, using the C++23 setting from the existing project configuration:

```bash
cmake -S . -B build
cmake --build build --parallel 2
ctest --test-dir build --output-on-failure
./build/tui
```

![The two forms of é look identical in the terminal and take 3 and 2 bytes respectively, but the program counts both as one column. The smiley takes two columns and `A中B` takes four](../images/terminal/clusters.png)

The encodings of the letters on the first two lines still differ by one byte. We haven't rewritten either one as the other. We've just given them both one cell. If you suspect the program got lucky, temporarily replace the body of `accent` with `return false;`, rebuild, and run. See which of the two `columns` values changes to 2. Don't expect CTest to tell you. The one test it passes right now, `status.line`, still only knows about `通道` (Channels). Restore `accent` when you're done.

As for the smiley U+1F642, it's a single code point. Its width of 2 comes from our little table. Try a flag made of two regional indicators or a multi-person emoji joined with zero-width joiners and our little function won't group the full grapheme cluster together. Even if the total width happens to be right, we may still get the destination of a single arrow-key press wrong.

Every `columns` value in the output above was calculated by the program itself. To find out whether your terminal agrees, we'll have to [bring back that vertical bar](./11-width-probe.md).

You can check [the grouping and measurement code](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch02-text/base/text.hpp) and [the program comparing the two spellings](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch02-text/examples/lesson09.cpp) in the repository.
