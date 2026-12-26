---
title: "Releasing ZerOS v0.1.0: From Host Tests to Blinking an LED"
description: "We ran 15 host tests from a separate checkout of ZerOS v0.1.0, compared the serial heartbeats in Renode and QEMU, and built the Blue Pill LED firmware. We didn’t flash a board. The article includes flashing instructions and the expected behavior of the LED on PC13."
chapter: 9
order: 4
tags:
  - stm32f1
  - intermediate
  - 嵌入式
  - 工具链
difficulty: intermediate
platform: stm32f1
cpp_standard: [23]
reading_time_minutes: 7
prerequisites:
  - "Tickless Idle: Handling Races and the 24-Bit SysTick Limit"
related:
  - "Run for Five Seconds, Say Your Line: CI Smoke Testing, Include Firewall, and Size Gate"
current_status:
  title: Releasing v0.1.0
  detail: We’re still polishing this ZerOS article.
  variant: polishing
  icon: 🎉
translation:
  source: documents/vol8-domains/embedded/zeros/09-second-board-and-release/04-release-v010.md
  source_hash: 1310e1d0acd216929931d38e9a1e252c42493a46e13cddbe30efc16483f55214
  translated_at: '2026-12-26T05:58:45+00:00'
  engine: anthropic
  token_count: 1900
---

# Releasing ZerOS v0.1.0: From Host Tests to Blinking an LED

In the previous article, we put a task to sleep four times for 500 milliseconds each. With tickless idle off, we counted 2000 periodic interrupts in two seconds. With it on, we saw no periodic interrupts and 12 one-shot firings. The task still woke up on time after every nap.

We’re ready to release ZerOS. Take a look at how the old `README.md` told us to run an example:

> ````markdown
> # ZerOS: A toy C++23 written OS
>
> for fun!
>
> ```shell
> # configure (cross toolchain, once)
> cmake -B build -DCMAKE_TOOLCHAIN_FILE=cmake/arch/arm-none-eabi.cmake
>
> # build & run in Renode
> cmake --build build --target renode-bluepill
> ```
> ````

