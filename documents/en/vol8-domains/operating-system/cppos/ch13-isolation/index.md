---
title: "Station 13: What Happens to the Other Programs When One Goes Wrong"
description: "We test process isolation in cppos under QEMU, have an ordinary user process exit on a page fault and send a result back to the waiting shell, then exit the inner and outer shells in turn."
chapter: 13
order: 0
sidebar_order: 13
tags: [host, cpp-modern, beginner, 实战]
difficulty: beginner
platform: host
cpp_standard: [23]
translation:
  source: documents/vol8-domains/operating-system/cppos/ch13-isolation/index.md
  source_hash: c2f3e43fa0619064c522161644a1cb927c20f87e8bb246725c1983d89cdf2275
  translated_at: '2026-12-29T06:25:42+00:00'
  engine: anthropic
  token_count: 660
---

# Station 13: What Happens to the Other Programs When One Goes Wrong

We [wrote a shell at Station 12](../ch12-shell/index.md). Once one command finishes, you can type the next. Remember where the shell waits for that program to return? If the program gets halfway through `Main` and tries to read an address it has no permission to read, will we still get a result back from `Wait`?

```text
cppos> fault
fault: pid 3 cause 13 address 0
exit 141
cppos> hello
hello from user
```

Here are the `fault` and `hello` we asked you to try in the [project guide](../index.md). I took these lines from [the serial log in the fourth article](./04-status.md), leaving out the two runs of `fault` with arguments in between. We hadn't added this self-test to the project at Station 12. The first time I added it, the emulator shut down before I could even type `hello` next. We still have to change a few lines in the kernel that handle a faulting process.

<ChapterNav variant="sub">
  <ChapterLink href="01-private-pages">One Global Variable, Two Processes: What Each One Reads</ChapterLink>
  <ChapterLink href="02-fault">Trying fault on Address Zero, Kernel Memory, and a Code Page</ChapterLink>
  <ChapterLink href="03-report">Who Accessed Which Address? Getting the Kernel to Report the Cause</ChapterLink>
  <ChapterLink href="04-status">Terminating the Faulting Process: Where the Shell Gets 141</ChapterLink>
  <ChapterLink href="05-prompt">After fault Exits, Is This Still the Same Shell</ChapterLink>
  <ChapterLink href="06-check">Spawning Children in a Row with check, Then Reading and Writing Just Past the Limit</ChapterLink>
  <ChapterLink href="07-exit">Why exit Brings Back the Prompt One Time and Shuts Down the Next</ChapterLink>
</ChapterNav>

## Starting with an Address Both Processes Can Write To

Go back to Linux. We'll keep working on the code in `~/cppos-lab/mine`, this time with `build-13` as our build directory. If we [run the same program twice](./01-private-pages.md) and both processes write a number to the same address, do you think the second write will overwrite the first? Once we [have fault try out the page table permissions](./02-fault.md), you'll see that a process can't even change its own code.

Once you've seen the kernel report an error and shut down, we'll [print the cause and address the processor recorded](./03-report.md). When we [have the kernel terminate the ordinary user process that faulted](./04-status.md), the shell will get its child's exit code. But how can you tell whether the shell you get back is the original one? Let's [check its process ID with ps](./05-prompt.md).

## Who Handles the Last exit

We'll also [use check to test the limits of the process table and buffers](./06-check.md). The first time I ran `check`, it created five children in one go. How come it could only create four once I [started another shell inside the shell](./07-exit.md)? After we exit first the inner shell and then the outer one, let's go back to [the question about hello we left open in the project guide](../index.md).

You can open `~/cppos-lab/source/code/volumn_codes/vol8-labs/cppos/ch13-isolation/` and use it as a reference as you edit your own project. We'll keep using the tools from [Station 1](../ch01-boot/index.md) and the same bare-metal C++23 headers.

If you type a few extra commands, your process IDs will differ from mine. So whenever we want to compare IDs, we'll start at the very first `cppos>` after boot.
