---
title: "默认入口对自定义入口：初始化表还有 16 字节，2 个全局对象却没构造"
description: "沿 _start 查到 glibc 的启动函数。默认入口下 .init_array 占 24 字节，C 的回调和两个 C++ 构造都在 main 前运行。去掉启动文件后，表还在，日志只剩 my_entry。"
chapter: 17
order: 54
difficulty: intermediate
platform: host
reading_time_minutes: 4
tags:
  - host
  - cpp-modern
  - intermediate
  - 工具链
prerequisites:
  - "卷一·ch04: 指针基础"
related:
  - "目标文件里多出来的那些字母:符号名、重载和 extern C"
cpp_standard: [17]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 默认入口对自定义入口：初始化表还有 16 字节，2 个全局对象却没构造

这一篇是重读经典 C 系列的第五十四案，写给在 `main` 开头停下来看变量时发现全局对象早已有值的您。咱们把构造函数也接到同一个打印函数上，再跟着 ELF 的入口地址找，是谁在调用 `main` 前运行了它们。

## 怎么做这个实验

配套代码放在了 `code/volumn_codes/traditional-to-modern-cpp/54-global-ctors-before-main/`。咱们用 `run.sh` 在 x86-64 Linux 上做实验，工具链里的编译器和运行库是 GCC 16.2.1 和 glibc 2.44。为了方便拿地址查符号，咱们在链接时加了 `-no-pie`，不生成位置无关的可执行文件（PIE）。`mark.c` 用的是 C17，`objects.cpp` 用的是 C++17，构造实验的优化选项是 `-O0`。咱们依次运行纯 C、常规混合链接和自定义入口三个版本。

## 在 main 前面多出了几行

咱们在 `mark.c` 里给 `early` 加了一个 GCC 属性，它会在程序启动的时候打印 `C hook`：

```c
__attribute__((constructor(200))) static void early(void) {
    mark("C hook");
}
```

咱们用 `clock_gettime` 记录每行开头的时间，选的时钟是 `CLOCK_MONOTONIC`。纯 C 版打印完 `C hook` 就到了 `main`。咱们把 C 文件里的 `main` 换成了 C++ 版的实现，又加了两个对象：

```cpp
struct Trace {
    Trace(const char* name) { mark(name); }
};
Trace first("C++ first");
Trace second("C++ second");
```

```text
58951.938329399 C hook
58951.938356776 C++ first
58951.938357837 C++ second
58951.938358522 main
```

您重跑时看到的时间戳自然会变。咱们这里只读顺序，不拿包含打印开销的间隔去估计构造成本。两个对象定义在了同一个源文件里，`first` 的那行出现在 `second` 前面。

## 入口地址怎么和表里的地址接上

咱们把常规混合链接的程序命名为 `normal`。用 `readelf -h normal` 查到的入口地址是 `0x401060`，拿 `nm -n` 一对就知道它对应的是 `_start`。您在脚本列出的反汇编里找找 `0x40107f`，这里用的是间接调用指令，调用的函数是 `__libc_start_main`。

您沿着 glibc 的 `call_init` 读下去，能看到它怎样处理动态链接的主程序。启动代码处理了 `DT_INIT`，接着才开始遍历 `DT_INIT_ARRAY` 里的各项。

> 您还可以用 `nm` 查各个启动文件提供的符号。本机的 `crt1.o` 定义了 `_start`，引用了 `__libc_start_main`。您要找的 `T _init` 在 `crti.o` 里。咱们在 `crtbegin.o` 里找到了 `frame_dummy`，还找到了 `__frame_dummy_init_array_entry`。

咱们用 `readelf -x .init_array normal` 查表。您从下面的字节里读出函数地址，就能在 `nm -n normal` 的输出里按地址查到函数名。为了方便您读，咱们省去了行地址和右边的字符列：

```text
41124000 00000000 50114000 00000000
a9114000 00000000
```

咱们按本机的小端顺序读，每 8 字节对应一个函数指针的值。头一项的地址是 `0x401241`，对应的函数是 `early`。第二项是 `0x401150` 的 `frame_dummy`，而末项 `0x4011a9` 对应 `_GLOBAL__sub_I_first`。两个 C++ 对象共用了一个初始化入口，所以您不能拿表的长度来数对象。

## 一张表

| 构建方式 | 本机读到的入口 | 初始化数组 | 运行时的记录，省略时间 |
|---|---|---|---|
| 常规混合链接 | `_start`，`0x401060` | 24 字节 | `C hook`、`C++ first`、`C++ second`、`main` |
| `-nostartfiles -Wl,-e,my_entry` | `my_entry`，`0x401050` | 16 字节 | 只有 `my_entry` |

咱们再查自定义入口版的符号表，里面仍然列出了 `early` 和 `_GLOBAL__sub_I_first`。可您从 `my_entry` 往下找，它只调用了 `mark` 和 `_exit`。咱们既没走原来的启动函数，也没有遍历 `.init_array` 里的函数地址，所以两个初始化入口都没执行。

## 这些差别提醒了什么

::: warning
`-nostartfiles` 只去掉了标准启动文件。这里的自定义入口仍用到了动态装载器和 libc，您不能把它当成完全不依赖运行库的程序。
:::

如果您给程序换了入口却没见到全局构造的痕迹，可以用 `readelf` 查一下链接后的 `.init_array` 还有没有内容。表还在的话，咱们就从入口往下找一找调用这些地址的代码。咱们还可以自己试试[在自定义入口里遍历初始化表](59-global-ctors-dtors-minimal.md)。

## 参考

- [glibc：x86-64 的启动汇编](https://codebrowser.dev/glibc/glibc/sysdeps/x86_64/start.S.html)
- [glibc：libc-start.c 里的 call_init](https://codebrowser.dev/glibc/glibc/csu/libc-start.c.html)
- [cppreference：非局部变量的动态初始化](https://cppreference.cn/cpp/language/initialization)
