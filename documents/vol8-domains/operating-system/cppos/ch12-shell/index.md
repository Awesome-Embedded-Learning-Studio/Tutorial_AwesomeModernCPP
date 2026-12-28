---
title: "第 12 站：写一个自己的 Shell"
description: "在 cppos> 后面敲命令，让 init 启动 shell，等前台程序退出再读下一行，最后让测试脚本接过键盘。"
chapter: 12
order: 0
sidebar_order: 12
tags: [host, cpp-modern, beginner, 实战]
difficulty: beginner
platform: host
cpp_standard: [23]
---

# 第 12 站：写一个自己的 Shell

咱们在[上一站写了个文件](../ch11-files/index.md)，还用 `cat` 把它念了一遍。可您要是想换一句话，非得改了 `parent.cpp` 重新编译内核再开机才行。笔者更喜欢平时在终端里敲命令的办法，等开了机再琢磨往文件里写点什么。

```text
cppos> write probe keep
cppos> cat probe
keep
cppos> exit
all processes reaped, free pages: 256
```

这里的 `cppos>` 是咱们写的程序打印的。您给它一行字，它就去找相应的程序来运行。咱们把这样一个解释命令的程序叫作 Shell。

<ChapterNav variant="sub">
  <ChapterLink href="01-read">敲下一个 K，哪个进程能读到它？</ChapterLink>
  <ChapterLink href="02-line">敲错了一个字母，能退回去吗？</ChapterLink>
  <ChapterLink href="03-init">开机的头一个程序，为什么不直接跑 shell？</ChapterLink>
  <ChapterLink href="04-prompt">让 cppos> 留在屏幕上，等咱们敲一行字</ChapterLink>
  <ChapterLink href="05-command">敲 help 有回应，怎么在目录里找不到它？</ChapterLink>
  <ChapterLink href="06-status">子进程跑完了，那个 1 去了哪儿？</ChapterLink>
  <ChapterLink href="07-console-test">看见提示符再发一行，让脚本替咱们敲命令</ChapterLink>
</ChapterNav>

## 从一个字节写到一条命令

您别急着写 `hello`，眼下咱们连第一个 `h` 都读不进来。咱们[让 Read 等串口送来一个字节](./01-read.md)，再给它配个[能退格的行编辑器](./02-line.md)。这样就算敲错了字，您也不用重新开机。

以前咱们一开机就运行 `parent`。现在笔者想请您[让 init 来启动 shell](./03-init.md)，咱们再给 `shell` 加上[提示符和回显](./04-prompt.md)。到这里您就能亲手敲一行字，看它到底收到了什么。

接下来咱们[让 shell 自己处理 help 和 exit](./05-command.md)，其余的名字照旧去内存目录里找。等[子进程交回了退出码](./06-status.md)，咱们才请您再敲一行。

笔者还想把八个可写文件的位置都用完，再试试咱们能不能新建第九个文件。每回开机都要您手敲这么多行也太麻烦了，干脆[让串口脚本替咱们敲命令](./07-console-test.md)。要是咱们写第九个文件的时候报了错，您还能从 `probe` 里读出开头写进去的 `keep` 吗？

## 咱们在哪儿接着写？

请您沿用 `~/cppos-lab/mine`，把这回的构建结果放到 `build-12`。咱们接着用 C++23，做实验的副本放在 `~/cppos-lab/lab/`。对照代码在 `~/cppos-lab/source/code/volumn_codes/vol8-labs/cppos/` 里的 `ch11-files` 和 `ch12-shell`。

您要是手敲命令好好的，自动测试却等不到已经打出来的提示符，末篇咱们就从固件打印的字节查起。

眼下咱们能应付程序自己返回的错误码。可要是程序还没来得及返回就访问了不该碰的地址呢？下一站咱们就试试[一个程序出错，其他程序怎么办](../ch13-isolation/index.md)。
