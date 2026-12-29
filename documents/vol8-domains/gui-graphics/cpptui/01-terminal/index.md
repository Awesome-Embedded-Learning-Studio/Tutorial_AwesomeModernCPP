---
title: "1. 终端、光标与第一行状态"
description: "从逻辑分析仪左上角的一行字写起，追到终端收到的字节，再把标题和读数排到自己选的位置。"
sidebar_order: 1
platform: host
tags: [host, cpp-modern, beginner, 实战]
---

# 1. 终端、光标与第一行状态

您在 [CppTUI 首页](../index.md)看到的逻辑分析仪，关掉一路波形，左上角的 `通道  4/4` 就变成了 `通道  3/4`。笔者想请您留意一下，原来那个 `4` 哪儿去了？平时在终端里多打印一行字，上一行可还在呀。

<ChapterNav variant="sub">
  <ChapterLink num="01" href="01-why-ui">咱们明明在写终端程序，怎么还谈起 GUI 来了？</ChapterLink>
  <ChapterLink num="02" href="02-first-line">从空文件夹写出一行通道状态</ChapterLink>
  <ChapterLink num="03" href="03-shell-terminal">敲下回车后，谁在运行程序，谁在显示文字？</ChapterLink>
  <ChapterLink num="04" href="04-carriage-return">用回车原地改数字，末尾怎么多了两个字符？</ChapterLink>
  <ChapterLink num="05" href="05-cursor-position">把光标移到第三行第五列</ChapterLink>
  <ChapterLink num="06" href="06-monochrome">不用颜色，怎么让标题和读数一眼分开？</ChapterLink>
  <ChapterLink num="07" href="07-test-status">给状态行写一个会失败的测试</ChapterLink>
</ChapterNav>

## 等等，您打算把这行字写到哪儿？

[聊过 GUI 和终端界面有什么相通之处](./01-why-ui.md)，咱们就把逻辑分析仪放到一边，在 `~/my-tui` 里[只写左上角那一行](./02-first-line.md)。您手头有能编译 C++23 的 Linux 环境就可以跟着动手了，工具都列在[实验环境](../index.md#实验环境)里。

同一个程序，给命令末尾添上 `| od -An -tx1`，汉字就不见了。等您看过[这行字是怎么到达终端的](./03-shell-terminal.md)，咱们再往里面加一个[回车](./04-carriage-return.md)，试着把原先的数字盖掉。碰上新数字比旧数字短的情况，您就知道笔者为什么还要去翻几十年前的终端手册了。

能把字写到[第三行第五列](./05-cursor-position.md)以后，笔者倒想请您关心一下，为什么偏偏要写在那儿？咱们在[方格纸上给通道排个版](./06-monochrome.md)，再[请 CTest 帮忙检查程序报出的读数](./07-test-status.md)。有意思的是，哪怕测试通过了，您把 `SCK` 换成中文，右边的勾选框也可能歪掉。这个问题咱们带到[字节、字素与中文排版](../02-text/index.md)里接着查。
