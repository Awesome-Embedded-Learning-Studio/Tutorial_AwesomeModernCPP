---
title: "11 · Check Column Widths in Your Own Terminal"
chapter: 2
order: 11
description: "Use a vertical bar in column nine to compare how many cells the program and the terminal give the same text, then write a font-independent test for the grouping function."
tags: [host, cpp-modern, beginner, 实战]
difficulty: beginner
platform: host
cpp_standard: [23]
prerequisites: ["10 · Does Adding an Accent Move the Cursor One More Cell"]
related: ["12 · Keeping the Unit in Place as the Number Grows"]
current_status:
  title: Work in progress
  detail: This early draft was written with an LLM. We’re sharing it now to get feedback.
  variant: polishing
translation:
  source: documents/vol8-domains/gui-graphics/cpptui/02-text/11-width-probe.md
  source_hash: 40148d4dd413bd382623c5ee68c95f764d2faea95841eaac50dad8eac6f4901b
  translated_at: '2026-12-29T06:09:50+00:00'
  engine: anthropic
  token_count: 1464
---

# 11 · Check Column Widths in Your Own Terminal

I just said that [adding an accent to `e`](./10-clusters.md) only moves the cursor one cell. Where's the evidence?

Showing you the line of output that says `columns=1` doesn't seem quite right. Who calculated that 1? Our own function. Even if you changed `width` to return 1 for absolutely everything, it could still print `columns=1`.

Could we just look at how wide the character is? Take a middle dot, `·`. Whether it gets one cell or two, it may still look like a very small dot. What I really want to see is **where the next character starts**. As it happens, we've drawn a vertical bar before.

## Watch column nine

Replace `main.cpp` in `~/my-tui` with the version below. On the first line, eight digits put the vertical bar in column nine. On every other line, let `width` estimate the width, pad with spaces according to its estimate, and see whether the bar makes it back to the same position.

```cpp
#include <iostream>

#include "base/text.hpp"

int main() {
    std::cout << "12345678|\n";
    for (std::string_view s : {"A中B", "e\u0301", "\U0001f642", "·", "\u2764\ufe0f"}) {
        auto w = tui::width(s);
        std::cout << s << std::string(w < 8 ? 8 - w : 0, ' ') << "| " << w << '\n';
    }
}
```

In your usual terminal, widen the window a little so the lines won't wrap. We haven't changed the project configuration, so use the existing `build` directory:

```bash
cmake --build build --parallel 2
./build/tui
```

![In xterm.js the first four bars line up with the ruler at column nine. Only the bar on the heart line sits one cell to the left, despite the 2 beside it](../images/terminal/ruler.png)

Well, my last bar is off. It clearly says `2` on the right, yet the bar sits directly under the `8` on the ruler. I took this screenshot in xterm.js 6.1.0-beta.291 bundled with VS Code, with the Unicode 11 width table enabled and Consolas as the monospace font. In your own terminal it may be a different line that doesn't match.

Count it out. The program thinks the heart takes two cells, so it adds six spaces. The bar is in column eight, which means seven cells came before it. Subtract those six spaces and it turns out my terminal gave the heart just one cell on this run.

Take `·` as another example. The program gives it one cell and adds seven spaces. Suppose the bar on that line is one cell to the right of the ruler. That means we've advanced nine cells from the start of the line to just before the bar. Subtract the seven spaces we know about and your terminal has given the dot two cells. Conversely, if the bar is too far left, the program overestimated the width and added too few spaces.

Record a few lines of results together with the terminal name, version, font, and any settings for wide characters. For instance, “`·`, function says 1, bar in column ten, inferred width 2” would record the hypothetical result above. If all you see is an empty box but the bar lines up, note those two things separately, too. Switching fonts may bring back the missing glyph without necessarily changing the number of columns the cursor advances.

## One bar you shouldn't quite trust even when it lines up

