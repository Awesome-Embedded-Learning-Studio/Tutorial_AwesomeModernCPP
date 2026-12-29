---
title: "Station 1: Getting the Kernel Running"
description: "We start with one line of serial output from the reference project, then work from an empty directory to write a C++ kernel that can boot, print, and shut down. We finish with a zeroing experiment on the startup assembly."
chapter: 1
order: 0
sidebar_order: 1
tags: [host, cpp-modern, beginner, 实战]
difficulty: beginner
platform: host
cpp_standard: [23]
translation:
  source: documents/vol8-domains/operating-system/cppos/ch01-boot/index.md
  source_hash: 2d2214af6b5125248dcc324b388e638146fff6f1cf00e13c19e02d96fa2e502b
  translated_at: '2026-12-29T06:22:58+00:00'
  engine: anthropic
  token_count: 618
---

# Station 1: Getting the Kernel Running

We won't get the `cppos>` prompt you saw in the [project guide](../index.md) until we've written the command interpreter. By then, when you type `hello`, the kernel will look up the program to run by name. But at boot, who finds the kernel we've written and runs it? [What an Operating System Is and How Big Ours Will Be](./00-what-is-os.md) gives us the background to that question, then looks at how far we'll go in these thirteen stations.

<ChapterNav variant="sub">
  <ChapterLink href="00-what-is-os">What an Operating System Is and How Big Ours Will Be</ChapterLink>
  <ChapterLink href="01-first-boot">Booting Our C++ Kernel for the First Time</ChapterLink>
  <ChapterLink href="02-cross-compile">Cross-Compiling and Linking the Kernel at 0x80200000</ChapterLink>
  <ChapterLink href="03-boot-asm">Startup Assembly: Setting Up the Stack, Zeroing Memory, and Calling C++</ChapterLink>
  <ChapterLink href="04-console">Writing a Kernel Console, Starting with a Lowercase c</ChapterLink>
  <ChapterLink href="05-shutdown">Why Returning from a C++ Function Doesn't Shut Down the Machine</ChapterLink>
  <ChapterLink href="06-boot-lab">Why the Tests Still Passed After We Removed the Zeroing Code</ChapterLink>
</ChapterNav>

## A First Look Before We Start in an Empty Directory

When we [boot our C++ kernel for the first time](./01-first-boot.md), pay attention to the text that scrolls past in the terminal. We wrote just one `Print`. Where did all those lines of English above it come from? Open a Linux terminal to follow along. The [cppos home page](../index.md#动手之前要备好的工具) covers installing the tools. The reference project we'll run is in `code/volumn_codes/vol8-labs/cppos/ch01-boot/` in the repository. We'll make our changes in a copy under `~/cppos-lab/reference`.

Once you've seen the kernel running, we'll put the reference project aside. In a new, empty directory called `~/cppos-lab/mine`, we'll start with a single instruction that jumps back to itself. From then on we'll pick up where we left off each time and add to the code we've already written.

Can the RISC-V processor in the emulator understand a C++ function you write on your computer? We'll [cross-compile a function and link the kernel at 0x80200000](./02-cross-compile.md), then wait for it at the kernel entry point with the debugger GDB. Next we'll [set the stack pointer, clear `.bss` to zero, and call into C++ from assembly](./03-boot-asm.md). Every kernel written in C++ has to handle these four jobs itself. The runtime library does them for ordinary programs, but our kernel has no runtime library.

After all that debugging, it's time to let the kernel speak for itself. We'll [write a console starting with a lowercase c](./04-console.md) and print the `cppos: supervisor online` we saw on our first boot. But once we're done printing, [why doesn't returning from a C++ function shut down the machine](./05-shutdown.md)? Once we solve the shutdown problem, we can even let the computer check the serial output after every boot for us.

We've also left you an experiment. If we [remove the zeroing code](./06-boot-lab.md), will the tests we just wrote notice? We'll do this experiment separately in `~/cppos-lab/lab/bss`. Keep the project in `mine` intact. We'll need it again when we [manage physical memory at the next station](../ch02-frames/index.md).
