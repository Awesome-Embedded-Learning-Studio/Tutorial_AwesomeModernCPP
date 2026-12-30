---
title: "整数溢出对窄化：同样多了 1，UBSan 只报了加法"
description: "用 GCC 的 -Wconversion、UBSan 和 Microsoft GSL 4.2.0 分别检查加法与转换。2147483648 作为 long 能算出来，转成 int 时 gsl::narrow 抛出了异常。"
chapter: 17
order: 40
difficulty: intermediate
platform: host
reading_time_minutes: 7
tags:
  - host
  - cpp-modern
  - intermediate
  - 类型安全
prerequisites:
  - "卷一·ch04: 指针基础"
related:
  - "内置比较对 std::cmp_less：同一个负数，4 组输入里有 2 组改了答案"
cpp_standard: [20]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 整数溢出对窄化：同样多了 1，UBSan 只报了加法

这一篇是重读经典 C 系列的第四十案。您要是开了 `-fsanitize=undefined`，见过 `signed integer overflow` 的提示，能指望这个选项也查出类型转换时丢掉的值吗？咱们把 1 加在不同宽度的数上，看看出错的是加法本身，还是把结果存进变量时的类型转换。

## 怎么做这个实验

配套代码放在了 `code/volumn_codes/traditional-to-modern-cpp/40-overflow-vs-narrowing/`。咱们在 x86-64 Linux 上跑 `./run.sh`，把 `arithmetic.c` 按 C17 和 C++20 各编了一遍。下面是咱们给 GCC 16.2.1 的选项：

```text
-O0 -Wconversion -fsanitize=undefined -fno-sanitize-recover=undefined
```

咱们用 `-Wconversion` 看转换时的警告，后两个选项则打开了运行时检查。要是检查发现了有符号溢出，程序就会停在出错的地方。对 `c01_list.cpp` 只看编译器的诊断，而 `checked.cpp` 用实际输入检查取值范围。

## 加法在哪个类型里做

咱们让 `top` 取 `int` 的最大值 `INT_MAX`，而 `cap` 取的是 `unsigned int` 的最大值 `UINT_MAX`。两个变量都加了 `volatile`，方便您在运行时观察读入的数。您不带参数运行程序时，执行的是下面这段，打印部分只列出了实参：

```c
long input = (long)top + 1L;
int small = input;
// cap + 1u, input, small
```

```text
warning: conversion from 'long int' to 'int' may change value [-Wconversion]
wrap=0 input=2147483648 small=-2147483648
```

这里的 `long` 放得下 2147483648，所以加法本身没有越界。警告指向了 `small` 的初始化：从 `long` 转到 `int` 的过程中可能丢值。C17 和 C++20 在本机给出的 `small` 一样，不过咱们不能由此推断其他 C17 实现也会给出相同的超范围转换结果。

同一行里的 0 来自 `cap + 1u`。无符号加法按该类型的模数回绕，咱们没看到 UBSan 报错。UBSan 是编译器插进程序的一组运行时检查。脚本给程序多传了一个参数，单独走 `top + 1` 的分支，两种语言都停在了这里。去掉路径和行列号后的诊断如下：

```text
runtime error: signed integer overflow: 2147483647 + 1 cannot be represented in type 'int'
```

## 一份源码的警告，两个输入的判定

`int n{value}` 用了 C++ 的列表初始化。`value` 是传进函数的 `long`，即使您打算只传小数值，G++ 的 C++20 严格模式也不接受这个写法：

```text
error: narrowing conversion of 'value' from 'long int' to 'int' [-Wnarrowing]
```

> 您要复现带异常的输出，可以解压 Microsoft GSL 的 `v4.2.0` 源码，在配套目录里把头文件的位置告诉脚本：
>
> `GSL_INCLUDE=/绝对路径/GSL-4.2.0/include ./run.sh`
>
> 如果您看到脚本提示 `GSL absent`，说明包含 `<gsl/narrow>` 的试编译没通过。找不到头文件只是可能的原因之一。此时您只能核对标准库的 `in_range` 结果，看不到后面的转换结果或异常。

咱们换到 `checked.cpp`，这里的 `n` 是等着转换的 `long` 型输入。传进来的类型没变，光改数值就能让转换失败吗？咱们用 `std::in_range<int>(n)` 判断传入的值能不能装下，再让 `gsl::narrow<int>(n)` 做实际的转换：

```text
n=2147483647 in_range=1 narrow=2147483647
n=2147483648 in_range=0 narrowing_error
```

您看第二行末尾的 `narrowing_error`。咱们捕获了 `gsl::narrowing_error`，才印出了这个标记。两个输入的数值只差 1，源码里的类型从头到尾都没换过。

## 一张表

| 咱们查的地方 | 检查发生在什么时候 | 本机看到了什么 |
|---|---|---|
| `top + 1` | UBSan 在执行到加法时 | 有符号溢出，程序停止 |
| `cap + 1u` | 同一组运行时检查 | 得到 0，没有报告 |
| `int small = input` | 编译时的 `-Wconversion` | 警告可能丢值，仍生成程序 |
| `gsl::narrow<int>(n)` | 运行到转换时 | 一个成功，一个抛异常 |

## 这些差别提醒了什么

::: warning
如果您把 `top + 1` 填进 `gsl::narrow<long>` 的括号里，范围检查就来不及了。为了传参，程序就得算出已经超出 `int` 范围的和，而有符号溢出属于未定义行为。
:::

如果您在读长度计算的代码，可以沿着加号两侧找操作数的类型，再回到存长度的字段。本案把加法挪到更宽的 `long` 里解决了运算问题，写回原字段时仍要检查结果的范围。

## 参考

- [cppreference：无符号运算和有符号溢出](https://cppreference.cn/cpp/language/operator_arithmetic)
- [cppreference：C++20 的 in_range](https://cppreference.cn/cpp/utility/in_range)
- [Microsoft GSL v4.2.0 的 narrow 实现](https://github.com/microsoft/GSL/blob/v4.2.0/include/gsl/narrow)
