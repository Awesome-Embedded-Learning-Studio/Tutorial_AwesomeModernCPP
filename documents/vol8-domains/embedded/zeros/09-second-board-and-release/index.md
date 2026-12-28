---
title: "第二块板与出门:QEMU、tickless、v0.1.0"
description: "把 ZerOS 移植到 QEMU 的 MPS2-AN385，测量栈水位和空闲时的中断次数，再从 v0.1.0 构建心跳与点灯示例。"
chapter: 9
order: 0
tags:
  - stm32f1
  - intermediate
  - 嵌入式
  - 工具链
difficulty: intermediate
platform: stm32f1
cpp_standard: [23]
---

# 第二块板与出门:QEMU、tickless、v0.1.0

> 咱们写完一篇发一篇,本章四篇全部上线了,整条手搓线到这儿也走完了。

## 概述

换一块板，内核要改多少？咱们把心跳程序移到 QEMU 模拟的 MPS2-AN385 上，再用栈水位看任务用过多少栈，打开 tickless 看空闲时少了多少次中断。

到了 `v0.1.0`，咱们重新跑桌面测试，对照 Renode 和 QEMU 的串口输出。您没有开发板也能编译点灯固件，想看 LED 闪起来才需要烧录。

## 实验环境

复验发布版时，咱们在 Linux 上用 GCC 16.2.1 跑桌面测试，用 `arm-none-eabi-g++` 16.2.0 编译 C++23 固件。两个仿真器分别是 Renode 1.17.1 和 QEMU 11.1.4。

## 站内文章

<ChapterNav variant="sub">
  <ChapterLink href="01-qemu-mps2-second-board">QEMU 里的同款心跳:第二块板零改,兑现薄 port</ChapterLink>
  <ChapterLink href="02-stack-watermark">把栈刷满魔法数:金丝雀升级成水印,栈深按证据定</ChapterLink>
  <ChapterLink href="03-tickless-idle">睡着就调慢心跳:tickless、读清竞态与 24 位分期续杯</ChapterLink>
  <ChapterLink href="04-release-v010">发布 ZerOS v0.1.0：从桌面测试到开发板点灯</ChapterLink>
</ChapterNav>

咱们从超级循环一路走到了 v0.1.0,手搓线到这儿就齐了。您跟着复现出来的每一行代码,和参考答案是同一棵树上的果实。再往深处走的时候,内核就在您自己的手里了。
