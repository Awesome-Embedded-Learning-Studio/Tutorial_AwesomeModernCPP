---
title: "Station 9: Keeping One Program from Hogging the CPU"
description: "We let busy run a hundred million iterations, use a Supervisor timer interrupt to give mark a turn, then return to the original instruction and carry on computing."
chapter: 9
order: 0
sidebar_order: 9
tags: [host, cpp-modern, beginner, 实战]
difficulty: beginner
platform: host
cpp_standard: [23]
translation:
  source: documents/vol8-domains/operating-system/cppos/ch09-preempt/index.md
  source_hash: 3ffc97c35853eba441236f80cd39c48c63487e56c7348e98a19f20ed2c17be15
  translated_at: '2026-12-29T06:14:25+00:00'
  engine: anthropic
  token_count: 524
---

# Station 9: Keeping One Program from Hogging the CPU

When we [waited for a child to exit at the last station](../ch08-wait/index.md), `worker` made a point of calling `Yield` once. Now I'd like to try a different child, one that puts in a solid hundred million iterations between two prints. The other child has a much smaller job. All it has to do is write one line to the serial console. How long do you think it'll have to wait?

Let's [start both children](./01-busy.md) and let them run on the Station 8 kernel. If you're willing to edit that loop, a single `Yield()` inside it will change the order of the messages. But surely we can't ask the author for a copy of the source to edit every time we get a new program?

I plan to [ask OpenSBI to set a deadline ten milliseconds from now](./02-deadline.md). When time runs out, even if the user program is still in its loop, we can [return to the kernel through the interrupt entry point](./03-interrupt.md). Don't be too quick to reuse that line adding four for a system call. We'll try this with the loop we just wrote. Which instruction do you think we should resume at?

Once you see `mark: running` on the serial console, we'll [compare the output with timer preemption on and off](./04-round-robin.md). You can also print one more address in the kernel and see how far the loop had got when the CPU came back.

<ChapterNav variant="sub">
  <ChapterLink href="01-busy">A Hundred Million Iterations: How Long Does the Other Program Wait</ChapterLink>
  <ChapterLink href="02-deadline">Getting the CPU to Notify the Kernel in Ten Milliseconds</ChapterLink>
  <ChapterLink href="03-interrupt">When Time Runs Out During a Kernel Serial Write</ChapterLink>
  <ChapterLink href="04-round-robin">It's mark's Turn: Where busy Resumes Computing</ChapterLink>
</ChapterNav>

## Which project to keep working on

Open your Linux terminal (24.04) and go back to your own `~/cppos-lab/mine`. This time we'll put the build output in `build-09`. We'll still compile as C++23 with [the tools from Station 1](../ch01-boot/01-first-boot.md) and [the headers from Station 2](../ch02-frames/01-headers.md).

To compare what changed between the two stations, look at `ch08-wait` and `ch09-preempt` in the following directory:

```text
~/cppos-lab/source/code/volumn_codes/vol8-labs/cppos/
```

I built `busy` with [the Arch Linux tools listed at Station 1](../ch01-boot/index.md). Your instruction addresses may differ. Even if the programs we build are identical, do you think the timer will interrupt the same instruction every time?

We've added quite a few more programs to the build script. Once we [give the programs a home at the next station](../ch10-ramfs/index.md), we'll be able to use `ls` in our own system to list all those names.
