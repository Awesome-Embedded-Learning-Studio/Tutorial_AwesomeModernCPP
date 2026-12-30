---
title: "常量初始化对函数内构造：调用 2 次 get，Foo 只构造了 1 次"
description: "在 C17 和 C++17 里各取两回局部静态对象。关闭线程安全初始化后，目标文件里的 3 个 __cxa_guard 引用都没了，8 字节的标记还在。"
chapter: 17
order: 55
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
  - "默认入口对自定义入口：初始化表还有 16 字节，2 个全局对象却没构造"
cpp_standard: [11, 17]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 常量初始化对函数内构造：调用 2 次 get，Foo 只构造了 1 次

这一篇是重读经典 C 系列的第五十五案，写给把全局对象移进函数后想知道它什么时候构造的您。上一案的构造日志出现在 `main` 前面，咱们这回进了 `main` 就印一行 `enter`，接着连续取了两回对象。

## 怎么做这个实验

配套代码放在了 `code/volumn_codes/traditional-to-modern-cpp/55-function-static-init-runtime/`。咱们用 GCC 16.2.1 编译，`local.c` 用的是 C17，`local.cpp` 用的是 C++17。咱们在 x86-64 Linux 上跑 `./run.sh`，优化选项用的是 `-O0`。头一回编译目标文件时开了 `-fthreadsafe-statics`，第二回换成了 `-fno-threadsafe-statics`。您可以用 `nm -CS` 查符号，再用 `objdump -drC` 对照两回生成的指令。

## 同一个地址只能证明什么

C 版的 `get` 里有个 `static int x = 7`，函数把 `&x` 返回给了调用方。咱们读到了 `enter` 和 `same=1 value=7`，两次取到的是同一个地址。可要是只有地址的记录，您就分不出 7 是什么时候写进去的。

于是咱们在 C++ 里给初始化加了一个能看见的动作：

```cpp
struct Foo {
    int value;
    Foo() : value(7) { std::puts("Foo()"); }
};
Foo& get() {
    static Foo x;
    return x;
}
```

```text
enter
Foo()
same=1 value=7
```

这里的 `Foo` 对象要做动态初始化。执行流头一回经过声明的时候，构造函数印出了 `Foo()`，第二回进来的时候就没再印。程序怎么知道对象已经构造过了？咱们去看 `get()` 的目标代码。

## 从一处构造调用查到三个运行库函数

咱们对默认启用线程安全初始化的目标文件运行 `nm`，得到的结果如下。加了 `-S` 就能在地址右边看到符号大小，而 `U` 表示这个目标文件还需要外部提供实现。

```text
0000000000000008 0000000000000008 b guard variable for get()::x
                 U __cxa_guard_abort
                 U __cxa_guard_acquire
                 U __cxa_guard_release
```

请您看头一行的大小，那 8 字节的 `guard variable` 就是 `x` 的初始化标记。咱们对着本机使用的 Itanium C++ ABI 来读。如果标记还没表明对象已经构造好了，咱们就看 `__cxa_guard_acquire` 的返回值，据此判断这回的调用方要不要执行初始化。

您沿着构造成功的路径读下去，会找到对 `__cxa_guard_release` 的调用。而初始化要是抛出了异常，程序调用的就是 `__cxa_guard_abort`，下回执行到声明处的时候还能重试。

为什么运行时没见过异常，目标文件里却有 `__cxa_guard_abort`？`objdump -drC` 展示的是编译器为各种路径留下的调用位置。咱们的程序只印了一行 `Foo()`，因为咱们没有让构造函数抛异常。您在文件里读到的三个符号并不能当作实际的调用记录。

## 一张表

| C++17 编译选项 | 标记大小 | `get()` 里的运行库引用 | 单线程构造次数 |
|---|---:|---|---:|
| `-fthreadsafe-statics` | 8 字节 | `__cxa_guard_acquire`、`__cxa_guard_release` 和 `__cxa_guard_abort` | 1 |
| `-fno-threadsafe-statics` | 8 字节 | 上面三个都没有 | 1 |

咱们关掉线程安全初始化后，反汇编里仍然有 `test %al,%al` 和 `Foo::Foo()` 的重定位，构造后还能读到写入标记的 `movb $0x1,(%rax)`。编译器保留了判断对象是否已经构造的代码，省掉的是协调多个调用者的那部分工作。

## 这些差别提醒了什么

::: warning
从 C++11 起的语言规则要求，多个线程同时执行到同一局部静态变量的动态初始化时，只能有一次成功的初始化。咱们给 GCC 加上 `-fno-threadsafe-statics`，就省掉了线程安全初始化的支持。上表记录的都是单线程运行结果，您不能拿相同的输出证明关掉这项支持后也能并发使用。
:::

如果您在裁剪运行库时遇到 `__cxa_guard_acquire` 未定义，可以从符号表里带有 `guard variable for` 的那一行反查具体对象。咱们还可以看看它能不能改成常量初始化，别为了让链接通过就给整个项目关掉线程安全支持。

## 参考

- [cppreference：静态局部变量](https://cppreference.cn/cpp/language/storage_duration)
- [Itanium C++ ABI：One-time Construction API](https://itanium-cxx-abi.github.io/cxx-abi/abi.html#once-ctor)
- [GCC：-fno-threadsafe-statics](https://gcc.gnu.org/onlinedocs/gcc/C_002b_002b-Dialect-Options.html)
