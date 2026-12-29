---
title: "05 · Move the Cursor to Row Three, Column Five"
chapter: 1
order: 5
description: "Clear the end of the line after 9/9, then write CppTUI at a specific position in the window. We'll use EL and CUP in the VT100 manual to make sense of terminal coordinates."
tags: [host, cpp-modern, beginner, 实战]
difficulty: beginner
platform: host
cpp_standard: [23]
prerequisites: ["04 · Why Updating a Number in Place with Carriage Return Leaves Two Extra Characters"]
related: ["06 · Telling Titles from Readings at a Glance Without Color"]
current_status:
  title: Work in progress
  detail: This early draft was written with an LLM. We’re sharing it now to get feedback.
  variant: polishing
translation:
  source: documents/vol8-domains/gui-graphics/cpptui/01-terminal/05-cursor-position.md
  source_hash: 002864233e4f118aa58020258f1a3b9c3d8b54aba1fa49d356d733ef42649c99
  translated_at: '2026-12-29T06:06:27+00:00'
  engine: anthropic
  token_count: 1362
---

# 05 · Move the Cursor to Row Three, Column Five

I'd like to write `CppTUI` at row three, column five. You may already have it figured out. Two newlines, four spaces. How hard can that be?

Now scroll all the way down until the cursor is on the last line of the window. Try those two newlines again.

When we print logs, we rarely care where the cursor was to begin with. But if we're drawing a window in a terminal, we can't have the title wander off the edge just because you pressed Enter a few extra times. I'd like to give a position and start drawing right there, even if we haven't finished the previous line.

## Leafing through an old DEC manual

Open [Chapter 3 of the VT100 User Guide](https://vt100.net/docs/vt100-ug/chapter3.html) and search the page for `CUP`. You'll find Cursor Position. While you're there, look up `EL`. There's a solution to [the end of the line we didn't quite clear last time](./04-carriage-return.md), too. It's called Erase In Line.

The manual uses a slightly odd notation. On the left below are the individual characters spaced out as in the manual. On the right are the strings we'll actually put in our C++ program. Don't send the terminal any of those extra spaces on the left. They're just there to make things easier to read.

```text
ESC [ K          "\x1b[K"
ESC [ 3 ; 5 H    "\x1b[3;5H"
```

`ESC` is one byte, `1b` in hexadecimal, written `\x1b` as a C++ escape sequence. Together with the left bracket that follows it, it serves here as the Control Sequence Introducer (CSI). Once the terminal receives those two bytes, it waits for the parameters and the final character. You won't see that bracket on the screen.

Start with `K`. The manual allows a parameter before it. We've left it out, so it defaults to 0, meaning **erase from the cell under the cursor through the end of the current line**. To erase a whole line, you can move the cursor back to the start first or use parameter 2. Don't take every `K` to mean “clear the whole line.” We still want to keep that `9/9`.

There are two numbers before `H`. The terminal reads them in row, column order. With the usual initial settings, the top left of the window is row one, column one. That `3` and `5` have nothing to do with how many lines or characters you've just printed.

## Why `9/9` stays and the trailing `10` disappears

Pause twice in the terminal simulation below. First, look just before and after `K` executes to see which cell the erase starts in. Then pause after the cursor moves into position but before we write the first `C`. Count the spaces to the left of the cursor. Did the program send any space characters to leave those cells blank?

<CppTuiTerminal scene="cursor" />

Back in your own terminal, let's use one program to both change the numbers and write the title. Replace `main.cpp` in `~/my-tui` with these lines:

```cpp
#include <iostream>

int main() {
    std::cout << "10/10\r9/9\x1b[K\n";
    std::cout << "\x1b[3;5H" << "CppTUI" << '\n';
}
```

On the first line, once we've written `9/9`, the cursor sits right on top of the old `1`. If you put `\x1b[K` after `\r` but before `9/9`, it will erase the entire old line before writing the three new characters. The end result can look identical, but in the second version there's a moment when the whole line is blank.

::: warning Row three means row three of the window
Open a separate terminal window with plenty of width and at least six rows. Change to `~/my-tui` in that window and run the program there. After we position the cursor, the text that follows overwrites whatever was already there. It won't touch your source code, but you may no longer be able to read all the commands printed in the window a moment ago.
:::

```bash
cd ~/my-tui
c++ main.cpp -o tui
./tui
```

![The command takes the first row, 9/9 stays on the second, and CppTUI appears after four blank cells on the third](../images/terminal/cursor.png)

Counting from `❯ ./tui` at the top of the window, you'll find the capital `C` in column five of row three. And `9/9`? On my screen it stayed on row two. By the time the program started writing, the command above had already pushed the cursor onto the second row. If it had been pushed onto the third, the two experiments could even end up side by side. The simulator gave us a blank screen, but the program never sent a clear-screen instruction.

Try changing the positioning string to `"\x1b[5;3H"`, recompile and run, then find the `C` again. The first `CppTUI` may still be where it was. You changed only the position of the second write. Nobody asked the terminal to erase the first one. When you're done, restore the row and column and run `c++ main.cpp -o tui` again. We'll need the original bytes below.

## Why row 3 goes out as `33`

Use `od` to inspect the program's standard output:

```bash
./tui | od -An -tx1
```

```text
 31 30 2f 31 30 0d 39 2f 39 1b 5b 4b 0a 1b 5b 33
 3b 35 48 43 70 70 54 55 49 0a
```

Look for `1b 5b 4b` to the right of `39 2f 39`. Those three bytes are the EL we just used. After the newline, `0a`, `od` splits the next instruction across two lines. Read `1b 5b 33` and `3b 35 48` together: `33` is the character `3`, `3b` is a semicolon, `35` is the character `5`, and `48` is `H`. Only the `43` that follows is the `C` we want to draw in column five.

So to position the cursor on row twelve, we have to write the digits `1` and `2`, encoded as `31 32`. Sending one byte with the value 12 won't do. When we write the renderer, we'll have to calculate both parameters on the fly and convert them to decimal text.

There's one more little convention I'd like to settle early. When drawing, we usually write `(x, y)`, horizontal coordinate first, and we usually index arrays from 0. So on our own canvas we should put this `C` at `(4, 2)`. For the terminal, take `y + 1` first to get row 3, then `x + 1` to get column 5. From now on, buttons and titles will use canvas coordinates. We'll convert only once, where we send instructions to the terminal. Otherwise, every time we write a widget we'll have to figure out all over again whose job it is to add that 1.

## Did programs back then assemble all these bytes themselves

When you have a moment, read [Screen Updating and Cursor Movement Optimization](https://docs-archive.freebsd.org/44doc/psd/19.curses/paper.html) by Kenneth C. R. C. Arnold and Elan Amir. Right at the start it mentions a database called `termcap` that records the capabilities of different terminals. It describes how a particular terminal moves the cursor and whether it can clear to the end of a line. The curses library described in the paper uses that information to choose how to do the work. The application just says where it wants the cursor to go.

That's another reason I'm keen to leave coordinate conversion to the renderer. For now we're only targeting terminals that understand these control sequences. If we change how we produce output, we certainly don't want to edit every button one by one.

Check [the source for this experiment](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch01-terminal/examples/lesson04.cpp). To put a title on screen, the program now spells out exactly which cell it goes in. But looking at the screen, how do you know it's a title? Let's [put it next to two lines of readings](./06-monochrome.md) and take another look.
