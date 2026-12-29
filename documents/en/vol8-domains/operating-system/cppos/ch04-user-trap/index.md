---
title: "Station 4: Entering User Mode for the First Time"
description: "We get the RV64 processor to use our Sv39 page table, execute two user instructions, and bring 42 back to the C++ kernel."
chapter: 4
order: 0
sidebar_order: 4
tags: [host, cpp-modern, beginner, 实战]
difficulty: beginner
platform: host
cpp_standard: [23]
translation:
  source: documents/vol8-domains/operating-system/cppos/ch04-user-trap/index.md
  source_hash: 6865277966be8f4fbed395216bfef3da52c3a90e076df71badd42397a7c12b1c
  translated_at: '2026-12-29T06:21:14+00:00'
  engine: anthropic
  token_count: 377
---

# Station 4: Entering User Mode for the First Time

In [Station 3](../ch03-sv39/index.md), we put the same `0x10000` in two page table trees and walked the tables with our own C++ functions. Now we’d like the processor itself to fetch an instruction from that address. But which of the pages we gave the user last time allowed execution?

Open two terminals. We’ll keep working on the C++23 project in `~/cppos-lab/mine`. Once you’ve built the kernel in `build-04`, start QEMU in the original window. In the other, we’ll use GDB to watch the processor execute one instruction at a time.

<ChapterNav variant="sub">
  <ChapterLink href="01-privilege">How the Processor Gets from Supervisor Mode to User Mode</ChapterLink>
  <ChapterLink href="02-probe">Our First User Program Is Just Two Instructions Long</ChapterLink>
  <ChapterLink href="03-context">Laying Out Registers in a Context Structure with the Kernel Stack Pointer in Slot 0</ChapterLink>
  <ChapterLink href="04-satp">Writing satp to Put the Page Tables in Charge of Address Translation</ChapterLink>
  <ChapterLink href="05-sret">Loading the User Stack Before sret Takes the Processor into User Mode</ChapterLink>
  <ChapterLink href="06-ecall">How the Kernel Saves the 42 in a0 After ecall</ChapterLink>
</ChapterNav>

When we get to `satp` and `sret`, you’ll see a `!` after each of two boots. The first time we jump there ourselves to print it. The second time the user program has actually come back. Can you tell those two runs apart in GDB?

Once we’ve written the code that runs on the way back from `ecall`, run `check` and compare the serial logs from the two kernels. We’re looking for the last two lines:

```text
U-mode ecall: 42
back in supervisor mode
```

For now we still have to write those two user instructions inside the kernel. To write a longer program in C++, we’ll need to [build it as a separate executable](../ch05-elf/index.md).
