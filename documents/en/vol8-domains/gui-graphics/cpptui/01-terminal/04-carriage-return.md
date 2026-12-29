---
title: "04 · Why Updating a Number in Place with Carriage Return Leaves Two Extra Characters"
chapter: 1
order: 4
description: "Track down the two cells our program missed in 9/910, revisit two keys on a teletype, and use od to check for a carriage return before the newline."
tags: [host, cpp-modern, beginner, 实战]
difficulty: beginner
platform: host
cpp_standard: [23]
prerequisites: ["03 · After You Press Enter, Who Runs the Program and Who Displays the Text"]
related: ["05 · Move the Cursor to Row Three, Column Five"]
current_status:
  title: Work in progress
  detail: This early draft was written with an LLM. We’re sharing it now to get feedback.
  variant: polishing
translation:
  source: documents/vol8-domains/gui-graphics/cpptui/01-terminal/04-carriage-return.md
  source_hash: 456927eb1e4d05bbda5aeaee51f1c9439929013d823ad932bb0142a17b2dbf2e
  translated_at: '2026-12-29T06:04:38+00:00'
  engine: anthropic
  token_count: 1222
---

# 04 · Why Updating a Number in Place with Carriage Return Leaves Two Extra Characters

Ever downloaded something in a terminal? The progress goes from 9% to 10% to 11%, and the line stays right where it is. If each update started a new line, you'd have lost sight of your earlier commands long before the download finished.

Let's try an in-place update of our own. This time I'm going to make the numbers smaller on purpose. In `~/my-tui`, change the `main.cpp` that [printed the channel count last time](./03-shell-terminal.md) to the following. Both lines contain a `\r`. Notice what's different just before the two `\n` characters.

```cpp
#include <iostream>

int main() {
    std::cout << "10/10\r9/9\n";
    std::cout << "10/10\r9/9  \n";
}
```

```bash
c++ main.cpp -o tui
./tui
```

![Two in-place updates in the terminal: the first line leaves 9/910, while the second adds spaces and shows only 9/9](../images/terminal/carriage-return.png)

Wait, where on earth did nine hundred and ten come from? Read the source from left to right and you won't find so much as a `91`, let alone `910`.

## Pause right at the carriage return

The little simulator below slows these writes down for us. Choose the version without padding, advance until it's finished writing `10/10`, then go forward one more byte. Before you write the `9`, where's the cursor now, and how many of the five characters are left?

<CppTuiTerminal scene="overwrite" />

The `\r` is done and all five characters are still there. Let it write `9/9`. The first `9` covers the `1`, the slash covers the `0`, and the last `9` covers the old slash. What about cells four and five? Nobody's written to either of them since we finished typing `10/10`.

Now switch to the version with two padding spaces. Pause just after the last `9`. The screen still says `9/910`. Only as the two spaces go in, one after the other, does the `10` on the right disappear.

If we'd only tried going from `9/9` to `10/10`, my code would have looked perfectly fine. GUIs have much the same problem. Say a button label changes from “Connecting” to “Retry.” If the text drawing function only draws the new letters, who restores the button's background color where the old ones used to be? Right now we can count how many spaces to add. Once the background has lines and waveforms, padding with spaces will erase things we wanted to keep.

## Why a teletype needed two keys

Take another look at the [Teletype ASR 33](https://www.computerhistory.org/collections/catalog/search-catalog/object-102752152-teletype-asr-33-terminal/search/featured-page:discovery-wall/). The Computer History Museum's description specifically lists the RETURN and LINE FEED keys.

After printing a line on paper, you have to move the print position back to the left and advance the paper by one line. Do only the first and you'll type right over the old characters. Feed just the paper and your next stroke will be on a new line, but the horizontal position won't have reset. That's where the two operations, carriage return (CR) and line feed (LF), come from.

On a screen, the paper is gone and the print position has become the cursor. The [escape sequences](https://en.cppreference.com/w/cpp/language/escape.html) we use in C++ strings still carry both names: `\r` for carriage return and `\n` for newline. All our little experiment needed was the fact that a carriage return takes the cursor back to the beginning of the line.

Hang on. By that reasoning, after writing `9/9` on the first line, the cursor is already in the fourth column. All I wrote next was `\n`. Which column did the second `10/10` start in?

## Did the program send an extra carriage return

There's a small complication. The second output contains a `\r` of its own, which pulls the cursor back to the start again. Looking at the final `9/9` alone, we can't tell where the second `10/10` started. Let's set the program aside for a moment and type this in the same terminal:

```bash
printf 'ABC\nX\n'
printf 'ABC\nX\n' | od -An -tx1
```

The first command has no second overwrite. Is `X` directly under `A`, or down and to the right of `C`? The second command lets you check the bytes between `43` and `58`. Now check your own program again:

```bash
./tui | od -An -tx1
```

```text
 31 30 2f 31 30 0d 39 2f 39 0a 31 30 2f 31 30 0d
 39 2f 39 20 20 0a
```

`31 30 2f 31 30` is `10/10`. The `0d` after it is the carriage return. Next comes `39 2f 39` for `9/9`, followed by a single `0a` and then the next `10/10`. There's no extra `0d` before the `0a`. The only additions the second time around are two `20` bytes, exactly the two spaces.

If you saw `X` lined up under `A`, check the settings of your Linux terminal device:

```bash
stty -a
```

Look for `opost` and `onlcr` in the output. Watch for a leading minus sign, which means a setting is off. According to [termios(3)](https://man7.org/linux/man-pages/man3/termios.3.html), `opost` enables output processing. With that enabled, `onlcr` can translate a single LF sent to the terminal device into CR followed by LF. So the terminal emulator receives the instruction to return to the start of the line, too. When we use a pipe, the data hasn't gone through that terminal device processing before `od` reads it.

::: warning Make the comparison in an interactive terminal
An editor's output panel may display control characters literally or filter them out. `stty -a` also needs access to a terminal on standard input. We're only inspecting the settings here. There's no need to change your everyday terminal mode for the experiment.
:::

## What if we want just a `9` left

Change the string in the second output statement to `"10/10\r9\n"`, then compile and run it again. To leave just a `9` on the screen this time, you'll need four spaces after it. If the previous display ever reads `100/100`, that number will have to change again.

I'd rather not make every bit of code that displays progress remember how long its last message was. If the rest of the line belongs to the progress bar anyway, can't we just tell the terminal to erase everything from the current cursor position to the end of the line? [Look through the VT100 manual](./05-cursor-position.md) and sure enough, there's an instruction for that.

To double-check where the spaces go in both strings, see [the source for this experiment](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch01-terminal/examples/lesson03.cpp).
