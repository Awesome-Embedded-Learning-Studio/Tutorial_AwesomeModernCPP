---
title: "cppos：用 C++ 写一个小小的操作系统"
description: "打印完 Hello, C++! 以后，终端里怎么又能敲命令了？咱们在 QEMU 模拟的 64 位 RISC-V 机器上，用 C++ 写个小操作系统试试。"
chapter: 0
order: 0
sidebar_order: 90
tags: [host, cpp-modern, beginner, 实战]
difficulty: beginner
platform: host
cpp_standard: [23]
---

# cppos：用 C++ 写一个小小的操作系统

卷一写第一个 C++ 程序的时候，咱们在 Linux 的终端里敲了个 `./hello`。您按下回车键，屏幕上就多了一行 `Hello, C++!`。当时咱们花了好些篇幅，讲这行字是怎么打印出来的。

要是您还留着当时编好的程序，咱们就在放 `hello` 的目录里再敲一遍 `./hello`。这回笔者想请您多看一行，紧挨着 `Hello, C++!` 的下一行是什么？

底下又有命令提示符了，您可以接着敲命令。这个倒是挺有意思，咱们回头翻翻当时写的 `hello.cpp`，从头到尾就打印了一句话，哪里有代码负责把命令提示符给打印回来呢？

您可能会觉得奇怪，程序都跑完了，当然就可以接着敲命令了。那咱们这回换个活儿干，用 C++ 写一个小小的操作系统（Operating System）。笔者给它起了个名字叫 cppos，后面的 os 就是操作系统的英文缩写。平时咱们觉得理所当然的事情，这回可都得一行一行写出来了。

## 谁在等咱们把程序跑完？

换了个操作系统，咱们也给它写了个打招呼的程序。笔者从完成版的 cppos 里摘了两小段运行记录。

咱们把写操作系统的每个阶段叫作一站，每一站咱们都给它单独留了个目录。您要是想自己试试，可以按[配套工程的运行说明](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/tree/main/code/volumn_codes/vol8-labs/cppos)启动第十三站 `ch13-isolation`。这就是咱们做完了故障隔离的那个版本。

咱们就在 `cppos>` 后面敲 `hello`，您按一下回车，看看屏幕上多了些什么。

```text
cppos> hello
hello from user
```

这里的 `cppos>` 是提示符，后面的 `hello` 才是咱们要运行的程序名。其实还有个程序在 `hello` 之前就跑起来了，咱们叫它 shell（命令解释器）。那个 `cppos>` 就是它打印的，打完了它就等着读您敲进来的命令。

那好办啊，咱们在 shell 里加个判断。如果读到了 `hello`，咱们就让 shell 自己把 `hello from user` 打印出来，然后接着等您敲下一条命令不就得了？

您还别说，cppos 里打印帮助信息的命令 `help` 就是这么写的。不过笔者要是想把卷一的例子改一改，多问您一句叫什么名字，再跟您打招呼，难道还得去改 shell 的代码吗？

所以咱们把 `hello` 单独写成了一个程序。那它跑起来的时候，shell 又在干什么？等提示符回来了，请您敲个 `ps`。咱们用它把正在运行和等着别人的程序都列出来。笔者这次开机就运行了 `ps`，您要是已经跑过 `hello`，最后一行开头的数就会比笔者的大。

```text
cppos> ps
pid state name
1 waiting init
2 waiting shell
3 running ps
```

咱们把程序的一次运行叫作一个进程。比方说您把 `hello` 连着跑了两遍，虽然跑的是同一个程序，cppos 给这两次运行分配的进程编号却不同。您顺着表头往下看，底下每一行写的就是一个进程的编号、状态和名字。

您看最后一行，`ps` 把自己也给列出来了，`running` 说的就是它正在运行。咱们往上挪一行，刚才还在读命令的 shell 呢？它的状态变成了 `waiting`，等的是 `ps` 结束。再往上您还能看到一个叫 `init` 的程序，它启动了 shell，这会儿等的又是 shell 结束。

您要是跟着跑了 `hello` 和 `ps`，现在就可以敲 `exit` 退出了。咱们回头看看，您敲下 `hello`，shell 就把程序的名字交给了操作系统的内核。操作系统里负责管理内存、安排进程运行的那部分代码，咱们叫它内核。

内核得按名字找到咱们写的程序，给它准备好运行时用的内存，才能让处理器去执行 `hello` 的第一条指令。就连您看到的 `hello from user`，也是 `hello` 把要打印的字交给内核，请内核帮忙写到终端上的。

现在咱们让 `hello` 退出。假如笔者在内核里只顾着收回 `hello` 用过的内存，忘了让等它的 shell 继续运行，您会看到什么？`hello from user` 已经一字不差地出来了，可您等不到下一行 `cppos>` 了。

笔者觉得自己写个小操作系统好玩就好玩在这里。咱们平时写 `hello` 的时候，哪里用得着操心谁在等谁啊？换到内核里，咱们就得把等着 `hello` 的 shell 找出来，把 `hello` 退出时留下的结果交给它，等它又有机会运行了，您才会看到它打出来的提示符。

## 咱们拿什么机器来跑 cppos？

