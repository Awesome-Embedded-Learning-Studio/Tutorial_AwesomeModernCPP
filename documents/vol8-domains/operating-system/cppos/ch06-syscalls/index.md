---
title: "第 6 站：让程序请求内核帮忙"
description: "给用户程序写一个 Print，让内核检查地址并代为输出，再把写入的字节数交回用户程序。"
chapter: 6
order: 0
sidebar_order: 6
tags: [host, cpp-modern, beginner, 实战]
difficulty: beginner
platform: host
cpp_standard: [23]
---

# 第 6 站：让程序请求内核帮忙

咱们在[第五站](../ch05-elf/index.md)让用户程序算出了 42。您想让它自己打出这个数，翻开 `user/runtime/runtime.hpp` 就尴尬了，除了自己要写的 `Main`，咱们只给它留了一个 `Exit`。上回您看到的 `ELF entry: 42` 是内核写的。

那咱们给它加个 `Print`。笔者想请您多看一眼这行代码后面的 `return 0`，等咱们能让它执行到这里，才算把输出做完了。

```cpp
int Main([[maybe_unused]] const char* args) {
    Print("hello from user\n");
    return 0;
}
```

咱们接着在 Bash 里改 `~/cppos-lab/mine`，沿用第五站能通过 `check` 的 C++23 工程。这回咱们把编译结果放在 `build-06`。

<ChapterNav variant="sub">
  <ChapterLink href="01-call-numbers">给系统调用编号，内核和程序约好一张号码表</ChapterLink>
  <ChapterLink href="02-user-address">用户递来的地址，内核怎么知道能不能读</ChapterLink>
  <ChapterLink href="03-write">一次 write 最多搬 512 字节</ChapterLink>
  <ChapterLink href="04-resume">系统调用返回，程序从 ecall 的下一条指令接着跑</ChapterLink>
  <ChapterLink href="05-hello">让 hello 自己打出 hello from user</ChapterLink>
</ChapterNav>

1. [给系统调用编号，内核和程序约好一张号码表](./01-call-numbers.md)。咱们还会碰见另一个编号同样是 1 的调用，它却能打印字符。
2. [用户递来的地址，内核怎么知道能不能读](./02-user-address.md)。请您试着从一页的末尾读两个字节。
3. [一次 write 最多搬 512 字节](./03-write.md)。咱们分别写出用户程序和内核里的输出函数。
4. [系统调用返回，程序从 ecall 的下一条指令接着跑](./04-resume.md)。咱们改掉只等一次退出的内核，给用户程序送回一个数。
5. [让 hello 自己打出 hello from user](./05-hello.md)。您还可以试试同样的 513 字节，交给 `Write` 和交给 `Print` 有什么不同。

到了[第七站](../ch07-processes/index.md)，咱们把同一个 `worker` 启动两次。两个进程轮流调用 `Print` 的时候，您能从各自打出的名字看出来，这回内核把处理器交给了谁。
