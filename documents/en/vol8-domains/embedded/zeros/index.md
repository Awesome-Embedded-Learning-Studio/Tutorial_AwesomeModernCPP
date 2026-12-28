---
title: "Hand-Rolling ZerOS: From Bare Metal to an RTOS"
description: "Build a C++23 bare-metal RTOS from an empty repository through the release of ZerOS v0.1.0."
platform: stm32f1
tags:
  - stm32f1
  - advanced
  - 嵌入式
  - cpp-modern
difficulty: advanced
cpp_standard: [23]
translation:
  source: documents/vol8-domains/embedded/zeros/index.md
  source_hash: 32463891d6aa4da44931bb13ef9edadfa8637d265c7e055d2916717eeab6dfb3
  translated_at: '2026-12-26T05:58:45+00:00'
  engine: glm-5.3-refresh
  token_count: 2298
---

# Hand-Rolling ZerOS: From Bare Metal to an RTOS

Coming out of the earlier F103 tutorial, you can already write bare-metal applications fluently on top of libestdx, and ZerOS sits in `third_party` as a ready-made dependency to reach for. What we are going to do is implement its internals with our own hands. ZerOS is a C++23 bare-metal RTOS that keeps the heap, RTTI, exceptions, and the C ABI outside the door. And the real development board is simply the Blue Pill (STM32F103C8T6) at your side.

We build the kernel alongside the ZerOS source. Host tests let us check the bitmap and queues. To see the firmware run, you can watch the Blue Pill’s serial output in Renode or run another board model, `mps2-an385`, in QEMU.

We set up the project, implement the memory pool and clock, and get the scheduler to switch tasks. Once tasks can run, you’ll use semaphores, mutexes, queues, timers, and event groups. In the last two chapters we measure context switches, port the kernel to a second platform, and rebuild the examples from `v0.1.0`.

## How to Follow Along

```shell
git clone https://github.com/Awesome-Embedded-Learning-Studio/ZerOS.git
cd ZerOS
git submodule update --init
```

Keep your own project separate from the reference checkout. The [bare-metal pool experiment](01-heapless-memory/05-pool-on-blue-pill.md) uses an early heartbeat program, while the [release walkthrough](09-second-board-and-release/04-release-v010.md) uses `v0.1.0`. They have different build targets. To repeat the timing measurements on silicon or watch the onboard LED, you’ll also need a Blue Pill, ST-Link, and OpenOCD.

If you have been through the getting-started stations of the earlier F103 tutorial, entering our hand-rolling track will be the smoothest path: the toolchain, Renode, and cross-builds are all old friends of yours, and the relevant articles cover only what ZerOS does differently. Coming in without that background works too — keep the getting-started stations as a reference and consult them as you go.

## Chapter Navigation

<ChapterNav>
  <ChapterLink num="0" href="00-why-rtos/">Why an RTOS: From the Superloop to ZerOS</ChapterLink>
  <ChapterLink num="1" href="01-heapless-memory/">A World Without a Heap: Managing a Fixed-Size Block Pool with a Bitmap</ChapterLink>
  <ChapterLink num="2" href="02-time-kernel/">Give the Kernel a Second: Time and Critical Sections</ChapterLink>
  <ChapterLink num="3" href="03-first-scheduler/">Who Owns the CPU: From Ready Bitmaps to Interrupt Wakeups</ChapterLink>
  <ChapterLink num="4" href="04-sync-and-inheritance/">Correct Waiting: Counting Semaphores and Priority Inheritance</ChapterLink>
  <ChapterLink num="5" href="05-context-economics/">Whose Context: Last Words, Bottom Halves, and Timers</ChapterLink>
  <ChapterLink num="6" href="06-fairness-and-closure/">Fairness and Convergence: Time Slices, Event Groups, and Direct Notifications</ChapterLink>
  <ChapterLink num="7" href="07-api-and-ci/">Tidy-up and Gatekeeping: Demo Registry and CI</ChapterLink>
  <ChapterLink num="8" href="08-performance-on-silicon/">True Silicon Stopwatch: How Much Does a Context Switch Cost?</ChapterLink>
  <ChapterLink num="9" href="09-second-board-and-release/">The Second Board and Departure: QEMU, Tickless, v0.1.0</ChapterLink>
</ChapterNav>

All ten stations are now online — we wrote our way from the superloop all the way to hanging out the release shingle. You can follow from the very beginning, or pick whichever station interests you and start reading there.
