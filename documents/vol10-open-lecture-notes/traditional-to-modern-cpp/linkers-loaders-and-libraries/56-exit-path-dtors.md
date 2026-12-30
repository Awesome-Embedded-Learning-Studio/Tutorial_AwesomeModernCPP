---
title: "从 main 返回对直接退出：6 条路径里只有 2 条析构了全局对象"
description: "用析构记录和两类回调比较退出路径。从 main 返回会析构自动对象和静态对象，直接调用 exit 跳过自动对象的析构，quick_exit 只调用为它登记的回调。"
chapter: 17
order: 56
difficulty: intermediate
platform: host
reading_time_minutes: 4
tags:
  - host
  - cpp-modern
  - intermediate
  - RAII
prerequisites:
  - "卷一·ch04: 指针基础"
related:
  - "常量初始化对函数内构造：调用 2 次 get，Foo 只构造了 1 次"
cpp_standard: [11, 17]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 从 main 返回对直接退出：6 条路径里只有 2 条析构了全局对象

这一篇是重读经典 C 系列的第五十六案，写给把写回文件的动作放进析构函数，又要在出错时提前退出的您。假如把 `main` 里的 `return 0` 改成 `std::exit(0)`，脚本拿到的状态仍然是 0。咱们在退出前留下几个字符，看看少了谁。

## 怎么做这个实验

配套代码放在了 `code/volumn_codes/traditional-to-modern-cpp/56-exit-path-dtors/`。`hooks.c` 用 C17 注册了退出回调，`exits.cpp` 用 C++17 创建了对象。咱们用 GCC 16.2.1 编译，在 x86-64 Linux 上跑了 `./run.sh`。脚本为每个分支启动了独立进程，禁止了 core 文件的生成，还把标准输出和诊断分开保存了。咱们把每回写出的字符和 Bash 取到的退出状态放在一起比，看看状态相同的两回究竟执行了哪些清理动作。

## 让每个析构函数只写一个字母

咱们不用带缓冲的 `printf` 留记录。`Trace` 的析构函数直接调 `write` 往文件描述符 1 写一个字节。这样即使程序跳过了标准输出缓冲区的刷新，咱们也能检查文件里有什么。下面只摘创建对象和注册回调的几行：

```cpp
Trace global{'G'};
// main 里
static Trace local{'S'};
Trace automatic{'A'};
callbacks();
```

咱们用 `G` 和 `S` 分别代表全局对象和函数里的静态对象，`A` 是离开作用域就该销毁的自动对象。C 函数 `callbacks()` 又通过 `atexit` 登记了写 `E` 的函数，通过 `at_quick_exit` 登记了写 `Q` 的函数。纯 C 程序从 `main` 返回时印出了 `C return: E`，冒号前面那部分是脚本加的。

## 为什么 exit 少了一个 A

咱们从 `main` 返回时要退出 `main` 的作用域，所以读到了 `A`。普通退出回调是在两个静态对象初始化完成后才登记的，接下来由它写下了 `E`，函数内的静态对象和全局对象又依次写下 `S`、`G`。脚本记录了下面两行：

```text
return       events=[AESG] status=0
exit         events=[ESG] status=0
```

如果您在同一个位置直接调用 `std::exit`，程序就进入正常终止的清理过程了，不会为了离开当前函数而逐个析构它的自动对象。两行的差别恰好是最前面的 `A`。

## 一张表

| 退出路径 | 记录到的字符 | 全局和局部静态对象是否析构 | Bash 状态 |
|---|---|---|---:|
| `return 0` | `AESG` | 两个都析构了 | 0 |
| `std::exit(0)` | `ESG` | 两个都析构了 | 0 |
| POSIX 的 `_exit(0)` | 空 | 都没有 | 0 |
| `std::abort()` | 空 | 都没有 | 134 |
| `std::terminate()` | 空 | 都没有 | 134 |
| `std::quick_exit(0)` | `Q` | 都没有 | 0 |

`quick_exit` 选的是另一组回调，所以 Q 只在末行出现。`_exit` 连普通的 `atexit` 回调也不会调用。咱们没有替换 `terminate` 处理函数，本机用的默认处理函数会调用 `abort`，两回的状态都是 134。这个数来自本机的进程和 Shell，C++ 标准并没有规定所有平台都用相同的退出码。

## 这些差别提醒了什么

::: warning
如果您依靠自动对象的析构来释放当前作用域里的资源，`std::exit` 和从 `main` 返回的效果就不同了。也别把 `std::quick_exit` 理解成加快执行原来的清理代码，它根本没走写 `E` 的回调。
:::

如果您遇到的是配置文件偶尔没写完，可以沿着程序报错时走的路径找到实际的退出函数。像本案里负责写 `A` 的对象，若它还管着必须写回的数据，咱们宁可让错误逐层返回，给调用方一次检查写回是否成功的机会。

## 参考

- [cppreference：exit 的退出清理](https://cppreference.cn/cpp/utility/program/exit)
- [cppreference：quick_exit 的回调](https://cppreference.cn/cpp/utility/program/quick_exit)
- [cppreference：terminate 和默认处理函数](https://cppreference.cn/cpp/error/terminate)
- [Linux 手册：_exit](https://man7.org/linux/man-pages/man2/_exit.2.html)
