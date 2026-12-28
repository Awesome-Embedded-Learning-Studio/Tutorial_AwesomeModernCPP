---
title: "第 5 站：装载一个真正的程序"
description: "把用户程序单独链接成 ELF，从原始字节读出入口和装载地址，给程序准备好页表和栈，再看它怎么算出 42。"
chapter: 5
order: 0
sidebar_order: 5
tags: [host, cpp-modern, beginner, 实战]
difficulty: beginner
platform: host
cpp_standard: [23]
---

# 第 5 站：装载一个真正的程序

咱们在[第四站第一次进入用户态](../ch04-user-trap/index.md)，手写了两条指令，第一条就把 42 放到了寄存器里。您再翻翻这回要写的 `user/diagnostics/probe.cpp`，咱们连 42 都没写呀。可笔者启动了内核，串口明明打出了这么几行字：

```text
ELF: .data + .bss + stack argument verified
ELF entry: 42
user image released
```

咱们把 40 写进了一个全局变量，等程序启动的时候，咱们再让内核把字符 `2` 传过去。您在终端里敲一条带参数的命令，程序一开始运行就能读到您敲的字。现在换咱们写操作系统了，这几个字该往哪儿放呢？

<ChapterNav variant="sub">
  <ChapterLink href="01-two-images">用户程序和内核分开编译，各自连成 ELF</ChapterLink>
  <ChapterLink href="02-file-header">打开 ELF 文件，从文件头读起</ChapterLink>
  <ChapterLink href="03-program-headers">程序头表说清每一段装到哪个虚拟地址</ChapterLink>
  <ChapterLink href="04-validate">装载 ELF 前，怎么检查文件头、程序头和各段的范围？</ChapterLink>
  <ChapterLink href="05-map-segments">按段填好物理页，再建立用户映射</ChapterLink>
  <ChapterLink href="06-stack-argument">用户栈上摆好参数，程序从 a0 拿到它</ChapterLink>
  <ChapterLink href="07-exit">第一个真正的用户程序跑完，退出值 42 交还内核</ChapterLink>
</ChapterNav>

## 从文件里的 40 找到内存里的 40

请您在终端里接着写 `~/cppos-lab/mine`，保留第四站的成果。咱们用 `build-05` 构建，您做独立实验时再去 `~/cppos-lab/lab/`。跟着第二站取过代码的话，您可以在 `~/cppos-lab/source/code/volumn_codes/vol8-labs/cppos/ch05-elf/` 找到参考工程。

咱们[把用户程序和内核各自链接成 ELF](./01-two-images.md)，暂时让内核报一下收到的文件有多大。等您[从头读出文件的前 64 个字节](./02-file-header.md)，就知道到哪儿找程序头表了。笔者想请您[对照着程序头表找一找数据段](./03-program-headers.md)，看看咱们写进去的 40 在文件里偏移了多少字节，程序运行时又该到哪个地址去读它。

咱们再[拿截短了的文件试试装载前的检查](./04-validate.md)。等内核知道该取哪些字节了，咱们就能[把各段分别装进用户页](./05-map-segments.md)。要是您再往代码页里写一个字节，内核还让您写吗？

咱们还欠程序一个 `2` 呢。等咱们[把参数写到用户栈上](./06-stack-argument.md)，就可以[从用户程序的入口跑到退出](./07-exit.md)了。您看开头那几行字，究竟是谁打印的？到了[第六站写系统调用](../ch06-syscalls/index.md)，咱们再让用户程序自己提出打印的要求。

笔者记录文件大小和指令地址时，用的是[第一站列出的 Arch Linux 工具](../ch01-boot/index.md)。遇到数字不同的地方，咱们得查您自己链接出来的 ELF。
