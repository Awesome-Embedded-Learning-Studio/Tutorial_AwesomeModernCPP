---
title: "小整数对运算结果：1 字节的两个数相乘，积是 4 字节的 int"
description: "用 C17 的 _Generic 和 C++17 的 decltype 核对表达式。120 加 120 得 240，200 乘 200 得 40000，换掉普通 char 的符号也没改动这两个结果。"
chapter: 17
order: 38
difficulty: intermediate
platform: host
reading_time_minutes: 3
tags:
  - host
  - cpp-modern
  - intermediate
  - 类型安全
prerequisites:
  - "卷一·ch04: 指针基础"
related:
  - "auto 和 decltype 怎么推导：从常量引用到位代理的四个实验"
cpp_standard: [17]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 小整数对运算结果：1 字节的两个数相乘，积是 4 字节的 int

这一篇是重读经典 C 系列的第三十八案，写给用单个字节存储采样值又要拿它做运算的您。两个有符号的 8 位数相加，答案能有 240 吗？咱们暂时不给结果找变量，直接问编译器加法表达式的类型是什么。

## 怎么做这个实验

配套代码放在了 `code/volumn_codes/traditional-to-modern-cpp/38-integer-promotion-types/`。咱们在目录里跑 `./run.sh`，用的是 GCC 16.2.1。脚本用 C17 档编了 `promote.c`，用 C++17 档编了 `promote.cpp`。咱们在 x86-64 Linux 下切换了普通 `char` 的符号选项，脚本每回都把两边的运行结果交给 `diff`。

## 变量占几个字节，加法又占几个

咱们在 C 里给 `a` 一个离上界很近的值。`sizeof` 报出的是类型占的字节数，可您看到两个数占的字节数相同，也不能断定它们的类型相同。所以还得请 C11 加进来的 `_Generic` 按表达式的类型挑一个值出来。

```c
#define IS_INT(x) _Generic((x), int: 1, default: 0)
int8_t a = 120;
uint8_t u = 200;
```

脚本在 `-fsigned-char` 下印了两遍下面的内容，咱们只贴一遍：

```text
width=1,4 signed=1
sum=240 int=1 product=40000 int=1
```

`width` 的两个数依次来自 `sizeof a` 和 `sizeof(a + 1)`。可这里的 1 本来就是 `int`。咱们把 1 换成另一个 `a`，加法的结果还是 `int` 吗？第二行的头一个 `int=1` 来自 `IS_INT(a + a)`，两边的操作数明明都只有一个字节，加法照样用了 `int`。

## 无符号的乘数怎么得到了有符号的积

咱们在 C++ 里改用 `decltype` 取表达式的类型，再用 C++17 的 `std::is_same_v` 判断两个类型是否相同。传给打印函数的就是下面两个判断：

```cpp
std::is_same_v<decltype(a + a), int>
std::is_same_v<decltype(u * u), int>
```

本机的 `int` 能表示 `uint8_t` 的整个取值范围，所以 `u` 参与乘法时也提升到了 `int`。您看编译器挑类型时考虑的是乘数的取值范围，并没有根据乘积的大小来选。这里的 `int` 恰好也能装下 40000。

咱们再用 `-funsigned-char` 编译。`signed` 从 1 变成了 0，而两处类型判断仍然都得到了 1。C 里咱们查的是 `CHAR_MIN < 0`，C++ 里查的是 `std::is_signed_v<char>`，它们问的都是普通 `char`，变量 `u` 的声明可没跟着换。

## 一张表

| 咱们查的对象 | 本机的类型或宽度 | 证据从哪里来 |
|---|---|---|
| `a` | 1 字节 | `sizeof a` |
| `a + 1` | 4 字节 | `sizeof(a + 1)` |
| `a + a` | `int`，值为 240 | C 的 `IS_INT` 和 C++ 的 `std::is_same_v` 检查整个表达式，都得到 1 |
| `u * u` | `int`，值为 40000 | C 的 `IS_INT` 和 C++ 的 `std::is_same_v` 检查整个表达式，都得到 1 |

## 这些差别提醒了什么

::: warning
如果您把例子移到 `int` 只有 16 位的平台，能表示 200 的 `int` 未必能表示 40000。有符号乘法越界就有了未定义行为，不能拿这里的输出做预期。咱们只在本机运行了这组乘法。
:::

您读到 `long result = u * u` 时，不妨把右边的乘法单独圈出来看。左边的 `long` 管的是积往哪里存。如果希望乘法本身用更宽的类型，就在乘号的某一边做转换，比如把这里的 `u * u` 写成 `static_cast<long>(u) * u`。

## 参考

- [cppreference：隐式转换中的整型提升](https://cppreference.cn/cpp/language/implicit_cast)
- [cppreference：算术运算符和溢出](https://cppreference.cn/cpp/language/operator_arithmetic)
