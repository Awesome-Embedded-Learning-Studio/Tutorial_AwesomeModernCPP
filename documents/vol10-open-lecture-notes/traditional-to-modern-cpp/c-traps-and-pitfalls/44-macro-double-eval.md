---
title: "平方宏对函数：答案都是 25，采样却从 1 次变成了 2 次"
description: "对同一个返回 5 的采样函数计数，平方宏调用了 2 次，C 的 inline 函数和 C++ 模板各调用了 1 次。带自增的版本只检查展开和诊断。"
chapter: 17
order: 44
difficulty: intermediate
platform: host
reading_time_minutes: 3
tags:
  - host
  - cpp-modern
  - intermediate
  - 模板
prerequisites:
  - "卷一·ch04: 指针基础"
related:
  - "标准规定对编译诊断：5 个表达式换 4 档，Clang 只撤掉 2 行警告"
cpp_standard: [17]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 平方宏对函数：答案都是 25，采样却从 1 次变成了 2 次

这一篇是重读经典 C 系列的第四十四案，写给正打算把一段采样代码塞进平方宏的您。咱们故意让采样函数每次都返回 5。如果您的测试只核对计算结果，几个版本都能通过同样的测试，可它们采样的次数却不同。

## 怎么做这个实验

配套代码放在了 `code/volumn_codes/traditional-to-modern-cpp/44-macro-double-eval/`。您在目录里执行 `./run.sh`，用的是 GCC 16.2.1。咱们把 `square.c` 按 C17 和 C++17 各跑了一遍。轮到检查自增的例子 `c01_increment.c` 时，咱们打开了 `-Wsequence-point`，只看编译器的诊断。为了看清宏替换了什么，咱们还用 `-E -P` 印出了预处理后的正文。

## 参数外面的括号保护了什么

咱们给参数和整个乘法都加了括号。如果传进来的是个加法表达式，乘号左右就会各自拿到一个完整的和。可要是传进来一处调用呢？

```c
#define SQUARE(x) ((x) * (x))
static int calls;
static int sample(void) {
    ++calls;
    return 5;
}
```

咱们把 `SQUARE(sample())` 展开，乘号的两边各有一个 `sample()`。计数写在了函数体里，两次普通函数调用的执行过程不会互相穿插。等到下一句的 `printf` 读取 `calls` 时，它们都已经执行完了。C17 和 C++17 给出的头一行相同：

```text
macro=25 calls=2
```

这也解释了为什么只检查 25 会漏掉问题。如果 `sample` 每回都从队列里取走一个新的元素，您原本打算求一次读数的平方，宏算出来的却可能是相邻两次读数的乘积。

## 把实参交给一个形参

下面是两个函数的写法，咱们把函数体放在一行里方便您对照。每回调用前咱们都把 `calls` 清零。

```cpp
static inline int square(int x) { return x * x; }
template<class T> T square_once(T x) { return x * x; }
```

咱们调用 `square(sample())` 时，形参 `x` 拿到的是采样函数返回的 5。乘法读了两回 `x`，读的都是同一个值，因而不必再调 `sample`。如果您以为是 `inline` 消除了重复采样，不妨看看实参和形参的关系：咱们只用一个实参初始化了一个形参。模板也是同样的读法。

## 一张表

| 调用处 | C17 的答案和次数 | C++17 的答案和次数 |
|---|---|---|
| `SQUARE(sample())` | 25，2 次 | 25，2 次 |
| `square(sample())` | 25，1 次 | 25，1 次 |
| `square_once(sample())` | C 版没有模板 | 25，1 次 |

## 这些差别提醒了什么

::: warning
您可别拿 `SQUARE(i++)` 来验证宏参数是不是求了 2 次值。咱们把预处理后的返回语句单独列出来：

```c
return ((i++) * (i++));
```

两个自增直接修改了同一个对象，而乘号两边没有定序，所以在 C17 和 C++17 下都属于未定义行为。咱们只看诊断，两边收到的 GCC 警告相同：

```text
warning: operation on 'i' may be undefined [-Wsequence-point]
```

:::

若您暂时不能改头文件里的宏，咱们就把采样的语句单独写成 `int reading = sample()`，下一句再把保存的读数交给 `SQUARE(reading)`。读老代码时您也可以看看宏展开后的样子，哪些调用值得加计数测试就清楚了。

## 参考

- [cppreference：函数式宏的实参替换](https://cppreference.cn/cpp/preprocessor/replace)
- [cppreference：C 的函数执行和定序](https://cppreference.cn/c/language/eval_order)
- [cppreference：C++ 的未定序修改](https://cppreference.cn/cpp/language/eval_order)