Try the second command from the old README on [ZerOS v0.1.0](https://github.com/Awesome-Embedded-Learning-Studio/ZerOS/tree/v0.1.0) and CMake won’t find a target called `renode-bluepill`. Each example now has its own name. To see the serial heartbeat, use `run-heartbeat`.

The Chinese README for the release has five badges at the top. Select English to open `README.en.md`. One badge says MIT. Read the license section at the bottom and you’ll see the distinction: ZerOS uses MIT, while the README lists ST’s CMSIS device headers under `third_party/` separately under Apache-2.0.

## Run the Host Tests in a Clean Checkout

Keep your experimental directory and clone the release somewhere else. Once you enter `zeros-release`, run the remaining commands from the root of that checkout.

```shell
git clone --branch v0.1.0 https://github.com/Awesome-Embedded-Learning-Studio/ZerOS.git zeros-release
cd zeros-release
git rev-parse HEAD
```

Check that the last command prints `6c0a4f73314513d6326fe4b5cc56fe00c3eb325b`. We don’t need a board yet. We’ll run the unit tests on Linux with a C++23-capable GCC. The project requires CMake 3.20 or later. The first configure step needs internet access because CMake downloads the Catch2 test framework from GitHub via `FetchContent`.

```shell
cmake -S . -B build-host -DZEROS_BUILD_TESTS=ON -DCMAKE_BUILD_TYPE=Debug
cmake --build build-host -j 4
ctest --test-dir build-host --output-on-failure
```

Look for the pool test, `test_bitmap_pool`, in the CTest output. The last test checks the stack watermark:

```text
15/15 Test #15: test_stack_watermark .............   Passed    0.01 sec

100% tests passed out of 15
```

## Two Board Models, the Same Two Serial Messages

With `ZEROS_BUILD_TESTS` enabled, CMake generated only the host test targets. To build Cortex-M3 firmware, we’ll use a separate `build` directory so we don’t pick up the host compiler settings from `build-host`.

From the root of `zeros-release`, run only the three commands in [Set Up the Device Headers](../01-heapless-memory/05-pool-on-blue-pill.md#device-headers) to fetch the submodules and check that `stm32f1xx.h` is present. Stay on v0.1.0. Don’t switch revisions or look for the old `example/main.cpp`. With `arm-none-eabi-gcc` 14 or later and Renode installed, we can run the Blue Pill heartbeat:

```shell
cmake -S . -B build -DCMAKE_TOOLCHAIN_FILE=cmake/arch/arm-none-eabi.cmake
cmake --build build --target run-heartbeat -j 4
```

If you see `E04: Could not resolve type: 'I2C.STM32F4_I2C'`, Renode stopped while loading the board description. With Renode 1.17.1 we edited `src/board/stm32f103_bluepill/sim/renode/bluepill.repl` in the experimental checkout only. Prefix lines 44 through 50 with `//` to comment out `i2c1`, `i2c2`, and their interrupt connections, then rerun `run-heartbeat`. We’re checking the serial port here, not testing I2C.

Look for `usart1` in the Renode log. Here are the serial messages with timestamps and log prefixes removed:

```text
ZerOS demo: heartbeat
Hello! ZerOS
A heartbeat example!
```

We’ll reuse the same `build` directory for QEMU’s MPS2-AN385. Make sure `qemu-system-arm` and `timeout` are available in your shell, then run the example for the second board:

```shell
cmake --build build --target run-mps2-heartbeat -j 4
```

```text
ZerOS demo: heartbeat (mps2)
Hello! ZerOS
A heartbeat example!
```

Only the first line has changed: it now includes `(mps2)`. Two tasks print one message each, sleep for 500 milliseconds, then wake up and print again. When you see `timeout - normal exit for a resident demo`, the launcher has stopped QEMU at the time limit. The tasks themselves never exit.

## Build the LED Firmware for the Blue Pill

The last command in the README’s quick start, `flash-heartbeat`, puts the serial heartbeat on the board. For the onboard LED, we want `blink` from the examples table. You can build it without a board. The `zeros-demo-blink` target doesn’t flash anything:

```shell
cmake --build build --target zeros-demo-blink -j 4
```

Here’s the memory usage the linker reported when we built `zeros-demo-blink.elf`:

```text
Memory region         Used Size  Region Size  %age Used
           FLASH:        4180 B        64 KB      6.38%
             RAM:        2596 B        20 KB     12.68%
```

::: warning Flashing overwrites the firmware on the board
We verified that the firmware compiled and linked. We didn’t flash it or check the LED on a physical board. Only run `flash-blink` if you’re ready to overwrite the existing firmware, have OpenOCD installed, and have connected the Blue Pill via ST-Link:

```shell
cmake --build build --target flash-blink
```

:::

In the [LED task source](https://github.com/Awesome-Embedded-Learning-Studio/ZerOS/blob/v0.1.0/src/board/stm32f103_bluepill/example/blink/main.cpp#L22-L31), driving PC13 low turns the LED on. The task sleeps for 1000 milliseconds after each toggle, so we expect one second on and one second off.

## From the Superloop to v0.1.0

When we set up the project, the superloop in `main` waited for interrupts and the serial port printed `tick` once a second. We didn’t have a single task yet. We [tried the memory pool in a bare-metal Blue Pill program](../01-heapless-memory/05-pool-on-blue-pill.md), built the clock and scheduler, and got two tasks to take turns greeting us. Now we hear `Hello! ZerOS` again on a second board in QEMU.

The v0.1.0 README lists 12 examples. To repeat the four naps from the opening experiment, stay in this checkout and use [the two configure commands from the previous article](./03-tickless-idle.md). In both build commands, change the target from `zeros-demo-tickless` to `run-tickless` so Renode runs each version of the firmware. That’s where we’ll leave ZerOS for now.
