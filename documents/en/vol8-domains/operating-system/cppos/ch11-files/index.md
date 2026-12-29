---
title: "Station 11: Reading and Writing Our Own Files"
description: "We'll have the parent start write and cat in turn, keep a file in memory that another process can read, and check whether the original bytes survive a failed save."
chapter: 11
order: 0
sidebar_order: 11
tags: [host, cpp-modern, beginner, 实战]
difficulty: beginner
platform: host
cpp_standard: [23]
translation:
  source: documents/vol8-domains/operating-system/cppos/ch11-files/index.md
  source_hash: d650e53f1f520759f7b940d46fbbbed5dd129a64bf25674d774da263b1026b48
  translated_at: '2026-12-29T06:11:13+00:00'
  engine: anthropic
  token_count: 607
---

# Station 11: Reading and Writing Our Own Files

Let's have `write` write `hello from RAM`. Once it's exited and we've even reclaimed the memory pages it used, we'll have the parent process start `cat`. All we tell `cat` is that the file is called `note`. Where's it going to find the words we just wrote?

In [the directory from the previous station](../ch10-ramfs/index.md), we can find `hello` as soon as we boot because the linker put the program's contents into the kernel when we built it. But even if you put the words you want to save right in the parent process, there's still no `note` in the directory. We need to set aside some space for files in the kernel so another process can come along and read a file after the writer exits. Shut down the emulator and `note` disappears too.

<ChapterNav variant="sub">
  <ChapterLink href="01-directory">Our Directory Holds Programs but Has No Storage for Data Files Yet</ChapterLink>
  <ChapterLink href="02-storage">Setting Aside Storage Next to the Directory and Saving Files by Name</ChapterLink>
  <ChapterLink href="03-transfer">Moving Bytes In and Out with Save and Load</ChapterLink>
  <ChapterLink href="04-write">The Parent Starts write to Save Its Arguments as a File</ChapterLink>
  <ChapterLink href="05-cat">The Parent Starts cat to Read the File Byte by Byte</ChapterLink>
  <ChapterLink href="06-read-only">The Directory Rejects Writes Under a Program's Name</ChapterLink>
  <ChapterLink href="07-preserve">Reading Back the Original Contents After a Failed Save</ChapterLink>
</ChapterNav>

## Picking Up Where You Left Off in Your Project

Open `~/cppos-lab/mine` in a Linux terminal and continue with the C++23 project from last time. We'll build in `build-11`. You'll also need two tests from `~/cppos-lab/source/code/volumn_codes/vol8-labs/cppos/ch11-files/`. We'll pick up `test/ramfs.cpp` when we get to file storage and `test/line.cpp` when we get to command arguments.

1. [Our Directory Holds Programs but Has No Storage for Data Files Yet](./01-directory.md). We'll change a byte we lent the directory and see what we read when we look up the same name again.
2. [Setting Aside Storage Next to the Directory and Saving Files by Name](./02-storage.md). We'll allocate storage slots ourselves and try shortening a long file.
3. [Moving Bytes In and Out with Save and Load](./03-transfer.md). You're supplying a user address, so we need to know whose page table to consult.
4. [The Parent Starts write to Save Its Arguments as a File](./04-write.md). We'll see just how many spaces after the filename we should keep.
5. [The Parent Starts cat to Read the File Byte by Byte](./05-cat.md). We'll put a zero in the middle of a file and look for it in the serial log.
6. [The Directory Rejects Writes Under a Program's Name](./06-read-only.md). We'll have the parent wait for a failure we've deliberately arranged.
7. [Reading Back the Original Contents After a Failed Save](./07-preserve.md). We'll experiment with the same name and compare the contents byte by byte before and after the failure.

You don't need to type commands into the emulator yet. We'll put the program names and arguments in `parent` and let it start the child processes for us. Once we reach [Station 12: Writing Our Own Shell](../ch12-shell/index.md), you'll be able to type them yourself after `cppos>`.
