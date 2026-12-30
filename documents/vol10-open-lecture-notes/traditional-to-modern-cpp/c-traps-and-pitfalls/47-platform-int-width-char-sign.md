---
title: "32 位目标对 64 位目标：long 从 4 字节变成 8，int 仍是 4"
description: "用两个目标文件里的数组量出 long 和指针的宽度。另在 x86-64 上切换普通 char 的符号，CHAR_MIN 从 -128 变成了 0。"
chapter: 17
order: 47
difficulty: intermediate
platform: host
reading_time_minutes: 3
tags:
  - host
  - cpp-modern
  - intermediate
  - 工具链
prerequisites:
  - "卷一·ch04: 指针基础"
related:
  - "小整数对运算结果：1 字节的两个数相乘，积是 4 字节的 int"
cpp_standard: [17]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 32 位目标对 64 位目标：long 从 4 字节变成 8，int 仍是 4

这一篇是重读经典 C 系列的第四十七案，写给接过一份把 `long` 当作文件字段的代码，手边却只有一台 64 位电脑的您。咱们不用另装操作系统也能请编译器回答：换了目标以后，字段占用的空间还跟原来一样大吗？

## 怎么做这个实验

配套代码放在了 `code/volumn_codes/traditional-to-modern-cpp/47-platform-int-width-char-sign/`。咱们在 x86-64 Linux 上跑 `./run.sh`，用的是 GCC 16.2.1。咱们给每个目标都编了两份 `width.c`，一份用的是 C17，另一份用的是 C++17。两个目标用的选项分别是 `-m32` 和 `-m64`。本机缺少链接所需的 32 位 `libgcc_s`，所以宽度实验只生成 `.o`。`sign.c` 和 `sign.cpp` 则在 64 位环境里实际运行了。

## 从目标文件里查数组占了几个字节

`sizeof` 在这里给出的是编译时常量。咱们拿这个数声明一个 `char` 数组，数组本身占的字节数就等于咱们要查的宽度。您看整个文件连头文件和 `main` 都用不着：

```c
char bytes_in_long[sizeof(long)];
char bytes_in_pointer[sizeof(void*)];
char bytes_in_int[sizeof(int)];
```

您可以挑一档单独试。咱们在配套目录里编出目标文件，再查它的文件头：

```sh
gcc -std=c17 -m32 -c width.c -o /tmp/width.o
readelf -h /tmp/width.o
```

咱们在 `Class` 一栏读到了 `ELF32`，`Machine` 一栏写的是 `Intel 80386`。您换成 `-m64` 再编一回，前一栏就变成了 `ELF64`，后一栏的值是 `Advanced Micro Devices X86-64`。这样就能排除两回其实都在编同一目标的可能。

`nm -S --radix=d` 列出了每个符号的十进制大小。咱们让脚本只保留名字和大小两列。下面是 `-m32` 对应的结果，C 和 C++ 各印了一遍：

```text
bytes_in_int 4
bytes_in_long 4
bytes_in_pointer 4
```

## 把目标固定下来，只换 char 的符号

C 版打印的是 `CHAR_MIN` 和 `CHAR_MIN < 0`，而 C++17 版保留前一项，把后一项换成了 `std::is_signed_v<char>`。咱们都用 `-m64`，按 `-fsigned-char`、`-funsigned-char` 的顺序编译。两边的输出相同，所以每组选项下的结果只贴一遍：

```text
CHAR_MIN=-128 signed=1
CHAR_MIN=0 signed=0
```

您看，咱们连目标架构都没换，普通 `char` 能不能表示负数已经变了。读一份用 `char` 存负错误码的程序，光知道它是给 x86-64 编的还不够，得把当时的编译选项也找来。

## 一张表

| 目标文件 | 编译语言 | `sizeof(int)` | `sizeof(long)` | `sizeof(void*)` |
|---|---|---:|---:|---:|
| ELF32 | C17、C++17 | 4 | 4 | 4 |
| ELF64 | C17、C++17 | 4 | 8 | 8 |

## 这些差别提醒了什么

::: warning
咱们没有测 Windows，也没有在 32 位系统上启动程序的记录。您在表里看 `-m32` 对应的那一行，能查到各个类型的大小，却看不出目标系统能不能装载您的程序。
:::

如果您手里的文件格式只给长度留了 4 个八位字节，请您对照表里最后一行的目标。按这个目标编译的程序要是用 `sizeof(long)` 决定读取长度，就会把下个字段的字节也读进来。换成能明确表示字段宽度的类型后，您写出这个字段时该怎样排字节？咱们用一份固定报文试试[怎样按大端顺序生成字节](48-endian-hand-vs-std.md)。

## 参考

- [cppreference：基础类型、数据模型和字符类型](https://cppreference.cn/cpp/language/types)
- [小整数参与运算时的类型变化](38-integer-promotion-types.md)
