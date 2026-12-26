---
title: "手搓 ZerOS:从裸机到 RTOS"
description: "手搓一个真实存在的 C++23 裸机 RTOS,从空仓库一路做到 v0.1.0 发布"
platform: stm32f1
tags:
  - stm32f1
  - advanced
  - 嵌入式
  - cpp-modern
difficulty: advanced
cpp_standard: [23]
---

# 手搓 ZerOS:从裸机到 RTOS

之前的 F103 教程走下来,您已经能在 libestdx 之上把裸机应用写得很顺手,`third_party` 里还挂着一个 ZerOS 当现成的依赖用。咱们要做的,就是把它的内部亲手实现一遍。ZerOS 是一个 C++23 的裸机 RTOS,它把堆、RTTI、异常与 C ABI 都关在了门外。真正的开发板,就是您手边的 Blue Pill(STM32F103C8T6)。

咱们跟着 ZerOS 的源码写内核。桌面单测可以检查位图和队列，想看固件跑起来，您可以在 Renode 里看 Blue Pill 的串口输出，也可以用 QEMU 跑另一款开发板的模型 `mps2-an385`。

从工程搭建开始，咱们写好内存池和时钟，再让调度器切换任务。等任务能跑起来了，您会用到信号量、互斥锁、队列、定时器和事件组。后两站咱们测切换时间，移植到第二个平台，最后从 `v0.1.0` 重新构建示例。

## 跟读姿势

```shell
git clone https://github.com/Awesome-Embedded-Learning-Studio/ZerOS.git
cd ZerOS
git submodule update --init
```

跟写时，您可以把自己的工程和参考仓库分开放。比如[内存池的裸机实验](01-heapless-memory/05-pool-on-blue-pill.md)用的是早期的心跳程序，[发布篇](09-second-board-and-release/04-release-v010.md)用的是 `v0.1.0`，两处的构建目标不同。要复测芯片上的切换时间或观察板载 LED，您还需要 Blue Pill、ST-Link 和 OpenOCD。

您跟过前面 F103 教程的起步篇,进咱们的手搓线就会最顺,工具链、Renode、交叉构建都是您的旧识,相关的文章只讲 ZerOS 的不同处。没跟过的也能进,把起步篇当成随用随查的参考。

## 站点导航

<ChapterNav>
  <ChapterLink num="0" href="00-why-rtos/">为什么是 RTOS:从超级循环到 ZerOS</ChapterLink>
  <ChapterLink num="1" href="01-heapless-memory/">没有堆的世界：用位图管理定长块池</ChapterLink>
  <ChapterLink num="2" href="02-time-kernel/">给内核一秒钟:时间与临界区</ChapterLink>
  <ChapterLink num="3" href="03-first-scheduler/">CPU 归谁:从就绪位图到中断唤醒</ChapterLink>
  <ChapterLink num="4" href="04-sync-and-inheritance/">正确的等待:计数信号量与优先级继承</ChapterLink>
  <ChapterLink num="5" href="05-context-economics/">谁的上下文:遗言、底半与定时器</ChapterLink>
  <ChapterLink num="6" href="06-fairness-and-closure/">公平与收束:时间片、事件组与直接通知</ChapterLink>
  <ChapterLink num="7" href="07-api-and-ci/">收口与门禁:demo 注册中心与 CI</ChapterLink>
  <ChapterLink num="8" href="08-performance-on-silicon/">真硅秒表:切换到底多贵</ChapterLink>
  <ChapterLink num="9" href="09-second-board-and-release/">第二块板与出门:QEMU、tickless、v0.1.0</ChapterLink>
</ChapterNav>

十个站点全部上线了,咱们从超级循环一路写到了挂牌出门,您可以从头跟起,也可以挑自己感兴趣的站看起来。
