---
title: "The Second Board and Departure: QEMU, Tickless, v0.1.0"
description: "Port ZerOS to QEMU’s MPS2-AN385, measure stack usage and interrupts during idle time, and build the heartbeat and LED examples from v0.1.0."
chapter: 9
order: 0
tags:
  - stm32f1
  - intermediate
  - 嵌入式
  - 工具链
difficulty: intermediate
platform: stm32f1
cpp_standard: [23]
translation:
  source: documents/vol8-domains/embedded/zeros/09-second-board-and-release/index.md
  source_hash: c39ba2a35b88ba4e28b8a54e0e039e26a5abe1010344a24d688e3efbcc3e2a23
  translated_at: '2026-12-26T05:58:45+00:00'
  engine: qwen3:14b
  token_count: 1111
---
# The Second Board and Departure: QEMU, Tickless, v0.1.0

> We publish one article at a time, and all four articles in this chapter are now online. This marks the completion of our entire handcrafted journey.

## Overview

How much of the kernel has to change when we switch boards? We move the heartbeat program to QEMU’s MPS2-AN385 model, use a stack watermark to check how much stack a task has used, and count how many interrupts tickless idle saves.

At `v0.1.0` we rerun the host tests and compare the serial output from Renode and QEMU. You can build the LED firmware without a board. You only need to flash it if you want to see the LED blink.

## Lab Setup

For the release checks, we ran the host tests on Linux with GCC 16.2.1 and built the C++23 firmware with `arm-none-eabi-g++` 16.2.0. We used Renode 1.17.1 and QEMU 11.1.4.

## Articles on Site

<ChapterNav variant="sub">
  <ChapterLink href="01-qemu-mps2-second-board">Same heartbeat in QEMU: Second board with zero modifications, fulfilling the thin port</ChapterLink>
  <ChapterLink href="02-stack-watermark">Filling the stack with magic numbers: Upgrading canary to watermark, determining stack depth based on evidence</ChapterLink>
  <ChapterLink href="03-tickless-idle">Tickless Idle: Handling Races and the 24-Bit SysTick Limit</ChapterLink>
  <ChapterLink href="04-release-v010">Releasing ZerOS v0.1.0: From Host Tests to Blinking an LED</ChapterLink>
</ChapterNav>

We've journeyed from the super loop all the way to v0.1.0, completing the entire handcrafted journey. Every line of code you reproduce is from the same tree as the reference solution. As you go deeper, the kernel will be in your own hands.
