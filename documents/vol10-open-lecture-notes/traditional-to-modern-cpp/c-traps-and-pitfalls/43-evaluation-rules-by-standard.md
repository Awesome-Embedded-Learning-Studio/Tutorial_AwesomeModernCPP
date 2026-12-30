---
title: "标准规定对编译诊断：5 个表达式换 4 档，Clang 只撤掉 2 行警告"
description: "把赋值、下标、实参、加法和逗号分别交给 C++14 到 C++23。C++17 改了其中 3 行的语义，GCC 的警告矩阵却一格没变。"
chapter: 17
order: 43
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
  - "C 的序列点对 C++17 的赋值：i 回到 1，写入的却是下标 2"
cpp_standard: [14, 17, 20, 23]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 标准规定对编译诊断：5 个表达式换 4 档，Clang 只撤掉 2 行警告

这一篇是重读经典 C 系列的第四十三案，写给要在项目里把 `-std=c++14` 换成更新标准的您。把旧版本的警告和新版本一比，少了几行，能不能就拿这个数当作语言规则的改动数？

## 怎么做这个实验

配套代码放在了 `code/volumn_codes/traditional-to-modern-cpp/43-evaluation-rules-by-standard/`。您在目录里跑 `./run.sh`，检查的文件从 `c01_assign.cpp` 排到 `c05_comma.cpp`。每个文件都换了四档语言标准。咱们只让编译器检查语法和语义，用的选项是：

```text
-Wall -Wsequence-point -fsyntax-only
```

GCC 16.2.1 和 Clang 23.1.7 的结果各占 20 个格子。咱们还用 `control.c` 做了 C17 和 C++14 的运行对照，实际执行的只有里面的逗号表达式。

## 各版标准对求值次序有什么规定

咱们让每一行的 `i` 都独立地从 1 起步，数组也留够了空间。`sink` 的两个 `int` 形参都按值接收实参。下表里的逗号运算符是内置的，而 `sink` 的实参之间用的是分隔符。咱们按 cppreference 的求值顺序页填写各格，把编译器实际给出的诊断留到后面单独比较。

| 表达式 | C++14 | C++17 | C++20 | C++23 |
|---|---|---|---|---|
| `i = i++` | 未定义 | `i` 为 1 | `i` 为 1 | `i` 为 1 |
| `a[i] = i++` | 未定义 | `a[2]` 得 1 | `a[2]` 得 1 | `a[2]` 得 1 |
| `sink(i++, i++)` | 未定义 | 次序未指定 | 次序未指定 | 次序未指定 |
| `i++ + i++` | 未定义 | 未定义 | 未定义 | 未定义 |
| `(i++, i++)` | 得 2 | 得 2 | 得 2 | 得 2 |

前两行在[自增后写回变量和按下标赋值的实验](42-sequence-point-to-sequencing.md)里跑过了。咱们看第三行：从 C++17 起，一个形参初始化涉及的求值和副作用都要做完，才能开始另一个形参的初始化。不过标准没有指定哪个形参排在前面，所以 `sink` 可能收到 `(1, 2)` 或 `(2, 1)`。咱们按规则推导出了两组可能的值，脚本里没有这个函数的运行结果。

第四行的加号不管两边的次序，所以两个自增仍然冲突。末行的内置逗号却让左边执行完才轮到右边，所以右边取到的旧值是 2，随后 `i` 到了 3。咱们在 `control.c` 里把表达式的值和变量的值一起印了出来：

```text
comma=2 i=3
```

## 两家编译器各自报了什么

脚本把有警告的格子写成 `warn`，没有的写成 `ok`。咱们把同一个文件的两次检查并排放，每格左边是 GCC 的结果，右边是 Clang 的结果。您要找 C++14 档的首句警告，可以看脚本输出的行尾。咱们检查逗号表达式时没收到警告，所以两边的末行都只列出了检查结果。

| 文件 | C++14 | C++17 | C++20 | C++23 |
|---|---|---|---|---|
| `c01_assign.cpp` | warn / warn | warn / ok | warn / ok | warn / ok |
| `c02_store.cpp` | warn / warn | warn / ok | warn / ok | warn / ok |
| `c03_pair.cpp` | warn / warn | warn / warn | warn / warn | warn / warn |
| `c04_sum.cpp` | warn / warn | warn / warn | warn / warn | warn / warn |
| `c05_comma.cpp` | ok / ok | ok / ok | ok / ok | ok / ok |

请您把第三行和第四行放在一起读。两份源码分别写的是：

```cpp
void sink(int, int);
void pair(int i) { sink(i++, i++); }
int sum(int i) { return i++ + i++; }
```

请您从 C++14 那一列往右读。咱们摘出起始列里两个文件共有的警告正文，头一行是 Clang 的，下一行是 GCC 的：

```text
multiple unsequenced modifications to 'i'
operation on 'i' may be undefined
```

请您回到诊断表，从刚才的标准档往右看一列。传实参和做加法的两个文件仍然都标了 `warn`，可您对照上面的语义表就会发现，仍然属于未定义行为的只有加法。

## 这些差别提醒了什么

::: warning
`ok` 只说明咱们编译时没收到警告，而 `warn` 也不表示编译失败。您要是给命令另加 `-Werror`，就把项目是否接受警告这个条件也带进实验里了。
:::

咱们维护跨版本的代码时，还得问 `sink` 的两个参数能不能交换。即使项目已经把最低要求提到了 C++17，若左参数必须拿到较小的数，您仍得用两句初始化把次序写出来。

## 参考

- [cppreference：C 的求值顺序和序列点](https://cppreference.cn/c/language/eval_order)
- [cppreference：C++ 的求值顺序，含 C++17 增补的规则](https://cppreference.cn/cpp/language/eval_order)
