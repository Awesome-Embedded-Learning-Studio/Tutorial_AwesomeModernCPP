---
title: "A Reader's Guide to visor"
description: "The companion visor repository walks you through building a GUI framework from scratch. Here we look at what runs today, what you'll need, how to try it, and where to start reading."
platform: host
tags:
  - cpp-modern
  - host
  - intermediate
translation:
  source: documents/vol8-domains/gui-graphics/visor/index.md
  source_hash: d7110659aae57bccff8ca8762b22e2a59f176bace30db6503744c37f314a2ff8
  translated_at: '2026-12-29T06:05:16+00:00'
  engine: anthropic
  token_count: 2265
---

# A Reader's Guide to visor

> Status: The guide is ready. The walkthrough lives in the companion visor repository. This page helps you decide whether it's for you, get it running, and pick a starting chapter.

## What we'll explore

Each time around the loop, a GUI framework takes in events, updates its state, and draws the parts that changed as pixels. The visor README puts it neatly: “Events in, state changes, pixels out.” You'll see those three steps over and over. The walkthrough shows how to write each one in modern C++ and why we separate them in the first place.

If you'd rather use an established GUI library, see our companion repository Tutorial_AwesomeQt. It covers using a framework, while here we're building one. We haven't duplicated the walkthrough on TAMCPP, the site you're reading now. All 44 chapters are in Chinese in the visor repository itself.

## What visor is

