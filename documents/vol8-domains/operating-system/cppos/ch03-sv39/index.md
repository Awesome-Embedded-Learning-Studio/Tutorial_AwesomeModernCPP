---
title: "第 3 站：给内核装上虚拟内存"
description: "从上一站的 256 页里借出两棵 Sv39 页表，给同一个虚拟地址不同的内容和权限，用软件查表验证后把借的页全还回去。"
chapter: 3
order: 0
sidebar_order: 3
tags: [host, cpp-modern, beginner, 实战]
difficulty: beginner
platform: host
cpp_standard: [23]
---

# 第 3 站：给内核装上虚拟内存

笔者往 `0x10000` 写了 `Sv39 ok`，您从 `0x10000` 读一个字节，怎么连个 `S` 也没读到？可笔者自己又能把整句话读回来。咱们明明给了同一个地址呀。

[上一站咱们给内核准备了 256 页](../ch02-frames/index.md)。现在请您在终端里打开 `~/cppos-lab/mine`，沿用上回能打印 `free pages: 256` 的工程。咱们拿其中几页放两份表。您查一份，笔者查另一份，看看各自从 `0x10000` 找到了哪一页。

<ChapterNav variant="sub">
  <ChapterLink href="01-page-number">虚拟地址怎么变成物理地址，拿 Sv39 手算一次页号</ChapterLink>
  <ChapterLink href="02-kernel-tree">给内核建一棵页表，恒等映射原样写进去</ChapterLink>
  <ChapterLink href="03-map">用 map 映射一页内存，缺了分支怎么办？</ChapterLink>
  <ChapterLink href="04-copy">用软件查表写 read 和 write，跨页的请求按页逐段搬</ChapterLink>
  <ChapterLink href="05-two-spaces">同一个虚拟地址，两棵树各自读写，权限也各自检查</ChapterLink>
  <ChapterLink href="06-release">销毁一棵页表，用户页按层归还，恒等映射的内存不释放</ChapterLink>
  <ChapterLink href="07-software-walk">在内核里用 C++23 查页表</ChapterLink>
</ChapterNav>

## 从一个地址找到一页内存

- [虚拟地址怎么变成物理地址，拿 Sv39 手算一次页号](./01-page-number.md)。请您把 `0x1fffff` 加一，看哪一级的下标进了位。
- [给内核建一棵页表，恒等映射原样写进去](./02-kernel-tree.md)。咱们只借两页，就能把内核的代码和数据各放进一段 2 MiB 的映射里。
- [用 `map` 映射一页内存，缺了分支怎么办？](./03-map.md) 您故意少给一页，咱们检查失败后根表里有没有留下用不了的分支。

## 写到页尾，下一页还让写吗

- [用软件查表写 `read` 和 `write`，跨页的请求按页逐段搬](./04-copy.md)。咱们在第一页末尾放一个 `Q`，检查第二页拒绝写入时这个 `Q` 还在不在。
- [同一个虚拟地址，两棵树各自读写，权限也各自检查](./05-two-spaces.md)。您可以在页面上切换两棵树，再让 Linux 测试读出内存里的字节。
- [销毁一棵页表，用户页按层归还，恒等映射的内存不释放](./06-release.md)。请您把一棵树交给另一个已经有根的对象，看看原来的根和下面的表去哪儿了。
- [在内核里用 C++23 查页表](./07-software-walk.md)。咱们回到 RV64，查出哪几条指令拒绝了写入，再看两棵树销毁后还有多少空页。

您在页面上试的是 Linux 测试 `test/space.cpp` 里 `0x200000` 附近的映射。等咱们在内核里重新建表，才用得上开头的 `0x10000`。两边的测试咱们都放在 `build-03` 里。

那要是咱们往 `0x10000` 放两条指令，处理器自己会查表去取吗？等您写到[第一次进入用户态](../ch04-user-trap/index.md)，咱们再把根表的位置告诉处理器。
