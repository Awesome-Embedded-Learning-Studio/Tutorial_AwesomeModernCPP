---
title: "内置比较对 std::cmp_less：同一个负数，4 组输入里有 2 组改了答案"
description: "把 -1 和 1u、UINT_MAX 分别比较。内置小于号把 -1 换成了 4294967295，C 的短路判断和 C++20 的 std::cmp_less 都保留了负数的大小关系。"
chapter: 17
order: 39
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
  - "小整数对运算结果：1 字节的两个数相乘，积是 4 字节的 int"
cpp_standard: [17, 20]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 内置比较对 std::cmp_less：同一个负数，4 组输入里有 2 组改了答案

这一篇是重读经典 C 系列的第三十九案。您用 `index < count` 检查下标时，遇到负数会怎么判断？假如 `index` 的值是 -1，`count` 是无符号的 1，您想比较的是数学上的大小，还是想判断下标能不能用？咱们把两个问题分开看。

## 怎么做这个实验

配套代码放在了 `code/volumn_codes/traditional-to-modern-cpp/39-signed-unsigned-cmp/`。咱们给 `cmp.c` 和 `cmp.cpp` 里的比较函数传相同的值，左边的类型是 `int`，右边的类型是 `unsigned int`。您在目录里跑 `./run.sh`，脚本用的是 GCC 16.2.1。C17 和 C++20 两档都打开了 `-Wsign-compare`，脚本还会逐行核对两边的输出。另一个文件 `c01_old.cpp` 只用来检查 C++17 档下的声明。

## 小于号把 -1 和谁比了

咱们给 `x` 选的类型是 `int`，而 `y` 的类型是 `unsigned int`。转换后的 `x` 单独印在 `as_unsigned` 后面，`raw` 则保留原来的 `x < y`。两个编译器驱动都在比较的位置给出了警告：

```text
warning: comparison of integer expressions of different signedness: 'int' and 'unsigned int' [-Wsign-compare]
```

咱们把 `-1` 传进去后得到了下面两行：

```text
-1 1 as_unsigned=4294967295 raw=0 fixed=1
-1 4294967295 as_unsigned=4294967295 raw=0 fixed=1
```

咱们比较的 `int` 和 `unsigned int` 正好是一对，前者带符号而后者不带。标准给每个整数类型都排了转换等级，互相对应的有符号和无符号类型排在同一级。咱们这里的两种类型同级，比较时就都用了 `unsigned int`。这样选出两边共用的类型，是通常算术转换的一部分。原来的 `-1` 也就转成了 `UINT_MAX`，也就是 `unsigned int` 能表示的最大值。您看第二行，转换过后左右相等了，小于号当然给 0。原来存的负数没变，变的是比较时用的值。

## C 的短路判断，C++ 的库函数

咱们在 C 里给 `fixed` 写的是：

```c
x < 0 || (unsigned)x < y
```

如果 `x` 的值为负，左边的判断已经为真，右边就不用算了。否则 `x` 落在本例的 `unsigned int` 能表示的范围里，转换不会改变它的数值。您要是把参数换成了比 `unsigned` 更宽的有符号类型，还得重新核对转换后的范围。

C++20 在 `<utility>` 里给了 `std::cmp_less(x, y)`，咱们把它填到同一个位置，两边的输出完全相同。只把包含头文件和调用的那两行交给 C++17，G++ 在 `c01_old.cpp` 报的是：

```text
error: 'cmp_less' is not a member of 'std'
```

## 一张表

| `x` | `y` | 直接用 `<` | C 的短路写法 | C++20 的 `cmp_less` |
|---:|---:|---:|---:|---:|
| -1 | 1 | 0 | 1 | 1 |
| -1 | 4294967295 | 0 | 1 | 1 |
| 0 | 0 | 0 | 0 | 0 |
| 2147483647 | 4294967295 | 1 | 1 | 1 |

咱们用后两行检查两边相等时的结果和大正数的比较。请您留意末行：如果为了去掉警告就把 `y` 强转成 `int`，本机的 `int` 连右边这个数都装不下。

## 这些差别提醒了什么

::: warning
如果您要检查的是数组下标，`std::cmp_less(-1, 1u)` 返回了真也只说明它小于上界。咱们还得检查下界的条件 `index >= 0`，否则负下标就有了通过检查的机会。
:::

咱们读旧接口时会查一下它有没有把负数留作错误码。如果接口确实用了负数报错，就在拿到返回值的地方处理错误，别等它转成了无符号数才去找原来的负号。

## 参考

- [cppreference：C++20 的整数比较函数](https://cppreference.cn/cpp/utility/intcmp)
- [cppreference：整数转换](https://cppreference.cn/cpp/language/implicit_cast)
