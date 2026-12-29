---
title: "02 · From an Empty Directory to One Line of Channel Status"
chapter: 1
order: 2
description: "Reduce the logic analyzer to a single status line. Once we turn off the last channel, what difference does it make whether the screen says 0 or 0/4?"
tags: [host, cpp-modern, beginner, 实战]
difficulty: beginner
platform: host
cpp_standard: [23]
prerequisites: ["Basic C++ syntax and command-line skills"]
related: ["03 · After You Press Enter, Who Runs the Program and Who Displays the Text"]
current_status:
  title: Work in progress
  detail: This early draft was written with an LLM. We’re sharing it now to get feedback.
  variant: polishing
translation:
  source: documents/vol8-domains/gui-graphics/cpptui/01-terminal/02-first-line.md
  source_hash: be37871895bac97e4ffb717f8f3d98bb8414e1a17ab582a7fe422c2ffa2bdeeb
  translated_at: '2026-12-29T06:04:38+00:00'
  engine: anthropic
  token_count: 1113
---

# 02 · From an Empty Directory to One Line of Channel Status

If you still have [the sheet of paper we drew the channels on](./01-why-ui.md), cover up the first row, too. Now suppose I turn off every waveform on the [logic analyzer](../index.md), hand you a blank screen, and say, “There you go, it's ready to use.” Would you believe me?

Maybe the program never started. Maybe the device isn't connected. Or maybe somebody just turned off all the channels. From that blank screen alone, there's really no telling.

Let's leave one line of text. We'll start with three of the four channels on, then turn them off in a moment. There's no hardware to hook up today and we won't need a UI library. Just set up your compiler as described in the [lab setup](../index.md#实验环境) and open a Linux terminal.

## Start with an empty directory

The program we're about to write will live in this directory for quite a while. `~` stands for the current user's home directory. I've called my project `my-tui`.

```bash
mkdir ~/my-tui
cd ~/my-tui
pwd
```

`mkdir` creates a directory. If it says the directory already exists, stop and pick a fresh name, say `my-tui-01`, and adjust the paths that follow so you don't overwrite your own work. `cd` takes you into the directory and `pwd` prints your current location. Check that the path ends in the name you just chose.

Create a new `main.cpp` here and save it as UTF-8. If you've been coding along since Volume 1, I bet it's been a while since you saw a program this short:

```cpp
#include <iostream>

int main() {
    int visible = 3;
    int total   = 4;
    std::cout << "通道  " << visible << '/' << total << '\n';
}
```

`visible` records how many channels are on, and `total` how many the instrument has altogether. [`std::cout`](https://en.cppreference.com/w/cpp/io/cout.html) from `<iostream>` writes to standard output. Notice the order of the operands on the right of each `<<`: first `通道` (Channels) and two spaces, then the two numbers with a slash between them, and finally a newline character, `\n`.

Back in the terminal, compile the file. We'll use C++23 for the project as a whole, but the compiler's default mode is enough for these few lines:

```bash
c++ main.cpp -o tui
```

`-o tui` names the resulting program `tui`. The compiler may give you the prompt back without a word. If you're unsure, type `echo $?` immediately afterward. An exit status of 0 means the previous command succeeded. Now run it:

```bash
./tui
```

![Running ./tui in zsh prints `通道  3/4`, then the prompt reappears below with the directory name](../images/terminal/first-line.png)

Look at the `❯` on the first line and the line below that says `~/my-tui`. Both are my zsh prompts. Once I press Enter, the old prompt shrinks to a little arrow. You may see just a `$` in your window. Don't type any of those. All the program itself wrote was the middle line, `通道  3/4`.

I typed the extra `./` on purpose so I wouldn't run some other program called `tui`. In Bash, for example, if you type just `tui`, Bash follows its [command lookup rules](https://www.gnu.org/software/bash/manual/html_node/Command-Search-and-Execution.html), and the current directory may not be in the search path, `PATH`. Writing `./tui` tells it exactly where the file is.

## What's left on screen when the last channel is off

We haven't wired up mouse or keyboard input yet, so let's put the editor to work as a channel switch for now. Change the line in `main.cpp` that initializes `visible` to this:

```cpp
int visible = 0;
```

Save the file, run `c++ main.cpp -o tui` again, then run `./tui`. Compare it with the window above. This time you should see `通道  0/4`.

A lone `0` would tell you there's no waveform to look at. But what if you've just picked up this instrument and want to know how many channels you can switch on? That `4` in `0/4`, the one that never changed, is now more useful than the `0`. Turning off the display didn't pull the four input connectors out of the instrument, after all.

When designing an interface, we often have to think about what users can still see **when there's no content to show**. Open an empty directory, for example, and the file manager can still show its name. You know where you are, so you can tell an empty directory from one that never opened when you clicked. Our line of text is pretty bare, but at least it tells us that no channels are on.

Now take another look at that original `3/4`. Which channel was off?

This time even the source code won't tell you. All the program recorded was a count. When we want to [turn off MOSI on its own](../05-scope/24-channels.md), we'll need to keep track of each switch and count the ones that are on to get that `3`. The screen can still say `3/4`, but you won't have to maintain `visible` by hand anymore.

::: warning Why does the old line still appear after I edit the source?
Check whether the last compilation succeeded, then use `pwd` to confirm which directory you're running `./tui` in. The editor saved `main.cpp`, but you're running a different file, the one the compiler produced.
:::

Try an instrument with just two channels, too. Change the two numbers to 1 and 2 respectively, compile and run, then swap the two variables in the output statement and compile and run again. Both versions compile, but would you want your users to see `2/1`? This mistake will be back in a little while, and this time we'll have the computer find it for us.

Check [the source for this version](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch01-terminal/examples/lesson01.cpp), restore the numbers and their order, and recompile so you're left with the version that prints `通道  3/4`. Next I'd like you to print that same line in the same window without C++ and see [who actually draws the text on the screen](./03-shell-terminal.md).
