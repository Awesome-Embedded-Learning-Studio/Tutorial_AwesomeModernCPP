---
title: "挂牌 v0.1.0:README 即大门,四个考场挨个走到"
description: "整条手搓线的收官 v0.1.0:13 行的 for fun! 草稿换成了完整的中文 README,为什么、有什么、快速上手、示例表一段不缺,README.en.md 与五枚徽章把门面立了起来,MIT 与 Apache-2.0 在许可段划清了边界,公开前的内部路径清洗也落了地;四个考场挨个走到,host 的 15 个测试全过,Renode 与 QEMU 的心跳都到了场,开发板的点灯目标也交代清楚"
chapter: 9
order: 4
tags:
  - stm32f1
  - intermediate
  - 嵌入式
  - 工具链
difficulty: intermediate
platform: stm32f1
cpp_standard: [23]
reading_time_minutes: 20
prerequisites:
  - "睡着就调慢心跳:tickless、读清竞态与 24 位分期续杯"
related:
  - "跑五秒,说出你的台词:CI 冒烟、include 防火墙与体积闸门"
current_status:
  title: v0.1.0 挂牌出门
  detail: ZerOS的篇章正在打磨ing
  variant: polishing
  icon: 🎉
---

# 挂牌 v0.1.0:README 即大门,四个考场挨个走到

咱们上一站收尾的时候,对照的实验刚跑完,关着宏的两秒里,咱们的数字是两千次的周期中断,开着宏是零次周期加十二次的 one-shot,四次小睡的章一拍不差。内核该有的本事,到那儿就齐了,桌面上的事,咱们还剩一件没办,它从调度器落地那天起就被咱们念叨着:咱们要把仓库公开出去。这一步不动 `include/ZerOS/` 与 `src/` 底下的任何一行内核代码,专心做 v0.1.0 发布前的门面工程与全链路终验,给整条手搓线收尾。

门面的工程,咱们从旧 README 的样子说起。公开前的 `README.md` 只有 13 行:

````markdown
# ZerOS: A toy C++23 written OS

for fun!

 ```shell
# configure (cross toolchain, once)
cmake -B build -DCMAKE_TOOLCHAIN_FILE=cmake/arch/arm-none-eabi.cmake

# build & run in Renode
cmake --build build --target renode-bluepill
 ```
````

是的！咱们的ZerOS构建，一直就是如此的简单！

## 尾声:从超级循环到 v0.1.0

收官的仪式走完了,咱们把整条线回头数一遍。

起点是一个空架子加一个超级循环:工程搭建站把 bootstrap 的冒烟跑了起来,串口打出了第一行 “Hello! ZerOS”,那时的它连任务的概念都没有,main 里打印完了就剩一句空转。接着的内存一站,咱们按位图、池、守卫三个主题讲了四篇,无堆的底线就是那时候立下的。时钟的一站把 SysTick 收进了内核,一秒钟的定义权从此有了主人。调度器的一站分了四篇,就绪位图选人,PendSV 干的是首切,丢唤醒的竞态与 ThisTask 的故事也在里头,两个任务头一回在咱们眼前交替打印。同步的一站给了咱们信号量与优先级继承的互斥,上下文的一站给了金丝雀、遗言与消息队列,公平的一站给了时间片与事件组,API 的一站把 demo 分成了一幕一房,CI 的一站立起了四道检查,性能的一站上了 72MHz、量了切换延迟,还把负优化诚实地回滚了,双板的一站把同一份内核搬进了 QEMU,又补齐了栈水位与 tickless。

咱们一路走下来,没有绕开任何一个失败的现场:编不过的 concept 替身、丢唤醒的竞态、被吃掉的六个金丝雀词、被撤销的 ramfunc 优化、Renode 认不出的 i2c 类型,全都照实地写进了对应的文章。每一层都是咱们看着它从一行代码长起来的,换板的零改、水位的报表、两千次对十二次,全部的数字都是实测跑出来的。

终点的站台上停着的,就是 v0.1.0 这棵树。拿到仓库之后,README 的第一条命令在 host 上替您跑起 15 个测试,第二条在 Renode 里给您打出心跳,第三条进的是 QEMU,第四条等的是一块真正的开发板。整条线从超级循环走到了这里,走成了 12 个 demo、4 个考场与 1 个 v0.1.0 发布的家底。咱们今天就走到这里。
