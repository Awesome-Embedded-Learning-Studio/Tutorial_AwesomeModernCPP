---
title: "第 9 站：别让一个程序霸占处理器"
description: "让 busy 连算一亿轮，用 Supervisor 态定时器中断给 mark 一次运行的机会，再回到原来的指令继续算。"
chapter: 9
order: 0
sidebar_order: 9
tags: [host, cpp-modern, beginner, 实战]
difficulty: beginner
platform: host
cpp_standard: [23]
---

# 第 9 站：别让一个程序霸占处理器

咱们在[上一站等子进程退出](../ch08-wait/index.md)的时候，`worker` 还特地调了一次 `Yield`。现在笔者想换个子进程，让它在两次打印之间老老实实地算一亿轮。另一个子进程的活儿就少多了，往串口上写一行字就算做完了。您猜它得等到什么时候？

咱们[把两个子进程都启动起来](./01-busy.md)，让它们在第八站的内核上跑一跑。您要是愿意改那个循环，往里面添一句 `Yield()` 就能改变打印的次序。可咱们总不能每拿到一个新程序，都去问作者要一份源码来改吧？

笔者打算[请 OpenSBI 记下十毫秒以后的时刻](./02-deadline.md)。等时间到了，哪怕用户程序的循环还没跑完，咱们也能[从中断入口回到内核](./03-interrupt.md)。这时您可别急着沿用系统调用那句加四，咱们要拿刚才的循环试一试，您猜该从哪条指令接着跑？

等您在串口上看到了 `mark: running`，咱们再[对照开关定时抢占时的两份输出](./04-round-robin.md)。您还可以在内核里多打印一个地址，看看处理器回来的时候循环刚算到了哪儿。

<ChapterNav variant="sub">
  <ChapterLink href="01-busy">一亿轮循环，另一个程序要等多久？</ChapterLink>
  <ChapterLink href="02-deadline">十毫秒以后，怎么让处理器通知内核？</ChapterLink>
  <ChapterLink href="03-interrupt">时间到了，内核正写着串口怎么办？</ChapterLink>
  <ChapterLink href="04-round-robin">这回轮到 mark 了，busy 从哪儿接着算？</ChapterLink>
</ChapterNav>

## 咱们接着改哪个工程？

请您打开 Linux 终端 24.04，回到自己写的 `~/cppos-lab/mine`。这回咱们把编译结果放在 `build-09`，仍用[第一站的工具](../ch01-boot/01-first-boot.md)和[第二站的头文件](../ch02-frames/01-headers.md)编译 C++23。

要是您想对照前后两站改了哪些地方，咱们可以到下面的目录里看看 `ch08-wait` 和 `ch09-preempt`：

```text
~/cppos-lab/source/code/volumn_codes/vol8-labs/cppos/
```

笔者用[第一站列出的 Arch Linux 工具](../ch01-boot/index.md)编译了 `busy`。您那边的指令地址可能不同。哪怕咱们俩编出来的程序一模一样，您猜定时器每回都能打断同一条指令吗？

咱们又往构建脚本里添了好几个程序。到了[下一站给程序安个家](../ch10-ramfs/index.md)，咱们就能在系统里用 `ls` 把这些名字念出来了。
