---
title: "第 1 站：让内核运行起来"
description: "从参考工程的一行串口输出出发，在空目录里写出能启动、打印和关机的 C++ 内核，再给启动汇编做一次清零实验。"
chapter: 1
order: 0
sidebar_order: 1
tags: [host, cpp-modern, beginner, 实战]
difficulty: beginner
platform: host
cpp_standard: [23]
---

# 第 1 站：让内核运行起来

您在[项目导读](../index.md)里看到的 `cppos>`，得等咱们写完命令解释器才有。到时候您敲个 `hello`，内核就会按名字找出要运行的程序。那刚开机的时候，谁负责把咱们写的内核找来运行呢？[操作系统是什么，咱们要做多大](./00-what-is-os.md)先把这个问题的来龙去脉说清楚，再看咱们这十三站要走多远。

<ChapterNav variant="sub">
  <ChapterLink href="00-what-is-os">操作系统是什么，咱们要做多大</ChapterLink>
  <ChapterLink href="01-first-boot">第一次启动 C++ 内核</ChapterLink>
  <ChapterLink href="02-cross-compile">交叉编译，把内核链接到 0x80200000</ChapterLink>
  <ChapterLink href="03-boot-asm">启动汇编：设栈、清零、调进 C++</ChapterLink>
  <ChapterLink href="04-console">从一个小写的 c 开始，给内核写个控制台</ChapterLink>
  <ChapterLink href="05-shutdown">从 C++ 函数返回，为什么关不了机？</ChapterLink>
  <ChapterLink href="06-boot-lab">清零的代码删掉了，测试怎么还通过了？</ChapterLink>
</ChapterNav>

## 先看一眼，再从空目录写起

笔者想请您在[第一次启动 C++ 内核](./01-first-boot.md)的时候，留意一下终端里滚过去的那些字。咱们明明只写了一句 `Print`，怎么上面还有那么多行英文？您打开 Linux 终端就可以跟着做了，工具怎么装写在了[cppos 首页](../index.md#动手之前要备好的工具)。咱们要跑的参考工程在仓库的 `code/volumn_codes/vol8-labs/cppos/ch01-boot/`，动手改的是复制到 `~/cppos-lab/reference` 的副本。

等您看过了内核运行起来的样子，咱们就把参考工程放到一边。在新建的空目录 `~/cppos-lab/mine` 里，咱们从一条跳回原地的指令写起，往后每回都接着上回写好的代码往下添。

您在电脑上写的 C++ 函数，模拟器里的 RISC-V 处理器能看懂吗？咱们[交叉编译一个函数，再把内核链接到 0x80200000](./02-cross-compile.md)，用调试器 GDB 在内核的入口等着它。接下来[设好栈指针，把 `.bss` 清成零，再从汇编里调进 C++](./03-boot-asm.md)，这是每一个用 C++ 写的内核都得自己做的四件事，普通程序由运行库代劳了，内核没有运行库。

咱们调试了这么久，也该让内核自己说句话了。咱们[从一个小写的 c 开始写控制台](./04-console.md)，把咱们第一次启动时看到的 `cppos: supervisor online` 打印出来。可字都打完了，[从 C++ 函数返回怎么还关不了机](./05-shutdown.md)？等咱们解决了关机的问题，连每回启动以后检查串口输出的活儿也能交给电脑了。

笔者还给您留了个实验，如果[把清零的代码删掉](./06-boot-lab.md)，刚写好的测试能发现吗？咱们在 `~/cppos-lab/lab/bss` 里单独做这个实验，留着 `mine` 里的工程，到了[下一站管理物理内存](../ch02-frames/index.md)的时候还要接着用。