Look at the last string, `\u2764\ufe0f`. The first part, U+2764, is a heart symbol. The U+FE0F that follows is a variation selector requesting [emoji presentation](https://www.unicode.org/reports/tr51/#Presentation_Style) for the preceding character. You may see a red heart or a monochrome one. The color can't tell us whether we got the grouping right.

Does our `next_glyph` put the two code points together? You don't need a debugger. Just look at `accent` in `base/text.hpp`. It only recognizes U+0300 through U+036F, and U+FE0F is nowhere near that range. So the function takes the heart and the selector in separate calls. Neither falls into a two-column range in `columns`, so we get two columns by adding one and one.

Even if your terminal draws the whole symbol in two columns and the bar lines up perfectly, using our function to move an editing cursor would still give us an extra stop between the heart and its selector. For character grouping, see [UAX #29](https://www.unicode.org/reports/tr29/). For width properties, see [UAX #11](https://www.unicode.org/reports/tr11/). Each of our two little functions covers only a small part of its job.

## Which checks we can hand over to CTest

To put “the bars line up in my terminal” directly into a test, you'd have to supply the terminal and its configuration as well. But to check whether our code counts `e` and the accent together as one cell, we can ask `width` even on a computer without a font that can draw that character.

Create `text_test.cpp` beside `main.cpp`. Pay attention to the last few lines. I've slipped in a familiar terminal instruction, too.

```cpp
#include "base/text.hpp"
#include <iostream>

int main() {
    for (auto [text, expected] :
         {tui::Glyph{"A中B", 4}, {"e\u0301", 1}, {"\U0001f642", 2}, {"\xe9", 1}, {"\x1b", 1}}) {
        if (tui::width(text) != static_cast<std::size_t>(expected)) return 1;
    }
    std::string_view rest = "\x1b[31m";
    if (tui::next_glyph(rest).text != "\ufffd" || rest != "[31m") return 1;
    std::cout << "text ok\n";
}
```

You've seen the first three cases. The fourth, `\xe9`, is just one byte. Don't confuse it with the precomposed `é`. That letter's UTF-8 encoding is `c3 a9`. Here we have only the start of a three-byte sequence, so the decoder returns a replacement character, which takes one cell by our convention.

The final `\x1b` is even more interesting. Suppose somebody breaks `next_glyph` so it returns ESC unchanged. The default in `columns` happens to be 1, too. Could a width comparison alone tell the difference? That's why I tried `\x1b[31m` as well, checking directly that the returned text is U+FFFD and checking what's left while we're at it. Only if `[31m` remains do we know that this call took just the initial ESC.

::: warning The bars and the tests each have blind spots
The probe writes known examples unchanged, which is useful for seeing how the terminal lays them out. The test program checks our grouping and replacement rules without giving the terminal input control bytes to execute. Don't feed strings of unknown origin straight to the first program for printing.
:::

Append these three lines to your existing `CMakeLists.txt`. Keep the original `status.line` test, too:

```cmake
add_executable(text_test text_test.cpp)
target_link_libraries(text_test PRIVATE base)
add_test(NAME text.width COMMAND text_test)
```

```bash
cmake -S . -B build
cmake --build build --parallel 2
ctest --test-dir build --output-on-failure
```

If you've been following along in your own project, you should now find two tests, `status.line` and `text.width`. The reference project also registers `tui.preview`, so you'll see three tests if you use the repository configuration directly.

Try changing the expected width of the smiley in `text_test.cpp` from 2 to 1, then rebuild and run the tests. This time `text.width` will fail, but the smiley in `./build/tui` won't shrink along with it. The test program does a `return 1` on the first unexpected result, so you can tell which test failed but not which example inside it. When we have more examples, I'll print the case number, expected value, and actual value before returning. Change that 1 back to 2, rebuild, and confirm that both tests pass.

Now we can put even a vertical bar in a designated column. Replace it with `Hz` and change the number in front of it from `9.5` to `100.0`. [Which way should the number grow](./12-alignment.md)?

The repository has [the program that draws the ruler](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch02-text/examples/lesson10.cpp), [the test for width and replacement](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch02-text/text_test.cpp), and [the project configuration](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch02-text/CMakeLists.txt).
