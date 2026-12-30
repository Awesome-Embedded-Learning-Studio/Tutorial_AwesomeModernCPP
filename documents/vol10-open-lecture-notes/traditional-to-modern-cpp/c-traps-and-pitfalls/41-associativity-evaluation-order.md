---
title: "从左结合对调用顺序：2 个实参，GCC 打出 GF，Clang 打出 FG"
description: "把返回值和调用痕迹放在同一行。两家都算出 8 减 3 再减 2 等于 3，传给函数时字母的顺序却不同，C++17 的流插入又有单独的规定。"
chapter: 17
order: 41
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
  - "同一段 K&R 老程序，交给五个 C 标准档：谁删了什么，谁换了意思"
cpp_standard: [17]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 从左结合对调用顺序：2 个实参，GCC 打出 GF，Clang 打出 FG

这一篇是重读经典 C 系列的第四十一案，写给见到 `f() + g()` 就从左往右单步跟进去的您。假如您眼下的编译器刚好也是这样走的，能不能据此把函数间的依赖写进表达式？咱们给两个函数各留个记号。

## 怎么做这个实验

配套代码放在了 `code/volumn_codes/traditional-to-modern-cpp/41-associativity-evaluation-order/`。您在目录里跑 `./run.sh`，脚本会把 `calls.c` 当作两种语言的源码，分别按 C17 和 C++17 的规则编译。咱们用的编译器是 GCC 16.2.1 和 Clang 23.1.7，两边都选了 `-O0`。`c01_conflict.c` 里有两处修改同一变量的自增，咱们只取诊断而不执行。

## 连着两个减号，三个操作数怎样分组

咱们让 `f` 打印 F 并返回 8，`g` 打印的是 G 并返回 3，而 `h` 打印 H 并返回 2。函数体里用的是 `putchar`，您从字母出现的位置就能看出函数执行到打印这一步的次序。计算和打印答案分成了两句：

```c
int sum = f() + g();
printf(" sum=%d\n", sum);
int d = f() - g() - h();
printf(" diff=%d\n", d);
```

四回都看到了 `FG sum=11` 和 `FGH diff=3`。减法的结合方向是从左往右，所以咱们写下的式子按 `(f() - g()) - h()` 计算。即便 `h` 很早就把 2 算好了，它仍然是第二个减号右边的数，您不能因此把式子改读成 `f() - (g() - h())`。

## 把两个调用放进参数表

调用 `pair(f(), g())` 时咱们只让被调函数打印收到的两个参数。咱们用 GCC 编译 C 和 C++ 两个版本，得到的都是 `GF pair=8,3`。换成 Clang 编译同样的源码，两版印出的都是 `FG pair=8,3`。您看，`g` 在前面打印了 G，也没把返回的 3 交给第一个形参。参数的位置由源码决定，而实参的求值次序在这里并没有指定。

咱们在 C++ 版里调完 `pair`，又单独写了一句。调用的仍是 `f()` 和 `g()`，这回咱们把它们的返回值写进输出流。您猜 `g` 还能赶在 `f` 的返回值印出来之前写出 G 吗？

```cpp
std::cout << f() << g() << '\n';
```

两边都印了 `F8G3`。请您留意中间的 8，它出现在了 F 和 G 之间，表明左侧的插入操作已经把 8 写出去了。C++17 起 `<<` 要求左操作数的求值排在右操作数前面，按运算符写法调用的重载也照这个顺序走。普通的 `+` 可没有这项保证。

## 一张表

| 源码 | GCC 的记录 | Clang 的记录 | 哪一点能从语言规则推出 |
|---|---|---|---|
| `f() + g()` | `FG sum=11` | `FG sum=11` | 和为 11，字母顺序没指定 |
| `f() - g() - h()` | `FGH diff=3` | `FGH diff=3` | 两个减号从左结合 |
| `pair(f(), g())` | `GF pair=8,3` | `FG pair=8,3` | 形参按位置接收 8 和 3 |
| C++17 的流插入 | `F8G3` | `F8G3` | 左边的插入完成后才轮到 `g()` |

## 这些差别提醒了什么

::: warning
您不能把 `i++ + i++` 理解为编译器可以任选一种顺序。加号两边对同一个 `i` 的两次修改没有定序，所以在 C17 和 C++17 里都属于未定义行为。咱们把两句警告的正文摘了出来，上面是 GCC 的 `-Wsequence-point`，下面是 Clang 的诊断：

```text
operation on 'i' may be undefined
multiple unsequenced modifications to 'i'
```

:::

如果 `g` 要读 `f` 刚写完的配置，咱们就让 `int x = f()` 单独占一句，下一句再取 `g()` 的结果。即使您给加法多套几层括号，也改变不了函数间的依赖。

## 参考

- [cppreference：C 的求值顺序和序列点](https://cppreference.cn/c/language/eval_order)
- [cppreference：C++ 的求值顺序，含 C++17 增补的规则](https://cppreference.cn/cpp/language/eval_order)
