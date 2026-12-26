---
title: "A World Without a Heap: Managing a Fixed-Size Block Pool with a Bitmap"
description: "Manage a fixed-size block pool with a bitmap, test Make and Destroy on the host, then check bare-metal linking and memory use in Blue Pill firmware."
chapter: 1
order: 0
tags:
  - stm32f1
  - intermediate
  - 嵌入式
  - 内存管理
  - expected
difficulty: intermediate
platform: stm32f1
cpp_standard: [23]
translation:
  source: documents/vol8-domains/embedded/zeros/01-heapless-memory/index.md
  source_hash: b8ee38dea49502237254a75068193b46f07f60797638f8cb718e3b3b29557866
  translated_at: '2026-12-26T05:58:45+00:00'
  engine: glm-5.3-refresh
  token_count: 975
---

# A World Without a Heap: Managing a Fixed-Size Block Pool with a Bitmap

## Overview

Where do task control blocks and messages live in a kernel without a heap? We reserve a region of memory, divide it into equal-sized blocks, and track free blocks with a bitmap. Once you’ve written `Make` and `Destroy`, you can construct objects in the pool and return the storage when you’re done.

The host tests pass. What else do we need on the Blue Pill? We build the same pool into the firmware, see who provides `memset`, and use the linker’s output to check how much RAM the pool takes up.

## Lab Setup

We build the C++23 firmware with the Arm GNU toolchain (`arm-none-eabi-g++` 16.2.0) and the project’s CMake settings (`-Os`), then read the serial output from the Blue Pill model in Renode 1.17.1.

## Articles at This Station

<ChapterNav variant="sub">
  <ChapterLink href="01-why-pool-and-bitmap">A World Without a Heap: How Memory Gets Handed Out, and What a Bitmap Is</ChapterLink>
  <ChapterLink href="02-write-the-bitmap">Writing the Bitmap: A Fixed-Capacity Bitmap</ChapterLink>
  <ChapterLink href="03-block-pool">Fixed-Size Block Pool: An Allocator with One Bit per Block</ChapterLink>
  <ChapterLink href="04-make-destroy-and-guards">Make/Destroy: Typed Birth and Death, and the Compile-Time Line of Defense</ChapterLink>
  <ChapterLink href="05-pool-on-blue-pill">Moving the Pool to the Blue Pill: From Link Errors to Serial Output</ChapterLink>
</ChapterNav>