[visor](https://github.com/Awesome-Embedded-Learning-Studio/visor) combines a bitmap conversion tool with a GUI framework that runs on multiple hosts. The tool converts Chinese characters and images into arrays of dots. The framework uses C++23 with exceptions and RTTI (run-time type information) disabled. The part the walkthrough calls the *core* has no third-party dependencies. Change the build configuration and the same core runs in four environments without a source change. The layer around the core, called the *host*, gets pixels onto the screen and input events into the core. Two hosts are bare-metal microcontrollers, one driving a monochrome OLED, the other a color display over SPI, a bus for exchanging data with peripherals. The other two are Cinux, our studio's educational x86-64 OS built from scratch, and a regular desktop. You'll see the terms *core* and *host* a lot.

The project starts from an empty repository rather than a fork, so you can follow the construction of a multi-host GUI framework from the very beginning. If all you want is a library you can use today, the README itself points out that there are more mature alternatives. What makes visor worth reading is the reasoning behind each layer. Work proceeds in batches, and a batch is complete only when all its tests pass.

## What runs today

As of 2026-12-04, the four targets are at different stages. Let's look at the desktop, Cinux, and then the two microcontrollers. The offscreen host doesn't count as a fifth target. It's a stand-in for tests on a PC and exports the pixels as PBM images, a simple bitmap format, instead of driving a display. We've already run the whole sequence from events through state changes to pixels on this host.

- Both desktop window hosts work. The X11 implementation, `X11WindowHost`, and the Wayland implementation can each open a window on the desktop.
- The visor side of the Cinux host is done. We've tested frame expansion (unpacking canvas pixels into the format Cinux accepts) and event translation (converting kernel input events into visor events) on a PC. The kernel adapter is a separate piece of work in the Cinux repository and is still in progress.
- For microcontrollers, only the logic is in place. The SSD1306, a controller for 128×64 monochrome OLED displays, stores pixels in pages. We can convert the canvas's row layout to that page layout. The I2C transfers and initialization sequence still need to be written. I2C is another peripheral bus. Neither the OLED board nor the SPI color display board is connected yet.

The README's section on work in progress also lists more widgets and layouts, physical OLED and SPI color display boards, and the adapter between the Cinux host and the kernel.

## What you'll need to know

Basic C++ syntax and some familiarity with templates are enough. The author introduces concepts and CTAD (class template argument deduction, where the compiler infers template arguments from constructor arguments) as they come up. There are no separate prerequisites for those. You should be comfortable at a command line, but the walkthrough gives you the CMake and CTest commands one at a time. No GUI or embedded experience is required. There isn't a single line of graphics code in Chapter 1. You'll need Linux, and WSL works too. We'll cover the software to install under Getting started.

## Optional background reading

You don't need to read these first. Come back to them when you reach the corresponding part of visor and want the details.

- [Bitwise operations and evaluation order](../../../vol1-fundamentals/c_tutorials/03B-bitwise-and-evaluation.md): On visor's monochrome canvas, one bit represents one pixel. That's what Chapter 3's bit manipulation library, `BitRange`, `BitMask`, and `Bitmap`, works with.
- [std::variant: A type-safe union](../../../vol2-modern-features/ch04-type-safety/03-variant.md): visor uses `std::variant` for input events such as pointer motion, button presses and releases, and key presses and releases. Here's how it works.
- [constexpr and compile-time computation](../../../vol2-modern-features/ch02-constexpr/): visor checks the byte budget for its strip buffer with `static_assert`. The raster profile, a combination of canvas dimensions and pixel format, determines the buffer's shape at compile time.
- [CMake fundamentals](../../../vol7-engineering/chapter01-cmake-fundamentals/): The visor walkthrough gives you the CMake and CTest commands. Read this if you'd like to understand what each command does.
- [Embedded development](../../embedded/): Both the OLED and SPI color display hosts will eventually run on bare-metal microcontrollers. This is where to pick up the background on peripherals when work on the boards starts.

## Getting started

Run the commands from the root of your `visor` clone. You'll need a C++23 compiler such as GCC, CMake 3.28 or later, and Ninja. For the X11 host, install the Xlib development files too. Configuration, the step where CMake reads the project and generates the build system, needs `python3` version 3.11 or newer and uses only the standard library. Installing clang-format, clang-tidy, and Doxygen adds targets for formatting checks, static analysis, and API documentation respectively. All three are optional for configuring, building, and testing. You can also omit the ARM cross-toolchain, but one cross-compilation test looks for it, so CTest won't give you an all-clear without it.

```bash
git clone https://github.com/Awesome-Embedded-Learning-Studio/visor.git
cd visor
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_CXX_COMPILER=g++
cmake --build build
ctest --test-dir build --output-on-failure
```

If you don't have desktop development libraries, replace the third command with the one below. The `core-only` profile leaves out the X11 and Wayland hosts but keeps everything else.

```bash
cmake -S . -B build -G Ninja -DVISOR_PROFILE=core-only
```

Look for `100% tests passed` in the CTest summary. If you have no ARM cross-toolchain installed, the cross-compilation test will fail and you won't see 100%. It looks first for the armv7 compiler under `/opt/arm-gnu-toolchain`, then falls back to an ARM toolchain on `PATH` or elsewhere on the system.

::: tip Open a window on the desktop
Once you've built the X11 host, run `DISPLAY=:0 ./build/examples/x11_window` from the repository root. The README author tried this on WSLg, the part of WSL that displays GUI windows. There are also two live examples, a signal display in `examples/signal` and Snake in `examples/snake`. Both take `--demo` and `--self-test`. The latter runs on the offscreen host and needs no display server. Even without a desktop, you can run `./build/examples/signal --self-test` and `./build/examples/snake --self-test`.
:::

## Reading order

Read the chapters in order and run the checks at the end of each one. Try the red/green experiments too: deliberately break an assertion, watch the test fail, and put it back. Chapter 4's canvas depends on Chapter 3's bit library, Chapter 6 uses the bit layout formula from Chapter 4, and Chapter 7 ties together the first six chapters. Skip ahead and you'll miss the context.

Start at the [visor walkthrough overview](https://github.com/Awesome-Embedded-Learning-Studio/visor/blob/main/document/tutorials/README.md) for all 44 chapters. Here's what each stretch covers, with links to the first chapter in each group.

- Chapters 1–7, starting with [the project skeleton](https://github.com/Awesome-Embedded-Learning-Studio/visor/blob/main/document/tutorials/01-skeleton.md): Set up a build and tests in an empty repository, write a monochrome canvas and a pen, then isolate the core behind a single table of host functions. The offscreen host produces our first image that we can compare pixel by pixel with a reference.
- Chapters 8–12, starting with [events and clocks](https://github.com/Awesome-Embedded-Learning-Studio/visor/blob/main/document/tutorials/08-events-clock.md): Events and time enter the host interface. The core gets its first widget tree, a parent-child hierarchy of controls. Buttons change color when pressed, and a focus chain lets Tab move keyboard focus among widgets. `run_dirty` fetches events and repaints in one loop. Each widget reports the regions that changed, so we only redraw those regions.
- Chapters 13–19, starting with [the fontgen converter](https://github.com/Awesome-Embedded-Learning-Studio/visor/blob/main/document/tutorials/13-fontgen.md): An external tool cuts PBM images into bitmaps in the canvas format and writes them to headers. We implement the logic for SSD1306 page layout, draw bitmaps with basic graphics primitives, render glyphs, measure text, and display a `Label` widget. Proportional glyphs from BDF, a bitmap font format, make their way into generated headers.
- Chapters 20–25, starting with [gestures and press ownership](https://github.com/Awesome-Embedded-Learning-Studio/visor/blob/main/document/tutorials/20-gestures.md): We decide which widget owns a press and who handles the drag. Layout boxes arrange widgets, sliders respond to dragging, and text fields take keyboard input. The visor side of the Cinux host is completed here. Radio groups, drop-downs, themes, and rounded corners round out this stretch.
- Chapters 26–31, starting with [X11](https://github.com/Awesome-Embedded-Learning-Studio/visor/blob/main/document/tutorials/26-x11-start.md): Work begins on desktop window hosts. X11 is the first to open a real window. The examples progress from static panels to a live signal display and Snake. Color has three levels: the widget requests a role, the theme supplies the ink, and the canvas stores pixels.
- Chapters 32–44, starting with [the wheel, modifiers, and time](https://github.com/Awesome-Embedded-Learning-Studio/visor/blob/main/document/tutorials/32-wheel-modifiers-time.md): We add details like wheel input and double-clicks, let an open drop-down extend beyond the window, and expand from one monochrome pixel format to three formats by adding RGB565 and XRGB8888. After X11 comes the Wayland host.

## Related reading

- [Building an operating system](../../operating-system/): Cinux is one of visor's four hosts. visor's `BitRange`, `BitMask`, and `Bitmap` were ported from Cinux.
- [Systems programming](../../systems-programming/): A window host has to talk to the OS. The translation layer for evdev, the Linux kernel's input event interface, mirrors only three fields of a kernel event. Opening `/dev/input` and calling ioctl are left to the host. The Linux file I/O chapter covers open, read, and write, and the articles on terminals and daemons use ioctl. Start there for background on system calls.
- [Tutorial_AwesomeQt](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeQt): Another companion repository from the studio. It shows you how to use an established GUI framework, complementing visor's approach of building one from scratch.

## License

If you'd like to use visor's code, it's available under the MIT license.

## What's not covered

If you came looking for ImGui or 2D or 3D rendering, there's no material on those topics here yet. An old placeholder mentioned them in the description, but this page makes no promises about them.
