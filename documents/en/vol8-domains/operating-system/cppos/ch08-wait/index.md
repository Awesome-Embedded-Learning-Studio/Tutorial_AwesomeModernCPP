---
title: "Station 8: Waiting for a Program to Finish"
description: "We have parent start worker and hello, wait before one child exits and after the other does, and see how many times we can collect an exit code."
chapter: 8
order: 0
sidebar_order: 8
tags: [host, cpp-modern, beginner, 实战]
difficulty: beginner
platform: host
cpp_standard: [23]
translation:
  source: documents/vol8-domains/operating-system/cppos/ch08-wait/index.md
  source_hash: bfa0aea10c432a4cc94c12cef6b27a95e4c79e6b82aada4ebd3b737c87f68870
  translated_at: '2026-12-29T06:08:37+00:00'
  engine: anthropic
  token_count: 598
---

# Station 8: Waiting for a Program to Finish

The `worker` we wrote at [the last station](../ch07-processes/index.md) made a point of checking its process ID one more time on the way out. Remember the `return 1` we wrote in case that check failed? Who gets to see that `1`?

Look at the `kExit` case in `Kernel::system_call` and you'll find the `worker failed` we left there. But what if we want another program to use that result to decide whether to try again? We can't stop the kernel every time.

I'd like you to change the value `worker` returns on normal completion to `37`. We'll have a program called `parent` [start a child process with Spawn](./01-spawn.md). How does the kernel know who should get that `37`? We also need to [record the parent's ID in the process table](./02-parent.md).

<ChapterNav variant="sub">
  <ChapterLink href="01-spawn">Starting a Child Process with Spawn</ChapterLink>
  <ChapterLink href="02-parent">Recording Who Started Whom in the Process Table</ChapterLink>
  <ChapterLink href="03-wait">The Parent Is Waiting: Who Hands Back 37</ChapterLink>
  <ChapterLink href="04-zombie">What a Zombie Process Keeps After the Child Exits</ChapterLink>
  <ChapterLink href="05-reap">How Many Times Can We Collect the Same Exit Code</ChapterLink>
</ChapterNav>

## Waiting for a child that's already exited

As soon as we start `worker`, we [call Wait to wait for it to exit](./03-wait.md). But if we only ask once `worker` has finished, the cleanup code we wrote at the last station will have freed its process table slot long ago. Let's switch to `hello`, which prints just one line and exits. We'll ask after it's finished and see [what a zombie process keeps](./04-zombie.md).

Pause the demo at “Run worker” and see whether the parent is already waiting (`waiting`). Press “Next” once more. `worker` exits, the parent becomes ready again (`ready`), and the child's slot is now free (`free`).

Once you've checked “Show hello exiting before Wait instead,” pause at “Run hello.” This time the parent is already `ready`. When `hello` exits, the parent's state doesn't change. Now look at the child's slot. What's a `zombie` still doing there? When we get to writing `finish`, come back and see which line changes which process.

<CpposTaskWalk scene="wait" />

I'd also like you to [wait one more time with the same ID](./05-reap.md). Even if we've already given the original slot to a new process, this wait must return `-1` immediately. Once both kernels pass the tests, we'll [set an alarm for the CPU at the next station](../ch09-preempt/index.md) and see what to do when a user program refuses to give up the CPU.

## Where to pick up the code

We'll keep working in `~/cppos-lab/mine` on Linux. Put the build output in `build-08`.

You'll find the reference code for this station in the following directory:

```text
~/cppos-lab/source/code/volumn_codes/vol8-labs/cppos/ch08-wait/
```

To see what we added to the process table, compare it with `ch07-processes/` next door.

We'll still compile as C++23 with [the tools on the home page checklist](../index.md#动手之前要备好的工具) and [the headers we prepared at Station 2](../ch02-frames/01-headers.md).
