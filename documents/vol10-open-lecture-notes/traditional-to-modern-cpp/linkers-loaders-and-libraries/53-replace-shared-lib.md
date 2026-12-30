---
title: "增加函数对增加成员：旧程序留了 8 字节，新库却要写 12"
description: "只链接一次 C 调用方，替换 C++ 共享库。增加函数时仍得 12，增加成员后 AddressSanitizer 报越界写 4 字节。装载器找不到旧程序要求的库文件名或符号版本时，程序在装载阶段就停了。"
chapter: 17
order: 53
difficulty: intermediate
platform: host
reading_time_minutes: 4
tags:
  - host
  - cpp-modern
  - intermediate
  - 内存安全
prerequisites:
  - "卷一·ch04: 指针基础"
related:
  - "库的 Widget 加了一个 int，旧调用方越界写入：ABI 兼容看什么"
cpp_standard: [17]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 增加函数对增加成员：旧程序留了 8 字节，新库却要写 12

这一篇是重读经典 C 系列的第五十三案，写给打算只给用户发一个新 `.so` 的您。咱们在[对象布局变化对旧调用方的影响](../expert-c-programming/33-abi-layout-change.md)里看过给对象增加成员的后果。这回咱们连调用程序都不重新链接，每次启动换的只有库目录。

## 怎么做这个实验

配套代码放在了 `code/volumn_codes/traditional-to-modern-cpp/53-replace-shared-lib/`。咱们在 x86-64 Linux 上运行 `./run.sh`，用的是 GCC 16.2.1。脚本按 C17 编译的 `caller.c` 只链接了一次。咱们用 C++17 编译同一个 `lib.cpp`，换了编译条件就得到了不同版本的共享库。结构体的布局由 `api.h` 里的条件编译控制，指定符号版本用的是两份 `.map` 文件。每次启动时咱们只换查找共享库的目录。编译两端时都加了 `-O0 -g -fsanitize=address`，越界的例子单独启动一个进程来跑。

## 旧调用方究竟留下了什么

调用方声明了 `struct Pair p`，把 `&p` 传给了 `fill`，再把函数写入的 `p.a` 和 `p.b` 相加。咱们只执行了一遍调用方的链接命令。下面依次列出库动态符号表中的名字、调用方的 `NEEDED` 项和它引用的名字，省略了地址：

```text
fill@@CALC_1
Shared library: [libpair.so.1]
fill@CALC_1
```

库里双 `@` 标出的是新链接使用的默认版本。您看旧程序在链接时已经记下了自己需要 `CALC_1`。而调用方给 `p` 留多大空间，早在编译 `caller.c` 时就由它看到的结构体决定了。

咱们只给库加了 `extra()`，脚本就能读到新增的 `extra@@CALC_1`，而旧调用方并没有用它。两端各自印出的大小都是 8，运行时得到的仍是 `sum=12`。

## 同一个 fill 改成写三个成员

咱们只在编库时定义 `WIDE`。下面是头文件里的差别：

```c
struct Pair {
#ifdef WIDE
    int tag;
#endif
    int a, b;
};
```

新库要写的成员是 `tag`、`a` 和 `b`，而旧程序还只给两个 `int` 留了地方。咱们在 `wide` 目录里刻意保留了原来的库名和符号版本。装载器找到了 `fill`，到函数执行时 AddressSanitizer 才拦住了越界写入。下面是去掉进程号、地址和寄存器值后的报告摘录：

```text
caller=8
library=12
ERROR: AddressSanitizer: stack-buffer-overflow
WRITE of size 4
```

`WRITE of size 4` 指的是越界的那笔写入，12 才是新库看到的对象总大小。咱们把 `wide` 版和最初的库放在一起比，脚本在两边查到的都是 `fill@@CALC_1`。您要是拿增加函数的 `plus` 版来比，导出名单里还多了一个 `extra`。

## 不让旧程序走到调用处

咱们又给新布局换了两个发布办法。`major` 目录只装了 `libpair.so.2`，旧程序找的 `.1` 已经不在了。而 `renamed` 目录里有 `.1`，但版本脚本只给了 `fill@@CALC_2`。两回分别得到下面的诊断片段：

```text
libpair.so.1: cannot open shared object file: No such file or directory
version `CALC_1' not found (required by ./caller)
```

## 一张表

| 交给同一个调用方的目录 | 库文件和 `fill` 的版本 | 实际发生的事 |
|---|---|---|
| `v1` | `.1`，`CALC_1` | 8 对 8，和为 12 |
| `plus` | `.1`，`CALC_1` | 多一个函数，和仍为 12 |
| `wide` | `.1`，`CALC_1` | 8 对 12，报告越界 |
| `major` | 只有 `.2`，`CALC_2` | 找不到旧库名 |
| `renamed` | `.1`，只有 `CALC_2` | 找不到旧版本 |

## 这些差别提醒了什么

::: warning
SONAME 是共享库声明的依赖名。咱们当初链接调用方时，链接器把这个名字记在了程序的 `NEEDED` 项里。您换了库名后即使遇到找不到库的提示，也别让旧名字指到不兼容的文件上。上表里挡住旧程序的是缺少它要求的库名或版本，装载器不会替您比较两个 `struct Pair`。
:::

如果您需要让新旧程序并存，可以保留实现旧布局的 `.1`，给新布局另发一个版本的库 `.2`。另一个办法是给同名函数保留处理旧布局的版本，再把新版本设为链接时的默认选择。脚本只演示了撤掉旧版本时的拒绝过程，咱们没有在同一个库里实现两个版本。

## 参考

- [GNU ld：VERSION 命令、版本节点和默认版本](https://sourceware.org/binutils/docs/ld/VERSION.html)
- [GNU ld：共享库的 SONAME](https://sourceware.org/binutils/docs/ld/Options.html)
