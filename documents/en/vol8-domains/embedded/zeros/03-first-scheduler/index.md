---
title: "Who Owns the CPU: From Ready Bitmaps to Interrupt Wakeups"
description: "The scheduler selects the most urgent task with a 32-level ready bitmap and a FIFO per level. At the top of the stack, fabricate_frame creates the initial context and svc 0 triggers the first switch. Later articles cover the lost-wakeup race and typestate checks. The same scheduler passes 42 assertions on the host and interleaves output from tasks A and B every 1000 and 700 ms in Renode."
chapter: 3
order: 0
tags:
  - stm32f1
  - advanced
  - 嵌入式
  - 寄存器
  - concepts
difficulty: advanced
platform: stm32f1
cpp_standard: [23]
translation:
  source: documents/vol8-domains/embedded/zeros/03-first-scheduler/index.md
  source_hash: fee4e3e32d5a01ac6db355614a99d91ddf7d5211cd273b31c03334d5516490c6
  translated_at: '2026-12-29T06:41:29+00:00'
  engine: anthropic
  token_count: 439
---
# Who Owns the CPU: From Ready Bitmaps to Interrupt Wakeups

> We publish one article at a time, and all four chapters of this section are now online.

## Overview

The clock is ticking, but the CPU is still dozing in WFI inside `main`. Who gets the CPU now, and who decides? We'll look at the scheduler in two parts. First comes task selection. We use a 32-level ready bitmap with one FIFO per level. `pick_next` and `yield` deliberately put tasks at opposite ends of the queue: preempted tasks go back to the front, while tasks that yield go to the back. RBIT and CLZ pick the next task in a single cycle. Then comes the switch itself. `fabricate_frame` forges a birth certificate at the top of the stack. We have to get the Thumb bit in xPSR right, and `svc 0` triggers the first real context switch. You'll see all 42 assertions pass on the host and watch the output from tasks A and B interleave in Renode's serial window at intervals of 1000 and 700 ms, respectively. That's when ZerOS goes from a clock library to an RTOS.

## Articles in This Section

<ChapterNav variant="sub">
  <ChapterLink href="01-ready-bitmap-pick-next">The Most Urgent Task Runs First: Ready Bitmaps, Three Task States, and Task Selection</ChapterLink>
  <ChapterLink href="02-pendsv-first-switch">Fabricating a Birth Certificate at the Stack Top: PendSV, SVC, and the First Context Switch</ChapterLink>
  <ChapterLink href="03-lost-wakeup-and-typestate">When a Task Sleeps Forever: Lost Wakeups, park_for, and a Builder Chain That Rejects Misuse at Compile Time</ChapterLink>
  <ChapterLink href="04-thistask-and-irq-wakeup">Balancing Interrupt Priorities, Letting Interrupts Knock: ThisTask and the First Wake-up Path</ChapterLink>
</ChapterNav>

The scheduler can now perform context switches, the race condition of lost wakeups has been reproduced and fixed, and interrupts have successfully awakened sleeping tasks. Our ZerOS has now evolved from a clock library into a true RTOS. The next stop is to equip it with the correct waiting mechanism: counting semaphores and priority inheritance.
