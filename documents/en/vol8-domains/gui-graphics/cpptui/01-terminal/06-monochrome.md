---
title: "06 · Telling Titles from Readings at a Glance Without Color"
chapter: 1
order: 6
description: "Sketch two black-and-white layouts for an SPI title and two lines of readings, see what spacing and alignment each contribute, then highlight the title with reverse video in the terminal."
tags: [host, cpp-modern, beginner, 实战]
difficulty: beginner
platform: host
cpp_standard: [23]
prerequisites: ["05 · Move the Cursor to Row Three, Column Five"]
related: ["07 · Write a Test for the Status Line and Watch It Fail"]
current_status:
  title: Work in progress
  detail: This early draft was written with an LLM. We’re sharing it now to get feedback.
  variant: polishing
translation:
  source: documents/vol8-domains/gui-graphics/cpptui/01-terminal/06-monochrome.md
  source_hash: 588d279007043d1c9362fdf3a2aeeb310560451cfa214f644d08f896bde2edd0
  translated_at: '2026-12-29T06:06:27+00:00'
  engine: anthropic
  token_count: 1322
---

# 06 · Telling Titles from Readings at a Glance Without Color

```text
SPI
通道 3/4
SCK [x]
```

I'll keep what those three letters stand for to myself for a moment. If you've never worked with a microcontroller, can you tell from these lines alone which comes under which, `SPI` or `SCK`? Or is `SPI` another channel that I forgot to draw a checkbox for?

Let's try another layout without changing a single character of the text.

```text
 SPI

通道  3/4
SCK   [x]
```

Now you can probably tell that `SPI` is a title. It stands for Serial Peripheral Interface, an interface a microcontroller can use to exchange data with peripherals. `SCK` is the serial clock signal on that interface. We're building a simulated logic analyzer. This little panel is for the SPI group of signals. Three of its four channels are on, and for now we're drawing just one channel switch below.

## Is that blank line worth keeping

We've [just learned to draw text anywhere](./05-cursor-position.md), but I'd like to put the editor aside and get out a sheet of graph paper. Copy the second layout, move the title farther away from the two lines below it, then move `SCK` farther away from `通道` (Channels). Which two lines still look as though they belong together?

I'd keep the blank line below `SPI`. After a glance at the total, the next thing a user will probably do is look down the list to see exactly which channels are on. Keeping the count next to the list shows how they're related, even without a border. In this little three-line example, a common UI technique called **grouping by proximity** costs us exactly one blank line.

But if your whole screen had only four rows, would you spare an entire row for the title? In that case I'd take back the blank line and give the title a different look. We'll see how in a moment.

Now put the tip of your pen on the `3` and draw straight down. Does the line hit the `[`? We want every reading to start in cell seven, leaving the first six cells for the label. On our grid each Chinese character takes two cells and each English letter takes one, so `通道` uses four cells and needs two spaces. `SCK` has only three letters, so it actually needs one more space than that. To see what happens if you add the same number of spaces to every label, look back at the first layout.

## Shade the spaces on either side of the title, too

This time I'd like to shade in the three cells occupied by `SPI` on our paper sketch, along with the space on either side, in black. If you're using a dark terminal, you may see just the opposite in a moment: black letters on a white background.

Turn to [Chapter 3 of the VT100 User Guide](https://vt100.net/docs/vt100-ug/chapter3.html) and search for SGR (Select Graphic Rendition). It sets the style of **the characters we write next**. `ESC [ 7 m` asks the terminal to swap foreground and background, while parameter 1 requests bold or increased intensity. Separate the two parameters with a semicolon and one instruction can ask for both.

Replace `main.cpp` in `~/my-tui` with the program below. We don't need to position the cursor this time. Just let it write from the current line downward:

```cpp
#include <iostream>

int main() {
    std::cout << "\x1b[1;7m SPI \x1b[0m\n\n";
    std::cout << "通道  3/4\n";
    std::cout << "SCK   [x]\n";
}
```

```bash
c++ main.cpp -o tui
./tui
```

![SPI in reverse video, with a light background extending one cell beyond the letters on each side and a dark background for the channel count and SCK below](../images/terminal/inverse.png)

Look just to the left of the `S` and just to the right of the `I`. Can you see those two spaces I slipped in now? The foreground and background colors switched for the spaces as well as the letters, so the title extends one cell beyond the three letters on either side. How bold the text looks still depends on your terminal and font.

## Move the reset down one line

Did you notice the `\x1b[0m` at the end of the title? That's the instruction to restore the default display attributes. If a newline reset the style, why would we need it with two `\n` characters right after it?

**Move `\x1b[0m` from the first output line to between `3/4` and `\n` on the second line.** The two edited lines should look like this. Leave the third alone.

```cpp
std::cout << "\x1b[1;7m SPI \n\n";
std::cout << "通道  3/4\x1b[0m\n";
```

Recompile and run. Compare the title, the channel count, and `SCK`. The style you chose for the title has reached all the way down to the channel count! A newline only changes where the next character goes. The terminal still remembers the display attributes selected by the last SGR. How would it know your first output statement had ended?

![With the reset moved past the channel count, both SPI and `通道  3/4` appear in reverse video, while SCK looks the same as before](../images/terminal/inverse-late.png)

::: warning Leave the terminal ready for whatever comes next
I deliberately asked you to move the reset instruction rather than delete it. The style can keep affecting subsequent output after the program exits. If you tried deleting it, type `printf '\033[0m'` in Bash to restore the default display attributes, then put the reset back at the end of the title in the source.
:::

As the interface grows, the title and the readings will probably be drawn by two different functions. If the function drawing readings has to guess what color the previous function picked, would you trust it on its own in another window? So when we build the [canvas](../03-canvas/13-cells.md), we'll give each cell its own style. The code that finally sends bytes to the terminal will decide whether the style needs changing between one cell and the next.

## The invisible space

Restore the original program, recompile, and have `od` check just how far the title extends:

```bash
c++ main.cpp -o tui
./tui | od -An -tx1
```

```text
 1b 5b 31 3b 37 6d 20 53 50 49 20 1b 5b 30 6d 0a
 0a e9 80 9a e9 81 93 20 20 33 2f 34 0a 53 43 4b
 20 20 20 5b 78 5d 0a
```

On the first line, `53 50 49` is `SPI`, with a `20` on each side. Only after the `20` on the right do we get `1b 5b 30 6d`, the reset instruction. What if it came before that right-hand space? In plain text the two versions look identical, but the strip of reverse video would be one cell shorter.

Read on. The two newline bytes, both `0a`, happen to fall on separate lines. The next six bytes, `e9 80 9a e9 81 93`, wrote just the two characters `通道`, yet we set aside four cells for them on paper. Think back to how we worked out the padding after each label. Surely we can't ask somebody to count every channel name by hand?

Compare [this source](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch01-terminal/examples/lesson05.cpp) with your paper sketch, then temporarily change `\n\n` to `\n` and see whether that blank line is still worth keeping. Next we'll [let the program add the spaces and write a test for the channel status while we're at it](./07-test-status.md).
