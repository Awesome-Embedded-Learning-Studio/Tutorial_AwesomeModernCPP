---
title: "Station 5: Loading a Real Program"
description: "We link a user program as a separate ELF file, read its entry point and load addresses from the raw bytes, set up a page table and stack, and watch it work out 42."
chapter: 5
order: 0
sidebar_order: 5
tags: [host, cpp-modern, beginner, 实战]
difficulty: beginner
platform: host
cpp_standard: [23]
translation:
  source: documents/vol8-domains/operating-system/cppos/ch05-elf/index.md
  source_hash: e5847388fb30ea6bad5faa75e703e48d2192a008a77f59669e32aa0ed3c2058c
  translated_at: '2026-12-29T06:23:52+00:00'
  engine: anthropic
  token_count: 615
---

# Station 5: Loading a Real Program

When we [first entered User mode at Station 4](../ch04-user-trap/index.md), we wrote two instructions by hand. The first one put 42 straight into a register. Look through the `user/diagnostics/probe.cpp` we're about to write. We haven't even written 42 anywhere! Yet when we booted the kernel, here's what came over the serial port:

```text
ELF: .data + .bss + stack argument verified
ELF entry: 42
user image released
```

We put 40 in a global variable and have the kernel pass in the character `2` when the program starts. Type a command with arguments in a terminal and the program can read what you typed as soon as it starts running. Now that we're writing the operating system ourselves, where should we put those characters?

<ChapterNav variant="sub">
  <ChapterLink href="01-two-images">Building the User Program and Kernel as Separate ELF Files</ChapterLink>
  <ChapterLink href="02-file-header">Opening an ELF File and Reading Its Header</ChapterLink>
  <ChapterLink href="03-program-headers">How the Program Header Table Gives Each Segment Its Virtual Address</ChapterLink>
  <ChapterLink href="04-validate">Checking Headers and Segment Bounds Before Loading an ELF File</ChapterLink>
  <ChapterLink href="05-map-segments">Filling Physical Pages by Segment Before Mapping Them for the User</ChapterLink>
  <ChapterLink href="06-stack-argument">Putting an Argument on the User Stack and Passing It in a0</ChapterLink>
  <ChapterLink href="07-exit">Our First Real User Program Exits and Hands 42 Back to the Kernel</ChapterLink>
</ChapterNav>

## Following 40 from the File into Memory

In the terminal, pick up where you left off at Station 4 in `~/cppos-lab/mine`. We'll build in `build-05` and use `~/cppos-lab/lab/` for standalone experiments. If you fetched the code at Station 2, you'll find the reference project in `~/cppos-lab/source/code/volumn_codes/vol8-labs/cppos/ch05-elf/`.

We'll [link the user program and kernel into separate ELF files](./01-two-images.md) and have the kernel report the size of the file it gets for now. Once you've [read the first 64 bytes of the file](./02-file-header.md), you'll know where to look for the program header table. Try [using that table to find the data segment](./03-program-headers.md). How many bytes into the file is the 40 we wrote, and at what address should the program read it at runtime?

Next we'll [try our pre-load checks on a truncated file](./04-validate.md). Once the kernel knows which bytes to take, we can [load each segment into user pages](./05-map-segments.md). Try writing another byte to a code page. Will the kernel still let you?

We still owe the program a `2`. Once we [put the argument on the user stack](./06-stack-argument.md), we can [run the user program from entry to exit](./07-exit.md). Who actually printed those lines at the beginning? When we [write system calls at Station 6](../ch06-syscalls/index.md), we'll let the user program ask for the printing itself.

We used the [Arch Linux tools listed at Station 1](../ch01-boot/index.md) to record file sizes and instruction addresses. Where the numbers differ, check the ELF file you linked yourself.