您要是在 Windows 里刚打开 WSL（适用于 Linux 的 Windows 子系统）的 Ubuntu 终端，手头的电脑就够用了。咱们在 Ubuntu 里用一个叫 QEMU 的软件模拟出另一台电脑来，cppos 就跑在模拟出来的电脑里。哪怕咱们把内核写得一开机就死机了，关掉 QEMU 就能接着改代码了。

咱们选的是 QEMU 提供的 `virt` 虚拟开发板，处理器用的是 64 位的 RISC-V（简写作 RV64）。RISC-V 规定了处理器能看懂哪些指令。用 `virt` 还有个方便的地方，咱们能用上现成的 OpenSBI 固件，也就是开机时在内核之前运行的一段程序。<RefLink :id="1" preview="QEMU 对 RISC-V 虚拟开发板和启动固件的说明" />

有了它，开机时不少准备工作咱们就不用自己做了。等固件把控制权交给咱们，一小段汇编代码就能把内核里的第一个 C++ 函数调用起来了。写汇编的时候，咱们得直接写出处理器要执行的指令。整个 cppos 用到汇编的地方很少，大部分代码咱们都用 C++23 来写。

如果您想给个人电脑上常见的 x86-64 处理器写操作系统，可以看看咱们的姊妹项目 Cinux-Book。那边从硬盘开头的 512 字节写起，连图形桌面都做出来了。<RefLink :id="2" preview="Cinux-Book 的起点和项目范围" /> 这回笔者想把 cppos 做小一点，小到咱们能顺着一条命令，把应用程序和内核两头的代码都读一遍，看看改了内核之后程序还能不能照常跑。

::: warning 第一回开机，别等着敲命令
第一站咱们连 shell 都还没写。您能看到的是内核自己打印的 `cppos: supervisor online`，打完了它就请求固件把模拟出来的机器关掉了。
:::

那要是咱们把请求关机的那一行去掉，也学卷一的 `hello` 那样，直接从内核的 C++ 函数里返回呢？这回又有谁在等它返回？

您可以到[第 1 站：让内核运行起来](./ch01-boot/index.md)看看咱们怎么安排这次实验。手头已经打开了 Ubuntu 终端的话，咱们就直接去[第一次启动](./ch01-boot/01-first-boot.md)，把关机的代码改掉试试。

## 内核会打印了，怎么让 `hello` 自己来打招呼？

咱们得给 `hello` 找块地方放代码和数据。您要是把 `hello` 开两次，两边的变量恰好又用了同一个地址，改了这边的变量，那边会不会跟着变？

- [第 2 站：管理物理内存](./ch02-frames/index.md)。咱们从内核里借一页内存，写点东西再还回去，看看下回借到它的人能读到什么。
- [第 3 站：给内核装上虚拟内存](./ch03-sv39/index.md)。您拿同一个地址去查两张表，咱们让它们各自找到不同的页。
- [第 4 站：第一次进入用户态](./ch04-user-trap/index.md)。咱们让处理器照着表去取指令，跑个只有两条指令的程序，看看它怎么把 42 带回内核。
- [第 5 站：装载一个真正的程序](./ch05-elf/index.md)。您把程序单独编译出来，咱们让内核读一读文件，找出程序的第一条指令。
- [第 6 站：让程序请求内核帮忙](./ch06-syscalls/index.md)。咱们把 `hello from user` 写进用户程序，请内核代为打印。

## `hello` 还在跑，谁来管等着它的 shell？

咱们只跑一个程序的时候，打印完了就能关机。您再看看开头 `ps` 列出来的三个进程，假如 `ps` 一退出咱们就关机，shell 可就白等了。

- [第 7 站：让多个进程轮流运行](./ch07-processes/index.md)。咱们把同一个 `worker` 启动两次，等它俩各自让出处理器，再看看从哪儿接着跑。
- [第 8 站：等待一个程序结束](./ch08-wait/index.md)。要是子进程早就跑完了，咱们上哪儿去找它的退出码呢？
- [第 9 站：别让一个程序霸占处理器](./ch09-preempt/index.md)。您让 `busy` 连算一亿轮，咱们借定时中断给另一个进程腾点时间。

## 您敲了个名字，内核去哪儿找程序？

笔者还想试试，咱们能不能把 `hello` 当成文件名，往里写几个字？真让咱们写进去了，下回敲 `hello` 时又该运行什么呢？

- [第 10 站：给程序安个家](./ch10-ramfs/index.md)。咱们在内存里建个目录，请 `ls` 把登记过的程序名念出来。
- [第 11 站：读写自己的文件](./ch11-files/index.md)。咱们让 `write` 存一行字，再让 `cat` 读回来。您也可以试试拿程序名存文件。
- [第 12 站：写一个自己的 Shell](./ch12-shell/index.md)。等您写的 shell 打出 `cppos>`，咱们就能亲手敲 `ps`，看看谁在等谁了。
- [第 13 站：一个程序出错，其他程序怎么办？](./ch13-isolation/index.md) 请您敲个 `fault`，故意让程序读一个不许读的地址。等提示符回来，咱们再敲一次 `hello`。

<ReferenceCard title="参考文献">
<ReferenceItem :id="1" author="The QEMU Project Developers" title="RISC-V System emulator" url="https://www.qemu.org/docs/master/system/target-riscv.html" />
<ReferenceItem :id="2" author="Awesome Embedded Learning Studio" title="Cinux-Book" url="https://github.com/Awesome-Embedded-Learning-Studio/Cinux-Book" />
</ReferenceCard>
