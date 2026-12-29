---
title: "Station 3: Adding Virtual Memory to the Kernel"
description: "We use some of the 256 pages from the last station to build two Sv39 page table trees, give the same virtual address different contents and permissions, check them with software page walks, and return every page we borrowed."
chapter: 3
order: 0
sidebar_order: 3
tags: [host, cpp-modern, beginner, 实战]
difficulty: beginner
platform: host
cpp_standard: [23]
translation:
  source: documents/vol8-domains/operating-system/cppos/ch03-sv39/index.md
  source_hash: 6cb15a71181d85db1a4c21bb9368ffd15b0dd0487f1519806bb20012c4048c8f
  translated_at: '2026-12-29T06:23:00+00:00'
  engine: anthropic
  token_count: 617
---

# Station 3: Adding Virtual Memory to the Kernel

We wrote `Sv39 ok` to `0x10000`. How come you couldn’t even get an `S` when you read one byte at `0x10000`? We can still read the entire message back ourselves. We gave it exactly the same address both times!

[At the last station we set aside 256 pages for the kernel](../ch02-frames/index.md). Open `~/cppos-lab/mine` in the terminal and pick up the project that could print `free pages: 256`. We’ll use a few of those pages for two sets of tables. You look in one and we’ll look in the other. Let’s see which page each of us finds at `0x10000`.

<ChapterNav variant="sub">
  <ChapterLink href="01-page-number">From Virtual to Physical Addresses: Working Out an Sv39 Page Number by Hand</ChapterLink>
  <ChapterLink href="02-kernel-tree">Building a Page Table Tree for the Kernel with Identity Mappings</ChapterLink>
  <ChapterLink href="03-map">Mapping One Page with `map` When a Branch Is Missing</ChapterLink>
  <ChapterLink href="04-copy">Software Page Walks for `read` and `write`: Copying One Page at a Time</ChapterLink>
  <ChapterLink href="05-two-spaces">One Virtual Address, Two Trees: Independent Reads, Writes, and Permission Checks</ChapterLink>
  <ChapterLink href="06-release">Tearing Down a Page Table Tree: Returning User Pages Level by Level and Keeping Identity-Mapped Memory</ChapterLink>
  <ChapterLink href="07-software-walk">Walking Page Tables in the Kernel with C++23</ChapterLink>
</ChapterNav>

## Finding a page of memory from an address

- [From Virtual to Physical Addresses: Working Out an Sv39 Page Number by Hand](./01-page-number.md). Add one to `0x1fffff` and see which level’s index gets the carry.
- [Building a Page Table Tree for the Kernel with Identity Mappings](./02-kernel-tree.md). With just two borrowed pages, we can give the kernel’s code and data a 2 MiB mapping each.
- [Mapping One Page with `map` When a Branch Is Missing](./03-map.md). Leave us one page short on purpose and we’ll check whether the failed mapping leaves an unusable branch in the root table.

## When a write reaches the end of a page, can we write to the next one

- [Software Page Walks for `read` and `write`: Copying One Page at a Time](./04-copy.md). We put a `Q` at the end of the first page and check whether that `Q` is still there when the second page refuses the write.
- [One Virtual Address, Two Trees: Independent Reads, Writes, and Permission Checks](./05-two-spaces.md). Switch between the two trees on the page, then have the Linux test read the bytes in memory.
- [Tearing Down a Page Table Tree: Returning User Pages Level by Level and Keeping Identity-Mapped Memory](./06-release.md). Hand a tree to an object that already has a root and see where its original root and the tables underneath it go.
- [Walking Page Tables in the Kernel with C++23](./07-software-walk.md). We return to RV64, find the instructions that reject the write, and check how many free pages we have after destroying both trees.

The interactive example uses the mappings around `0x200000` from the Linux test in `test/space.cpp`. We won’t use the `0x10000` from the beginning until we rebuild the tables in the kernel. Both sets of tests go in `build-03`.

If we put two instructions at `0x10000`, will the processor walk the tables on its own to fetch them? We’ll tell it where the root table is when we [enter user mode for the first time](../ch04-user-trap/index.md).
