---
title: "Station 6: Letting Programs Ask the Kernel for Help"
description: "We give user programs a Print function, have the kernel check the address and print on their behalf, then return the number of bytes written to the user program."
chapter: 6
order: 0
sidebar_order: 6
tags: [host, cpp-modern, beginner, 实战]
difficulty: beginner
platform: host
cpp_standard: [23]
translation:
  source: documents/vol8-domains/operating-system/cppos/ch06-syscalls/index.md
  source_hash: b36200309e8ad2d6eae1b74cd0f86ab03c328556a15899281b68e31c09ea93d4
  translated_at: '2026-12-29T06:23:52+00:00'
  engine: anthropic
  token_count: 453
---

# Station 6: Letting Programs Ask the Kernel for Help

At [Station 5](../ch05-elf/index.md) we got the user program to calculate 42. Ask it to print the number itself and it's a little embarrassing when you open `user/runtime/runtime.hpp`. Apart from the `Main` we have to write ourselves, all we gave it was `Exit`. The kernel wrote the `ELF entry: 42` you saw last time.

Let's add a `Print`. Take an extra look at the `return 0` after this line of code. Only when we can get the program to reach that line will we be done with output.

```cpp
int Main([[maybe_unused]] const char* args) {
    Print("hello from user\n");
    return 0;
}
```

We'll keep editing `~/cppos-lab/mine` in Bash, starting with the C++23 project that passed `check` at Station 5. This time we'll put the build output in `build-06`.

<ChapterNav variant="sub">
  <ChapterLink href="01-call-numbers">Sharing System Call Numbers Between the Kernel and User Programs</ChapterLink>
  <ChapterLink href="02-user-address">How the Kernel Checks Whether It Can Read a User Address</ChapterLink>
  <ChapterLink href="03-write">Limiting Each Write to 512 Bytes</ChapterLink>
  <ChapterLink href="04-resume">Returning from a System Call at the Instruction After ecall</ChapterLink>
  <ChapterLink href="05-hello">Getting hello to Print “hello from user” on Its Own</ChapterLink>
</ChapterNav>

1. [Sharing System Call Numbers Between the Kernel and User Programs](./01-call-numbers.md). We'll meet another call numbered 1 that prints a character instead.
2. [How the Kernel Checks Whether It Can Read a User Address](./02-user-address.md). Try reading two bytes starting at the end of a page.
3. [Limiting Each Write to 512 Bytes](./03-write.md). We'll write separate output functions in the user program and the kernel.
4. [Returning from a System Call at the Instruction After ecall](./04-resume.md). We'll change the kernel that waits for just one exit so it can send a number back to the user program.
5. [Getting hello to Print “hello from user” on Its Own](./05-hello.md). You can also try giving the same 513 bytes to `Write` and to `Print` to see the difference.

At [Station 7](../ch07-processes/index.md) we'll start the same `worker` twice. As the two processes take turns calling `Print`, the names they print will tell you which one the kernel has given the processor to this time.
