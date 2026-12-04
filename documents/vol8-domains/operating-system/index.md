---
title: "手搓操作系统"
description: "跟着姊妹仓库 Cinux-Book，用 C++23 从 512 字节的引导扇区一路写到能重新编译自己的 x86-64 操作系统，这一页是导读与前置路线。"
platform: host
tags:
  - cpp-modern
  - host
  - intermediate
---

# 手搓一个最简单的操作系统！

> WIP，我们计划将会使用 C++ 和初级的汇编编写一个最简单的OS作为一个迷你的小练习，当然，不去跟我们的Cinux-Book抢饭吃~

> 状态：导读已就位，跟跑正文在姊妹仓库 Cinux-Book。这一页带您看清它是什么、现在写到哪，也告诉您够不够底子跟、怎么跑起来、从哪一站读起。

## 这里讲的是什么

同卷的系统编程子域讲的是应用层怎么调用操作系统的接口。咱们在那边把 Linux 一侧的 POSIX 讲了一遍，Windows 一侧的 Win32 也讲了一遍，题目是文件、进程、内存映射和终端。POSIX 是 Linux、macOS、BSD 共同遵守的一套标准接口，Win32 是 Windows 自家的一套。

手搓操作系统把视角换到接口的另一头，看操作系统自己是怎么从第一行引导代码一步一步写出来的。您在这边读不到这部分正文，它写在姊妹仓库 Cinux-Book 里。对方旅程首页把分工讲明白了：正文代码里用到的现代 C++ 特性，它讲到哪儿就当场解释到哪儿。您要是想把这门语言学通透，请去 TAMCPP，也就是咱们这个站，两边一个管深学、一个管搓系统，互不重复。这一页做的，就是把您送到 Cinux-Book 里对应的站上。

## Cinux 是什么

Cinux 是一个从零手搓的 x86-64 操作系统，也是一部边写边讲的中文教程，用的语言是 C++23。它从实模式的第一行引导代码写起。MBR 是开机时读到的第一个扇区，一共 512 字节。实模式、保护模式、长模式，对应 CPU 的 16 位、32 位、64 位三种运行方式，咱们跟着 Cinux 按这个顺序一路切换过去。

往后是物理内存、进程与调度、系统调用，然后是 ext2 文件系统、多核、USB、网卡和 TCP/IP，最后是图形桌面。ext2 是一种 Linux 文件系统。到了最后一站，您可以在图形桌面里用 Cinux 自己的 GCC，也就是编译 C 和 C++ 的编译器，把内核重新编译一遍。

代码和正文同步推进。每一站对应一个 tag，tag 是仓库里给某一次提交贴的标签，您可以 checkout 过去，checkout 就是把仓库切到那个标签对应的代码。正文只讲清楚为什么是这样，剩下的交给您在 QEMU 里亲手敲。QEMU 是在您的电脑上模拟出一台 x86 机器的软件，Cinux 就跑在它里面。

## 两个仓库怎么分工

