---
title: "宏常量对 constexpr 和 consteval：数组从 10 扩到 20，运行时参数传不过去"
description: "用 10 定长，拿 C++20 的立即函数把长度翻倍。给 constexpr 函数换两组命令行参数得到 2 和 4，再让 GDB 在 -g 与 -g3 下查找 N。"
chapter: 17
order: 45
difficulty: intermediate
platform: host
reading_time_minutes: 4
tags:
  - host
  - cpp-modern
  - intermediate
  - 基础
prerequisites:
  - "卷一·ch04: 指针基础"
related:
  - "平方宏对函数：答案都是 25，采样却从 1 次变成了 2 次"
cpp_standard: [11, 20]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 宏常量对 constexpr 和 consteval：数组从 10 扩到 20，运行时参数传不过去

这一篇是重读经典 C 系列的第四十五案，写给习惯用头文件里的宏定数组长度、想知道换成 `constexpr` 能多查出什么的您。咱们把长度固定为 10，再让函数算出两倍的长度，看看哪些地方需要编译时就有答案。

## 怎么做这个实验

配套代码放在了 `code/volumn_codes/traditional-to-modern-cpp/45-macro-constexpr-consteval/`。`run.sh` 用 GCC 16.2.1 的 C17 档编译 `macro.c`，而 C++20 档编译的是 `constant.cpp`，两边都开了 `-O0 -g`。文件名以 `c0` 开头的是两份反例。咱们在一个文件里试着给宏常量取地址，在另一个文件里把运行时参数传给了立即函数。为了比较 GDB 能查到哪些名字，脚本给 C 版多编了一份带 `-g3` 的程序。

## GDB 为什么有时找不到 N

咱们从 C 版里摘出宏定义和用它定长的数组声明：

```c
#define N 10
unsigned char buf[N];
```

脚本印出了 `macro=10`，可咱们在 `c02_address.c` 里试着取 `&N` 时，GCC 就报了下面这句：

```text
error: lvalue required as unary '&' operand
```

预处理后剩的是 `&10`。数字字面量有自己的类型，可写在 `#define` 后面的名字并没有声明一个对象。咱们换到 C++ 版，把 `N` 的定义和核对类型的断言放在一起读：

```cpp
constexpr int N = 10;
static_assert(std::is_same_v<decltype(N), const int>);
```

两份可执行文件都带了 `-g`。咱们在 GDB 里各试一次 `print N`，上面是 C 版的回答，下面是 C++ 版的回答：

```text
No symbol "N" in current context.
$1 = 10
```

GDB 找不到 C 版的 `N`，换个编译选项能查到宏的定义吗？咱们又用 `-g3` 编了一遍 C 文件，在 GDB 里用 `list` 定位到宏有效的源码位置，`info macro N` 真的列出了 `#define N 10`。所以调试器能不能查到宏，还跟编译器写进了哪些调试信息有关。

## 哪个翻倍函数能接 argc

```cpp
constexpr int twice(int n) { return n * 2; }
consteval int fixed(int n) { return n * 2; }
```

`constexpr` 函数从 C++11 起就能用了。咱们传给 `twice` 的 `argc` 是 `main` 收到的命令行参数个数。这里连程序名也算在了里面。咱们第二回运行时多带了一个参数，您看每行末尾的 `runtime`，那里印的是 `twice` 的返回值：

```text
array=10 wide=20 runtime=2
array=10 wide=20 runtime=4
```

`array` 印的是 `sizeof buf`，而 `wide` 印的是 `sizeof wide`。您在第二个数组的声明里能找到 `argc` 吗？

```cpp
unsigned char wide[fixed(N)];
```

咱们给 `fixed` 传的始终是 `N`，所以换了命令行参数也不会改变数组长度。C++20 的 `consteval` 把 `fixed` 声明为立即函数，这里从普通函数发起的调用必须能作为常量表达式求值。

要是您把实参换成运行时才知道的值呢？咱们试着传入普通函数 `run(int n)` 收到的 `n`，G++ 在 `c01_runtime.cpp` 拒绝了它：

```text
error: call to consteval function 'fixed(n)' is not a constant expression
```

## 一张表

| 写法 | 咱们拿它做了什么 | 实测结果 |
|---|---|---|
| `#define N 10` | 在数组声明里替换文本 | 长度为 10，不能对 10 取地址 |
| `constexpr int N = 10` | 给数组和立即函数提供常量 | 类型为 `const int` |
| `constexpr` 函数 | 把 `argc` 翻倍 | 两回分别得到 2 和 4 |
| `consteval` 函数 | 把 `N` 翻倍 | 长度为 20，普通形参被拒绝 |

## 这些差别提醒了什么

::: warning
即使您能用 GDB 印出常量值，也不能据此断定可执行文件里一定给它留了独立的存储位置。这里咱们只检查了 `-O0` 下的调试信息。
:::

如果您只是想让数组长度用一个有类型的名字，`constexpr` 变量就够用了。如果翻倍的算法还得处理运行时输入，咱们会保留 `twice`。如果您希望接口本身就拒绝运行时参数，咱们才会选 `consteval`。

## 参考

- [cppreference：constexpr 变量和函数](https://cppreference.cn/cpp/language/constexpr)
- [cppreference：C++20 的立即函数](https://cppreference.cn/cpp/language/consteval)
