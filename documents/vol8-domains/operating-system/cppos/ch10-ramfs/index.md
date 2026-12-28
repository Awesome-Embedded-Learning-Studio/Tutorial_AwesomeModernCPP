---
title: "第 10 站：给程序安个家"
description: "在内存里登记用户程序，让父进程按名字启动 ls、ps 和 mem，查看目录、进程状态和页池余量。"
chapter: 10
order: 0
sidebar_order: 10
tags: [host, cpp-modern, beginner, 实战]
difficulty: beginner
platform: host
cpp_standard: [23]
---

# 第 10 站：给程序安个家

咱们在[第九站让定时器打断了 busy](../ch09-preempt/index.md)，您在 `busy` 的两行输出中间看到了 `mark: running`。您还记得是谁在等它俩退出吗？`busy` 和 `mark` 都是 `test` 的孩子。等 `test` 收到了两个退出码，它自己也就退出了。

开机时咱们启动的 `parent` 等的就是 `test`。等 `test` 退出了，笔者又让 `parent` 启动 `ls` 查了查目录。您在头一行找找，怎么 `busy` 和 `mark` 都还在呢？

```text
busy hello ls mark mem parent ps test worker
pid state name
1 waiting parent
8 running ps
free pages: 236
```

上面几行是咱们让 `parent` 依次启动 `ls`、`ps` 和 `mem` 得到的。您暂时还不用对着模拟器敲命令，咱们到了第十二站才会写能接收键盘输入的 Shell。现在您要换个程序运行，咱们得去改 `user/diagnostics/parent.cpp`。

<ChapterNav variant="sub">
  <ChapterLink href="01-directory">已经能按名字启动程序了，咱们还要目录做什么？</ChapterLink>
  <ChapterLink href="02-mount">用 mount 把编好的程序一个个挂进目录</ChapterLink>
  <ChapterLink href="03-spawn">启动进程时，内核改去目录里找程序</ChapterLink>
  <ChapterLink href="04-ls">父进程启动 ls，程序名按什么顺序排？</ChapterLink>
  <ChapterLink href="05-ps">父进程启动 ps，怎么把自己打印成了 waiting？</ChapterLink>
  <ChapterLink href="06-mem">父进程启动 mem，页池里怎么少了二十页？</ChapterLink>
</ChapterNav>

## 从一个名字找到一份程序

既然上回咱们已经能用 `Spawn("hello")` 叫起一个程序了，[为什么还要另外开一个目录](./01-directory.md)？请您跟笔者一起给两份程序起同一个名字，看看旧的查找函数到底能找到谁。接着咱们[用 mount 把程序挂进目录](./02-mount.md)，试试在目录已经存满的时候多登记一项，原来的程序还在不在。

等咱们[改好启动进程时查名字的地方](./03-spawn.md)，笔者想给 `hello` 起个别名 `hi`。咱们连 `hi.elf` 都没编译过，您猜父进程调用 `Spawn("hi")` 能不能把它启动起来？

## 父进程挨个把孩子叫起来

咱们[让 ls 把名字念出来](./04-ls.md)。等您[用 ps 查看进程表](./05-ps.md)的时候，里面还找得到 `ls` 吗？您不妨把父进程的 `Wait` 往后挪一点，看看 `ps` 打印出来的状态有什么不同。

咱们还要[请 mem 数一数还剩多少页](./06-mem.md)。等它退出了，您让父进程亲自数一回。光是为了查个页数，咱们多用了多少页？至于您编出来的程序段有多大，咱们用 `llvm-readelf` 查您手上的 ELF。

请您在 Linux 终端里接着改 `~/cppos-lab/mine`，沿用前面装好的 LLVM 工具和裸机头文件。咱们用 `build-10` 构建，额外的实验放进 `~/cppos-lab/lab/`。

要是您想对照参考工程，咱们到下面这个目录里找：

```text
~/cppos-lab/source/code/volumn_codes/vol8-labs/cppos/ch10-ramfs/
```

目录里这几份程序的内容，咱们在启动以前就准备好了。可要是程序已经跑起来了，您才想给它存一段话呢？咱们在[第十一站读写自己的文件](../ch11-files/index.md)时接着改这个目录。