跟读用 [Cinux-Book 仓库](https://github.com/Awesome-Embedded-Learning-Studio/Cinux-Book)，代码和正文放在一起，它有自己的 [Cinux-Book 站点](https://awesome-embedded-learning-studio.github.io/Cinux-Book/)。[Cinux 仓库](https://github.com/Awesome-Embedded-Learning-Studio/Cinux)是往前探的那个，想看最新的内核代码，您去那边。咱们工作室的中心仓库 Awesome-Embedded 的[学习关系页](https://github.com/Awesome-Embedded-Learning-Studio/Awesome-Embedded/blob/main/document/roadmap/index.md)也是这么分的：Cinux 持续探索前沿的系统能力，Cinux-Book 负责挑出其中已经稳定的能力，重放一遍用来教学。两个仓库都是 MIT 许可。

## 现在写到哪了

截至 2026-12-04，README 写的当前状态是主线打到 `r35_gui_fin`，对应图形桌面与自编译，正文连载到网络协议栈与网卡驱动。站上从 00 武器库到 35 桌面亮起，一共 36 站的页面都能打开，咱们写这一页的时候逐个访问核对过。旅程首页写着老版本正在重写。

对方管一站叫一卷，卷名就是站名。从 27 驱动基本框架往后，各站的标题里还标着“卷名草稿”。站点进度表上，00 武器库到 07 内核接管填的是 done，其余 28 站填的是 open。done 和 open 按什么标准填，咱们没查到说明，照原样写在这里，您别把它读成“已完结”或者“还没写”。读的时候，以站上最新的文字为准。

## 进去以后能干什么

系统跑起来以后，您可以在里面做下面几件事，README 的“一眼看看”配了截图。

- 开一个终端，`ping baidu.com`，回包是真的从外网绕回来的。
- 用 `ps` 看进程表，用 `ls /` 看 ext2 目录，用 `mount` 看挂载关系。
- `~/Cinux` 放着整份源码，在里面跑 `cmake --build build -j`，就能在系统里重新编译内核。

## 需要什么底子

对方对读者的默认只有一条：写过任意一门语言。C 不熟、汇编没碰过、连命令行都是刚上手的，您都别放在心上。对方准备了一个[前置卷](https://awesome-embedded-learning-studio.github.io/Cinux-Book/primer/)，从把 Linux 请进 Windows 一路讲到内联汇编，替您把这些一件一件补齐。

## 咱们站里可以配合着读的几篇

从咱们这边过去的读者，语言多半已经够用，要补的常常是机器这一头，所以下面几篇是选读。您读到对应的站、想补背景的时候再回来翻。

- [多级页表走一遍：虚拟地址到物理地址的翻译](../../vol10-open-lecture-notes/cpu-book/06-page-table-walk/)，对应 05 长模式，也就是在 0x1000 起的三张表里铺恒等映射，让虚拟地址和物理地址一一对应，还对应 19 懒到家，讲从登记册到补页，登记册是对方给虚拟内存区域建的登记表。
- [函数的调用与返回：栈帧、call 与 ret](../../vol10-open-lecture-notes/cpu-book/02-function-calls-and-stack-frames/)，对应 12 轮流当家，讲让出的切换和抢来的切换，还对应 22 同一副身家，每条线程各一条栈。
- [程序的启动:从 exec 到 main](../../compilation/14-program-startup.md)和[目标文件解剖:.o 里面有什么](../../compilation/04-object-file-anatomy.md)，对应 17 生与收，内核在那里学会用 fork 复制出子进程、用 execve 装入并运行 ELF 可执行文件，ELF 是 Linux 上可执行文件用的格式。它还对应 25 把后半场交给解释器，讲 ELF 动态链接，以及 34 编译自己。
- [系统编程总纲:用户态、内核与两大阵营的地图](../systems-programming/00-overview.md)，对应 13 下楼开张，讲 ring3 与 syscall。ring3 是用户态所在的特权级，也就是 CPU 给普通程序划的权限档位，syscall 就是程序请内核办事的入口。
- [谁打断谁：NVIC 抢占等级怎么排](../embedded/f103/04-time/04-nvic-preempt-priorities.md)，对应 08 会疼和 09 会听，对照的是 Cinux 在 x86-64 上自己的异常表与中断表。NVIC 是 Cortex-M 的中断控制器，管中断的排队与放行。
- [卷五：并发编程](../../vol5-concurrency/)，对应 12 轮流当家，讲自旋锁、让出与唤醒，还有 26 请第二颗脑子上线，讲 APIC 与共享调度。APIC 是 x86 上管多核之间中断的控制器。

## 怎么跑起来

在您准备放仓库的目录里打开终端，把下面四条命令依次敲下去。命令默认 QEMU 等软件包已经装好，后面的提醒里写了去哪儿找安装方法。其中 `git clone` 带 `--recursive`，会把子模块一起拉下来。CMake 是管构建的工具，`cmake -B build -S .` 负责配置工程，构建产物放进 `build` 目录。最后的 `run_gui` 是构建目标，它把 Cinux 编出来，再在 QEMU 里启动带桌面的版本。

```bash
git clone --recursive https://github.com/Awesome-Embedded-Learning-Studio/Cinux-Book.git
cd Cinux-Book
cmake -B build -S .
cmake --build build --target run_gui -j
```

四条命令跑完，您就在 `Cinux-Book` 目录里，后面的命令都以它为运行目录。完成与否看 QEMU 窗口：里面亮起来的就是 Cinux，开机日志滚完，直接进 Vesper 桌面。您只想看命令行，就把 `run_gui` 换成 `run`。要带调试符号的内核，用 `run_debug`。

::: warning 第一次构建要联网，软件包要按发行版装
第一次构建会联网下载固定版本的 Buildroot，它是一套用来制作嵌入式 Linux 系统的工具，要制作一张 1.5 GiB 的开发盘，视网速可能要等一会儿，之后全部走本地缓存复用。要跑完整系统，得装 QEMU 等一串软件包，Ubuntu、Debian 与 Arch 的安装命令在 README 的[“装备你的机器”](https://github.com/Awesome-Embedded-Learning-Studio/Cinux-Book#装备你的机器)一节里，您按自己的发行版取用。
:::

README 写的最小配置是 GCC 14 以上，加 CMake 3.16 以上。这套配置够跑宿主测试，您不启动 QEMU，测试直接在电脑上跑，命令是：

```bash
cmake --build build --target test_host -j$(nproc)
```

## 跟跑路线

从[旅程首页](https://awesome-embedded-learning-studio.github.io/Cinux-Book/journey/)进去，每一站有自己的 tag，您按顺序 checkout 下去就行。36 站咱们按内容分成九段，每段只说它在做什么，链接落在每段的第一站上。

- [00 武器库](https://awesome-embedded-learning-studio.github.io/Cinux-Book/journey/00-armory/)到 03 VESA 配屏：还没碰内核时握在手里的结果类型、格式引擎、断言和测试框架，接着是从 512 字节引导扇区到第一段 C++ 代码，再到第二级引导代码 stage2 自己的栈和一张内存图，最后向显卡要一块画布。
- [04 保护模式](https://awesome-embedded-learning-studio.github.io/Cinux-Book/journey/04-pm/)到 07 内核接管：从 16 位的实模式切进 32 位的保护模式，在 32 位里搭桥进 64 位长模式，把第一个内核从盘上接进来，再让它把话说在自己的串口上，把内存记进自己一页一 bit 的位图。位图和 stage2 的内存图是两样东西。
- [08 会疼](https://awesome-embedded-learning-studio.github.io/Cinux-Book/journey/08-pain/)到 10 自己的脸，自己的耳朵：立起自己的异常表和中断表，在 QEMU 里开机自测，再把画面和键盘接上，让敲进去的字显示到屏幕上。
- [11 内存当家](https://awesome-embedded-learning-studio.github.io/Cinux-Book/journey/11-reign/)到 13 下楼开张：内核接管页表，学会任务切换和按时钟调度，再把执行流放进 ring3，立起系统调用的柜台。
- [14 无盘起家](https://awesome-embedded-learning-studio.github.io/Cinux-Book/journey/14-storage/)到 17 生与收：机器还没有盘的时候，文件和名字住在内核的堆里，之后认盘、读写 ext2，再学会 fork 出子进程、用 execve 换程序、等孩子退出。
- [18 幕间](https://awesome-embedded-learning-studio.github.io/Cinux-Book/journey/18-interlude/)到 25 把后半场交给解释器：幕间不写代码，讲作者当年为什么把内核推倒重写。随后补上信号、线程，再把 musl（C 标准库）和 busybox（命令行工具）迎进门，补上它们要的 /dev 与 /proc，走到 ELF 动态链接。
- [26 请第二颗脑子上线](https://awesome-embedded-learning-studio.github.io/Cinux-Book/journey/26-smp/)到 28 安全：请第二颗 CPU 核上线，把之前各自单独接入的设备收进统一的驱动框架，再打开 NX、SMEP、SMAP 三道 CPU 的保护开关，用户态递进来的指针不再当成真话。
- [29 校验与回环栈](https://awesome-embedded-learning-studio.github.io/Cinux-Book/journey/29-netstack/)到 32 TCP 完备：在开发机上摆一张测试长凳，协议栈的纯逻辑层在上面立起来、验完，这一步不动内核。之后点亮网卡发出第一声 ping，再补上 UDP、socket 和 TCP。
- [33 盘上换血](https://awesome-embedded-learning-studio.github.io/Cinux-Book/journey/33-ecosystem/)到 35 桌面亮起：盘上的 C 库统一成 glibc（GNU 的 C 标准库），init 作为开机后的第一个进程，把 GCC 全家请进系统，在里面编出一个新内核，最后让桌面亮起来。

## 相邻内容

- [系统编程](../systems-programming/)在接口的另一头，讲应用层怎么调用操作系统。读完了那边再过来，您会清楚自己调用的接口在内核里由谁处理。
- [GUI 与图形](../gui-graphics/)那边的 visor 是一个从零搭 GUI 框架的跟跑教程，它把 Cinux 列为可以架在上面的宿主之一。截至 2026-12-04，visor 把画面格式和输入事件的翻译做完了，Cinux 内核这边接 visor 的那一层放在 Cinux 仓库里，排在另一个批次里推进。
- [手搓 ZerOS](../embedded/zeros/)讲的是单片机 Cortex-M 上的一个 RTOS，也就是实时操作系统。Cinux-Book 自带教程，所以手搓操作系统这一页只有导读。ZerOS 仓库只有代码、没有自带教程，所以正文写在咱们站的手搓 ZerOS 子域里。中断与调度在两种架构上各是什么样子，两条线对照着读。
