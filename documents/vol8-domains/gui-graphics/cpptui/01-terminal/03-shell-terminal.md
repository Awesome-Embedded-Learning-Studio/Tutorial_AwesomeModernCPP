---
title: "03 · 敲下回车后，谁在运行程序，谁在显示文字？"
chapter: 1
order: 3
description: "Bash 和 C++ 程序都能写出同一行字。给其中一个接上管道，看看终端收到的究竟是谁的输出。"
tags: [host, cpp-modern, beginner, 实战]
difficulty: beginner
platform: host
cpp_standard: [23]
prerequisites: ["02 · 从空文件夹写出一行通道状态"]
related: ["04 · 用回车原地改数字，末尾怎么多了两个字符？"]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 03 · 敲下回车后，谁在运行程序，谁在显示文字？

请您把[上回那份程序](./02-first-line.md)再跑一遍。别急着关窗口，笔者想请您在这个窗口里找几个字。

```bash
cd ~/my-tui
c++ main.cpp -o tui
./tui
```

您能找到 `通道  3/4`，也能找到您敲进去的 `./tui`。再往下看，还有个等着您继续敲命令的提示符。

请问，后面这个提示符是 `main` 里的哪一行打出来的？

## 窗口里还有谁

翻遍 `main.cpp` 也只有一行 `std::cout`。您把 `./tui` 接连敲上几遍，它每次都得重新启动，运行完就退出。可等着读您下一条命令的那个程序一直都在，它叫 **shell**，也就是命令解释器。笔者平时用 zsh，下面却要请 Bash 跑一段脚本。您不必为此换掉自己常用的 shell。

您按下回车，交互式 shell 读到了 `./tui` 这条命令，请操作系统运行当前目录里的 `tui`。这回咱们让它在前台运行，shell 等它结束才会再显示提示符。要是哪天 `tui` 自己也开始读键盘了，您敲的字就有机会交给 `tui` 处理。否则的话，您在终端编辑器里敲一句 `ls`，岂不是一边写文章一边还得列目录？

那平时说的“打开终端”和“打开 Bash”，怎么听起来像是一回事呢？

您看一下计算机历史博物馆收藏的这台 [Teletype ASR 33 电传打字机](https://www.computerhistory.org/collections/catalog/search-catalog/object-102752152-teletype-asr-33-terminal/search/featured-page:discovery-wall/)。它有键盘，打印机构后面装了纸卷。人可以在这一头敲字，把字符送到另一头的计算机去，计算机送回来的字符又能印到纸上。这台放在使用者面前的设备就叫**终端**。至于另一头的计算机拿到 `ls` 要干什么，您在这台打字机上找不到实现它的代码。

今天咱们在图形桌面上打开的这个窗口，通常属于一个**终端模拟器**。它把键盘输入送进去，把收到的文字画到屏幕上，启动时又常常顺便替您开了一个 shell。难怪平时用起来跟一个程序似的。

## 两行“通道”里，哪一行是 C++ 写的？

请您保留 `main.cpp`，在它旁边新建一个 [observe.sh](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch01-terminal/observe.sh)。这回有意把 `./tui` 写了两遍，您数一数最后能看见几行“通道”。

```bash
#!/usr/bin/env bash
set -eu
printf '通道  3/4\n'
./tui
./tui | od -An -tx1
```

第一行写明了直接执行脚本时用哪个解释器。这里咱们明着请 Bash 读它，所以也不用给文件加执行权限：

```bash
bash observe.sh
```

![运行 bash observe.sh，终端先后出现两行「通道  3/4」，再往下是一排十六进制字节](../images/terminal/shell.png)

一共两行“通道”，正好对应两次 `./tui`？等等，脚本里还有个 [`printf`](https://www.gnu.org/software/bash/manual/html_node/Bash-Builtins.html) 呢。您把它里面的 `3/4` 临时换成 `1/4`，保存后再敲一次 `bash observe.sh`。这次不用重新编译，看哪一行变了就行。

第一行是 Bash 用内建命令 `printf` 写的，第二行才轮到 `./tui`。最后一次运行 `./tui` 时，Bash 在它和 `od` 之间接了一条[管道](https://www.gnu.org/software/bash/manual/html_node/Pipelines.html)，就是命令中间那根 `|`。这一回，`tui` 写到标准输出的字节全交给了 `od` 的标准输入。`od` 自己的标准输出还连着终端，所以第三行才长成了这个样子。

## 画一个“通”字要交给终端什么

您可以单独在命令行里敲脚本最后一行。`od` 能按指定的格式把数据列出来，`-An` 省掉每行开头的地址，`-tx1` 让它用十六进制显示，每次取一个字节。

```bash
./tui | od -An -tx1
```

```text
 e9 80 9a e9 81 93 20 20 33 2f 34 0a
```

从左往右，`e9 80 9a` 是“通”的 UTF-8 编码，`e9 81 93` 是“道”。跟着的两个 `20`，就是咱们特地在字符串里留下的两个空格。`33 2f 34` 拼出 `3/4`，末尾还有一个 `0a`，它对应 `\n`。一共 12 个字节。

这里面有哪个字节规定了“通”字该用什么字体、多大字号？您放大一下终端的字号，重新跑这条命令，再看这 12 个字节有没有变化。要是您还想知道两个程序写的东西到底一不一样，把脚本里的数字恢复成 `3/4`，再单独试试 `printf '通道  3/4\n' | od -An -tx1`。

写界面时，笔者很喜欢把这两个窗口并排放着，一个看画面，一个看程序送出去的字节。过一会儿您就会遇见源码里根本没写过、屏幕上却明明白白印着的数字。

::: warning 管道也会影响您怎么看运行结果
脚本里的 `set -u` 会在展开未设置的普通变量时报错，`-e` 让脚本在许多命令失败时退出，但它有例外。比如这里没开 `pipefail`，末行整条管道的退出状态默认取自最后的 `od`。只看它执行成功，可推不出前面的 `tui` 也正常退出了。
:::

刚才那台打字机的照片您还开着吗？找找键盘上的 RETURN，再找找 LINE FEED。咱们来看看[把回车和换行分开用，屏幕上会留下什么](./04-carriage-return.md)。
