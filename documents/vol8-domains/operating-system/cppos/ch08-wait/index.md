---
title: "第 8 站：等待一个程序结束"
description: "让 parent 启动 worker 和 hello，分别赶在子进程退出之前和之后等待，看看退出码能收几回。"
chapter: 8
order: 0
sidebar_order: 8
tags: [host, cpp-modern, beginner, 实战]
difficulty: beginner
platform: host
cpp_standard: [23]
---

# 第 8 站：等待一个程序结束

咱们在[上一站](../ch07-processes/index.md)写的 `worker`，临走前还特地检查了一遍进程编号。您还记得咱们在检查失败的时候写的 `return 1` 吗？谁会看到这个 `1` 呢？

您翻到 `Kernel::system_call` 里处理 `kExit` 的地方，就能找到咱们留的那句 `worker failed`。可要是咱们想让另一个程序根据这个结果决定要不要重试，总不能每回都把内核停下来呀。

笔者想请您把 `worker` 正常跑完时的返回值改成 `37`。咱们让一个叫 `parent` 的程序[用 Spawn 启动子进程](./01-spawn.md)。内核怎么知道该把 `37` 交给谁？咱们还得[把父进程的编号记进进程表](./02-parent.md)。

<ChapterNav variant="sub">
  <ChapterLink href="01-spawn">用 Spawn 启动一个子进程</ChapterLink>
  <ChapterLink href="02-parent">在进程表里记下谁启动了谁</ChapterLink>
  <ChapterLink href="03-wait">父进程已经在等了，谁把 37 交回来？</ChapterLink>
  <ChapterLink href="04-zombie">子进程已经退出了，僵尸进程还留着什么？</ChapterLink>
  <ChapterLink href="05-reap">同一个退出码，咱们能收几回？</ChapterLink>
</ChapterNav>

## 子进程都退出了，咱们还能等到它吗？

咱们刚启动 `worker` 就[调用 Wait 等它退出](./03-wait.md)。可要是等到 `worker` 跑完了才来问，上一站写的回收代码早就把进程表里的位置让出来了。咱们换成只打印一行字就退出的 `hello`，等它跑完了再来问，看看[僵尸进程还留着什么](./04-zombie.md)。

请您把演示停在“运行 worker”，看看父进程是不是已经在等了（`waiting`）。咱们再按一次“下一步”，`worker` 退出了，父进程回到了就绪状态（`ready`），子进程的位置也空出来了（`free`）。

等您勾选了“改看 hello 比 Wait 更早退出”，咱们就停在“运行 hello”。这回父进程已经是 `ready` 了。等 `hello` 退出了，父进程的状态没变，您再看看子进程的位置，怎么还留着个 `zombie` 呢？等咱们写到了 `finish`，不妨回来看看哪一行改了哪个进程。

<CpposTaskWalk scene="wait" />

笔者还想请您[拿同一个编号再等一回](./05-reap.md)。哪怕原来那个位置已经安排给了新进程，咱们也得让这次等待立即返回 `-1`。等两份内核都通过了测试，咱们再去[下一站给处理器定个闹钟](../ch09-preempt/index.md)，试试用户程序不肯让出处理器怎么办。

## 从哪里接着写？

咱们在 Linux 里接着改 `~/cppos-lab/mine`，请您把编译结果放在 `build-08`。

您可以到下面的目录里找本站的参考代码：

```text
~/cppos-lab/source/code/volumn_codes/vol8-labs/cppos/ch08-wait/
```

要是您想看看进程表里多了哪几项，不妨跟旁边的 `ch07-processes/` 对照。

咱们仍用[首页清单里的工具](../index.md#动手之前要备好的工具)和[第二站准备的头文件](../ch02-frames/01-headers.md)编译 C++23。
