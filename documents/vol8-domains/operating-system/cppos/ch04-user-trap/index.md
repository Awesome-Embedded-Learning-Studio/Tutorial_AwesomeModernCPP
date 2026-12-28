---
title: "第 4 站：第一次进入用户态"
description: "让 RV64 处理器用上 Sv39 页表，执行两条用户指令，再把 42 交还给 C++ 内核。"
chapter: 4
order: 0
sidebar_order: 4
tags: [host, cpp-modern, beginner, 实战]
difficulty: beginner
platform: host
cpp_standard: [23]
---

# 第 4 站：第一次进入用户态

咱们在[第 3 站](../ch03-sv39/index.md)给两棵页表填过同一个 `0x10000`，还用自己写的 C++ 函数查过表。现在笔者想让处理器自己去这个地址取一条指令。可上回咱们给用户的页，有哪一页是允许执行的呢？

请您打开两个终端，咱们接着改 `~/cppos-lab/mine` 里的 C++23 工程。等您用 `build-04` 构建好内核，就在原来的窗口里启动 QEMU。咱们到另一个窗口里用 GDB，一条一条看处理器执行的指令。

<ChapterNav variant="sub">
  <ChapterLink href="01-privilege">从 Supervisor 态到用户态，处理器怎么走过去？</ChapterLink>
  <ChapterLink href="02-probe">用户的第一段程序只有两条指令</ChapterLink>
  <ChapterLink href="03-context">把寄存器排进上下文结构，0 号位置放内核栈指针</ChapterLink>
  <ChapterLink href="04-satp">写好 satp，页表从这一刻开始管地址翻译</ChapterLink>
  <ChapterLink href="05-sret">用户栈在 sret 之前就装好，sret 把处理器送进用户态</ChapterLink>
  <ChapterLink href="06-ecall">ecall 之后，内核怎么把 a0 里的 42 保存下来？</ChapterLink>
</ChapterNav>

写到 `satp` 和 `sret` 的时候，您会在两次开机后各看到一个 `!`。头一回是咱们自己跳过去打印的，第二回却是用户程序已经回来了。您能在 GDB 里分清这两回吗？

等咱们写完了 `ecall` 回来以后的代码，您再运行 `check`，对照一下两份内核的串口记录。咱们要找的是末尾的两行字：

```text
U-mode ecall: 42
back in supervisor mode
```

这时候咱们还得把两条用户指令写在内核里。要是您想用 C++ 写个长一点的程序，咱们就得[给它单独编一份可执行文件](../ch05-elf/index.md)了。
