---
title: "Station 10: Giving Programs a Home"
description: "We register user programs in a RAM file system and have the parent start ls, ps, and mem by name to inspect the directory, process states, and free pages in the pool."
chapter: 10
order: 0
sidebar_order: 10
tags: [host, cpp-modern, beginner, 实战]
difficulty: beginner
platform: host
cpp_standard: [23]
translation:
  source: documents/vol8-domains/operating-system/cppos/ch10-ramfs/index.md
  source_hash: 3a01fcc9cb33e1f51126d45e166c4061ddfe73c2e74682b2756f59648f3a6053
  translated_at: '2026-12-29T06:20:34+00:00'
  engine: anthropic
  token_count: 654
---

# Station 10: Giving Programs a Home

At [Station 9 we let the timer interrupt busy](../ch09-preempt/index.md), and you saw `mark: running` between two lines of output from `busy`. Remember who was waiting for both of them to exit? `busy` and `mark` are both children of `test`. Once `test` got the two exit codes, it exited too.

The `parent` we started at boot was waiting for `test`. Once `test` exited, I had `parent` start `ls` to check the directory. Look at the first line. How come `busy` and `mark` are both still there?

```text
busy hello ls mark mem parent ps test worker
pid state name
1 waiting parent
8 running ps
free pages: 236
```

We got the lines above by having `parent` start `ls`, `ps`, and `mem` in turn. You don't need to type commands into the emulator just yet. We won't write a shell that accepts keyboard input until Station 12. For now, if you want to run a different program, we'll have to edit `user/diagnostics/parent.cpp`.

<ChapterNav variant="sub">
  <ChapterLink href="01-directory">Why We Need a Directory When We Can Already Start Programs by Name</ChapterLink>
  <ChapterLink href="02-mount">Mounting Compiled Programs in the Directory One by One with mount</ChapterLink>
  <ChapterLink href="03-spawn">Looking Up Programs in the Directory When Starting a Process</ChapterLink>
  <ChapterLink href="04-ls">The Parent Starts ls: What Determines the Order of the Names</ChapterLink>
  <ChapterLink href="05-ps">The Parent Starts ps: Why Does It Show Up as waiting</ChapterLink>
  <ChapterLink href="06-mem">The Parent Starts mem: Where Did Twenty Pages Go</ChapterLink>
</ChapterNav>

## From a name to a program

Since we could already start a program with `Spawn("hello")` last time, [why do we need a separate directory](./01-directory.md)? Give two programs the same name with me and see which one our old lookup function actually finds. Then we'll [use mount to add programs to the directory](./02-mount.md) and try to register another entry when the directory is already full. Will the original programs still be there?

Once we [change where we look up names at process startup](./03-spawn.md), I'd like to give `hello` an alias, `hi`. We've never even built a `hi.elf`. Do you think the parent can start it with `Spawn("hi")`?

## The parent starts its children one by one

Let's [have ls read out the names](./04-ls.md). When you [inspect the process table with ps](./05-ps.md), can you still find `ls` in it? Try moving the parent's `Wait` a little later and see how the states `ps` prints differ.

We'll also [ask mem to count the pages left](./06-mem.md). Once it exits, have the parent do the counting itself. How many extra pages did we use just to check the page count? As for the size of the program segments you built, we'll use `llvm-readelf` to check your own ELF files.

Keep working in `~/cppos-lab/mine` in a Linux terminal, using the LLVM tools and bare-metal headers we installed earlier. We'll build in `build-10` and keep the extra experiments in `~/cppos-lab/lab/`.

If you'd like to compare your work with the reference project, look in the following directory:

```text
~/cppos-lab/source/code/volumn_codes/vol8-labs/cppos/ch10-ramfs/
```

We prepared the contents of these programs in the directory before startup. But what if you only decide to save some text for a program once it's already running? We'll keep working on this directory at [Station 11, where we read and write our own files](../ch11-files/index.md).
