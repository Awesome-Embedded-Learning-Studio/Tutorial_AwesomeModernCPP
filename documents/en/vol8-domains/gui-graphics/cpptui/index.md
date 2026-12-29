---
title: "CppTUI: Building a UI Framework from Scratch"
description: "Explore GUI design in a terminal. Start a C++23 project with one status line and turn it into a working logic analyzer, counter, board configurator, and dashboard."
chapter: 0
order: 0
platform: host
tags: [host, cpp-modern, intermediate, 工程实践]
translation:
  source: documents/vol8-domains/gui-graphics/cpptui/index.md
  source_hash: 7b8078f1317c402a9f07efb0842d8432b4b369368706c25720d9cae2e3b5032b
  translated_at: '2026-12-29T06:05:05+00:00'
  engine: anthropic
  token_count: 1445
---

# CppTUI: Building a UI Framework from Scratch

Have a logic analyzer handy? No? That's fine. I haven't had one since I graduated either (lmao).

So I made you a pretend one. Click ↓ below, press Space, then click ↑ to get back to where you started. Which waveform disappeared?

<CppTuiScope />

If you ended up back on SCK as I did, you just turned off MOSI. Now copy the line below into a chat and send it to a friend who didn't see what you did.

```text
通道  3/4
```

Think they can tell which channel we turned off?

That's the funny thing. Our first program can tell us exactly that much and no more. By the time it can draw the picture above, it has to know which channel you meant when you hit Space. It also has to erase the old waveform so you don't keep reading data off a channel you've long since switched off. It's remarkable how much thought goes into something we do with a casual click of the mouse.

