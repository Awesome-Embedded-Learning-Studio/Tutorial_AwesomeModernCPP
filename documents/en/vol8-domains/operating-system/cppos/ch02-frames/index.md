---
title: "Station 2: Managing Physical Memory"
description: "We reserve 256 pages in the kernel from Station 1, write a page pool in C++23, check allocation, return, and zeroing, then have the kernel in QEMU report its free page count."
chapter: 2
order: 0
sidebar_order: 2
tags: [host, cpp-modern, beginner, 实战]
difficulty: beginner
platform: host
cpp_standard: [23]
translation:
  source: documents/vol8-domains/operating-system/cppos/ch02-frames/index.md
  source_hash: 5056ab3843d590a4afdbee63ac0f880030c56e8a8d02ad7ecffee9896a1581ce
  translated_at: '2026-12-29T06:23:00+00:00'
  engine: anthropic
  token_count: 687
---

# Station 2: Managing Physical Memory

Toward the end of [Station 1](../ch01-boot/index.md), we printed a line of text in the kernel and promptly shut the machine down. This time we’d like to borrow a page of memory to hold a few numbers before shutting down. If we return the page and you borrow it right afterward, can you still read the numbers we wrote?

We’ll set aside 1 MiB of memory for the kernel. If each page is 4096 bytes, how many pages can we get out of that? Once we’ve written a page pool to manage them, check your answer on QEMU’s serial console. We return the page after the kernel checks the start of the page it borrowed again. Look at the free page count on the second line. The kernel calculates it by subtracting the number of pages the pool has on loan from the total.

```text
reused frame: zeroed
free pages: 256
```

<ChapterNav variant="sub">
  <ChapterLink href="01-headers">Which C++ Headers Can We Still Use in an RV64 Kernel</ChapterLink>
  <ChapterLink href="02-page">Why We Still Need alignas for a 4096-Byte Object</ChapterLink>
  <ChapterLink href="03-pool">Building a Page Pool with take and release</ChapterLink>
  <ChapterLink href="04-reuse">Zeroing a Returned Page Before Lending It Out Again</ChapterLink>
  <ChapterLink href="05-owner">Giving unique_ptr a Deleter That Returns a Page</ChapterLink>
  <ChapterLink href="06-host-tests">Finding the Line That Reads a Page After Returning It</ChapterLink>
  <ChapterLink href="07-boot-pages">Letting the Kernel Count: free pages: 256</ChapterLink>
</ChapterNav>

## Where to pick up the code

Continue from [the project as it stood at shutdown in the fifth article of Station 1](../ch01-boot/05-shutdown.md). Your own code is still in `~/cppos-lab/mine`. Leave the separate zeroing experiment from the sixth article where it is. If you checked out only the reference code for Station 1, follow [the header experiment](./01-headers.md) to get the remaining projects too. If you have the full repository, there’s no need to download it again.

You’ll find [the Station 2 reference project](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/tree/main/code/volumn_codes/vol8-labs/cppos/ch02-frames) in `code/volumn_codes/vol8-labs/cppos/ch02-frames`. We’ll write our standalone programs in `~/cppos-lab/lab`. In [the sixth article, we’ll try reading a page after returning it on Linux](./06-host-tests.md). Only then will we create `build-02` in our own project. Don’t reuse `build` from Station 1.

## Following a page through the pool

1. [Which C++ Headers Can We Still Use in an RV64 Kernel](./01-headers.md). We compile an array twice with the same Clang and see why switching targets makes the headers disappear.
2. [Why We Still Need alignas for a 4096-Byte Object](./02-page.md). Measure the starting addresses of two adjacent pages.
3. [Building a Page Pool with take and release](./03-pool.md). We return the same page twice in a row and see whether that throws off the count.
4. [Zeroing a Returned Page Before Lending It Out Again](./04-reuse.md). We fill it with 99s, then you borrow it again and count them.
5. [Giving unique_ptr a Deleter That Returns a Page](./05-owner.md). We use a pair of braces to see when the page goes back.
6. [Finding the Line That Reads a Page After Returning It](./06-host-tests.md). You can try this on Linux without booting QEMU every time.
7. [Letting the Kernel Count: free pages: 256](./07-boot-pages.md). We find the page pool in the symbol table and look at the instructions that zero a page.

Starting with Station 2, the projects ask the bare-metal GCC where its headers are. See [the article on headers](./01-headers.md) for installation instructions.

Once our free page count is back to 256, [we’ll use these pages to build page tables at the next station](../ch03-sv39/index.md).
