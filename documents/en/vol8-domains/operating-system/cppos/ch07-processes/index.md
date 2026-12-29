---
title: "Station 7: Letting Multiple Processes Take Turns"
description: "We run two instances of the same worker on one core, have each return from Yield, and give the pages they used back to the pool on exit."
chapter: 7
order: 0
sidebar_order: 7
tags: [host, cpp-modern, beginner, 实战]
difficulty: beginner
platform: host
cpp_standard: [23]
translation:
  source: documents/vol8-domains/operating-system/cppos/ch07-processes/index.md
  source_hash: fa73e2fa2649a7bab8c0c58245f9fa49a58e8816defd44cf759c70bc551332d0
  translated_at: '2026-12-29T06:23:52+00:00'
  engine: anthropic
  token_count: 522
---

# Station 7: Letting Multiple Processes Take Turns

[At the last station](../ch06-syscalls/index.md) we asked the kernel to write `hello from user` to the serial port. This time we'd like the program to pause after the first line so another process can write the second. But if the two of them happen to use the same program, how do we know which one just spoke?

We'll start `worker` twice. We give the first process `A` as a name and the second `B`. Look just after the first `running`. Who wrote the line that follows it? Here's the end of our serial output from a run in single-core QEMU:

```text
A: running
B: running
A: resumed
B: resumed
all processes reaped, free pages: 256
```

Keep working on `~/cppos-lab/mine` on Linux, starting from the C++23 project at Station 6. We'll build in `build-07`. We'll put temporary experiments in `~/cppos-lab/lab` so even if you break an experiment you can keep working on the kernel.

<ChapterNav variant="sub">
  <ChapterLink href="01-process-table">One Program, Two Runs: Counting Process Table Entries</ChapterLink>
  <ChapterLink href="02-spawn">Finding a Program by Name and Giving the First Process ID 1</ChapterLink>
  <ChapterLink href="03-yield">Calling Yield to Give Someone Else the Processor</ChapterLink>
  <ChapterLink href="04-round-robin">Round-Robin Scheduling: Switching Registers and Page Tables</ChapterLink>
  <ChapterLink href="05-worker">Letting worker Check Its Own Process ID</ChapterLink>
  <ChapterLink href="06-reap">After Both Processes Exit: Checking for All 256 Free Pages</ChapterLink>
</ChapterNav>

1. [One Program, Two Runs: Counting Process Table Entries](./01-process-table.md). We'll start two copies of `sleep` at once in the terminal, then add a process table to the kernel.
2. [Finding a Program by Name and Giving the First Process ID 1](./02-spawn.md). Load two processes from one `hello.elf` and see what's stored at the same stack address in each.
3. [Calling Yield to Give Someone Else the Processor](./03-yield.md). We'll leave the system call's return value for the original process.
4. [Round-Robin Scheduling: Switching Registers and Page Tables](./04-round-robin.md). Try a loop to see what happens when you're the only one left who can run.
5. [Letting worker Check Its Own Process ID](./05-worker.md). We'll find where `Yield` returns in the user program's assembly.
6. [After Both Processes Exit: Checking for All 256 Free Pages](./06-reap.md). Boot the kernel and see if we can detect a missing page reclamation step.

This time the kernel itself started both processes. If we let one program start another and want to know what the other one eventually returned, we'll need to leave room for its exit status at [the next station](../ch08-wait/index.md).