I opened the series with [Why Talk About GUIs When We're Writing a Terminal Program](./01-terminal/01-why-ui.md). If you've already got your editor open, you can go straight to [writing that one line in an empty directory](./01-terminal/02-first-line.md).

## Pick up where you left off

<ChapterNav variant="main">
<ChapterLink num="1" href="01-terminal/" desc="01–07 · Why does an extra 10 appear when we replace 10/10 with 9/9?">The Terminal, the Cursor, and Our First Status Line</ChapterLink>
<ChapterLink num="2" href="02-text/" desc="08–12 · What do you measure to see whether a string will fit?">Bytes, Graphemes, and Chinese Text Layout</ChapterLink>
<ChapterLink num="3" href="03-canvas/" desc="13–17 · Change one character. How many bytes reach the terminal?">The Canvas and Differential Rendering</ChapterLink>
<ChapterLink num="4" href="04-events/" desc="18–23 · Nobody pressed a key, but the window just got smaller.">Terminal Sessions and the Event Loop</ChapterLink>
<ChapterLink num="5" href="05-scope/" desc="24–28 · Build the logic analyzer you just tried.">TinyScope: Channels and Waveforms</ChapterLink>
<ChapterLink num="6" href="06-widgets/" desc="29–36 · Can you change your mind after pressing a button?">TinyCounter: Widgets and Layout</ChapterLink>
<ChapterLink num="7" href="07-board/" desc="37–43 · You can still see the buttons behind the dialog.">TinyBoard: Forms and Windows</ChapterLink>
<ChapterLink num="8" href="08-monitor/" desc="44–50 · Why do the statistics change while sampling is paused?">TinyMonitor: A Live Dashboard</ChapterLink>
<ChapterLink num="9" href="09-integration/" desc="51–56 · How much code can we keep when we switch to a build task viewer?">Another Program with the Same Framework</ChapterLink>
</ChapterNav>

If you're here for a particular design decision, try working backward from something you've used. Wired up a button's click signal in a desktop app? See [how the framework decides that a click happened](./06-widgets/31-capture.md). Used Dear ImGui? Let's ask [whether a button needs to stick around if we draw it every time](./06-widgets/29-widget-state.md). You can try the experiments in the first half of those articles without catching up on all the code first.

## What you'll need {#实验环境}

The little experiments on these pages run in your browser. There's nothing to install. To write your own program, open a Linux terminal and save your source as UTF-8. If you can write a simple C++ function and compile and run a program from the command line, you're ready. We'll keep working on the same project in `~/my-tui`.

| Tool | When we'll need it |
| --------------------------------------------- | ---------------------------------------------------------------------------------------------------------- |
| A compiler and standard library with C++23 support | We use `c++` for single-file examples. The project also uses `std::format` and `std::expected`. |
| Bash and `od` | To compare the bytes written by a program and a shell. Your usual shell can be something else. |
| CMake 3.20 or later, CTest, and Make or Ninja | Starting with [a test for the status line](./01-terminal/07-test-status.md), the project also specifies the language version. |
| A terminal with UTF-8 and mouse reporting | The mouse experiments need press, motion, and release reports. The [restoration test](./09-integration/51-restore.md) near the end also needs access to a pseudoterminal. |

If you'd like to compare your code with ours, see the [guide to the example projects](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/README.md). The first nine directories each capture the project at the end of a chapter. Earlier versions of the main program live in `examples`. A few articles on design are interleaved with the code, and the examples kept their original names. Follow the source links in each article rather than guessing filenames from article numbers.

::: details Where the terminal screenshots come from
I compiled the corresponding C++23 examples with GCC 16.2.1 and launched them from zsh in a separate Linux pseudoterminal. I replayed keystrokes and mouse reports up to the step in the article and captured what xterm.js displayed. The clickable, draggable experiments on the site are separate simulations.

Powerlevel10k draws the two-line prompt. The colors and type size follow my everyday terminal, minus the clock on the right. The working directory is `~/my-tui` as we write the code. When I run an experiment in the repository, you'll also see the Git branch. The prompt disappears while a full-screen program is running. You don't need my theme. If a character takes up a different amount of space on your machine, that's just what we'll be looking for when we [check column widths](./02-text/11-width-probe.md).
:::

## Try the four programs

I put all four programs in the tenth directory of the reference project. They use simulated data, so you don't need a development board. Run the commands below at the repository root. Use a monospaced font and a terminal about 88 columns wide by 26 rows high. Press `Ctrl+C` to quit.

```bash
build=$(mktemp -d /tmp/cpptui-build-XXXXXX)
cmake -S code/volumn_codes/vol8-labs/cpptui/ch10-showcase -B "$build"
cmake --build "$build" --parallel 2
"$build/tinyscope"
```

![TinyScope in an 88-column, 26-row terminal with all four channels enabled and focus on SCK](./images/terminal/tinyscope.png)

That's TinyScope running locally. Try the sequence from the top of this page again. The first version we write recognizes only the arrow keys and Space. You won't be able to drag the [divider](./05-scope/26-splitter.md) until we implement it. The browser demo combines several stages and keeps a record so you can see which keys you pressed.

In the same terminal, replace `tinyscope` in the last line with any program name below. The finished programs have more shortcuts than the versions we build along the way. When they differ, look at the hints on each program's screen.

::: details tinycounter: Press one button and release over another
Increment the counter a few times. Press and hold Add one, drag over to Reset, and release. Try again, this time moving back before you let go.

![TinyCounter in a 46-by-13 window, showing zero with focus on Add one](./images/terminal/tinycounter.png)
:::

::: details tinyboard: Two windows that look alike, but only one lets you click outside
Look at the buttons along the bottom. Open the confirmation dialog with Preview configuration and click Quit underneath. Then try it with the window opened by View history.

![TinyBoard at startup: project and chip on the left, capture settings on the right, and buttons to preview, view history, change colors, and quit along the bottom](./images/terminal/tinyboard.png)

The replay below also shows what happens when you drag the bottom-right corner.

![TinyBoard replay showing chip selection, configuration preview, and moving and resizing the history window](./images/tinyboard.gif)
:::

::: details tinymonitor: Change the time window while sampling is paused
Press Space to pause, then use the left and right arrows to change the time window. Watch the sample number and the minimum, mean, and peak. You can also try `"$build/tinymonitor" --plain 30 8` to see what survives when we have just 30 columns.

![TinyMonitor sampling data, with 12 seconds of load current on the left and all four channels on the right](./images/terminal/tinymonitor.png)
:::
