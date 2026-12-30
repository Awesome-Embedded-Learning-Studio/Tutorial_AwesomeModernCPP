---
title: "条件编译对 if constexpr：分支写成 false，3 个文件仍然报错"
description: "同一份日志用 3 组 DEBUG 设置编译。C++17 的 if constexpr 可以省掉模板分支的实例化，却挡不住语法错误、未声明的名字和缺失的头文件。"
chapter: 17
order: 46
difficulty: intermediate
platform: host
reading_time_minutes: 4
tags:
  - host
  - cpp-modern
  - intermediate
  - 模板
prerequisites:
  - "卷一·ch04: 指针基础"
related:
  - "宏常量对 constexpr 和 consteval：数组从 10 扩到 20，运行时参数传不过去"
cpp_standard: [17]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 条件编译对 if constexpr：分支写成 false，3 个文件仍然报错

这一篇是重读经典 C 系列的第四十六案，写给想把一页 `#ifdef` 改成普通 C++ 代码的您。咱们拿一行调试日志试改，顺便把编译命令里的 `DEBUG` 定义成 0，您猜日志开了没有？

## 怎么做这个实验

配套代码放在了 `code/volumn_codes/traditional-to-modern-cpp/46-ifdef-to-if-constexpr/`。咱们在目录里跑 `./run.sh`，用的是 GCC 16.2.1。脚本用 C17 档编了 `debug.c`，用 C++17 档编了 `debug.cpp`。每换一组选项就用 `diff` 核对两边的输出，咱们还用四个独立文件试了试编译器会检查什么。

## 把宏留在读配置的位置

咱们在 C 版里把 `puts("trace")` 放进了 `#ifdef DEBUG`。C++ 版也要读宏的定义，但是只在文件开头读一回。咱们用一个布尔值表示宏的名字有没有定义：

```cpp
#ifdef DEBUG
constexpr bool debug = true;
#else
constexpr bool debug = false;
#endif
```

到了 `main` 里，咱们用刚才的 `debug` 决定要不要打印：

```cpp
if constexpr (debug) {
    std::puts("trace");
}
```

不传宏的时候两份程序都只印 `done`，传 `-DDEBUG` 时都在前面多了一行 `trace`。如果您再传 `-DDEBUG=0`，两份程序印出来的仍然是两行。`#ifdef` 检查的是名字有没有定义，定义成 0 的名字当然也算。咱们改写的是分支，保留了原来的配置语义。

## 模板里少做了哪一步

关掉了日志，咱们还得给打印函数传一个能输出文字的对象吗？您顺着 `debug.cpp` 里传进去的整数往回找，看看模板在哪儿用到了 `sink`：

```cpp
template<bool Enabled, class T> void trace(T sink) {
    if constexpr (Enabled) sink("trace");
}
// main 里
trace<false>(42);
```

这个 `sink` 收到的是个整数。拿整数当函数调当然有问题，可 `sink` 的类型要等模板实参确定下来才知道。等到编译器实例化 `trace<false, int>` 的时候，调用所在的分支已经被丢弃了，咱们用不着为 `int` 实例化这句调用。

咱们把条件也写成 `false`，再试三份不依赖模板参数的源码。`c01_syntax.cpp` 的初始化式缺了右边，`c02_name.cpp` 在普通函数里调用了 `missing()`，而 `c03_header.cpp` 在大括号里包含了一个不存在的头文件。下面按文件顺序各摘一句诊断给您看：

```text
error: expected primary-expression before ';' token
error: 'missing' was not declared in this scope
fatal error: only_on_board_48.h: No such file or directory
```

## 一张表

| 咱们想省掉的工作 | 用什么办法 | GCC 这回怎么处理 |
|---|---|---|
| 关掉日志 | 不定义 `DEBUG` | 两份程序都只印 `done` |
| 为整数生成调用代码 | 模板里的 `if constexpr` | `trace<false>(42)` 编过了 |
| 解析错误的语句 | 普通函数里的 `if constexpr` | 仍然报语法错误 |
| 查找普通函数名 | 普通函数里的 `if constexpr` | 仍然找不到 `missing` |
| 打开平台头文件 | `#ifdef ON_BOARD` | `c04_guard.cpp` 在没定义宏时编过了 |

## 这些差别提醒了什么

::: warning
预处理器读到 `#include` 的时候，编译器还没开始按 C++ 的语句规则判断哪个分支要丢弃。要是平台头文件只随开发板的软件开发包提供，而您编译用的电脑上没装这个包，就得让 `#include` 本身也受条件编译的控制。
:::

咱们改老项目时会翻一遍构建脚本。若项目约定 `DEBUG` 的值只取 0 或 1，而且要用 0 关掉日志，您就得检查宏的数值。这里的 `#ifdef` 只查名字有没有定义。只要定义了名字，咱们就把 `debug` 设成了真。后面的 `if constexpr` 要是只看这个布尔值，就分不出两种取值的差别了。

## 参考

- [cppreference：C++17 的 constexpr if](https://cppreference.cn/cpp/language/if)
- [cppreference：预处理器的条件包含](https://cppreference.cn/cpp/preprocessor/conditional)
