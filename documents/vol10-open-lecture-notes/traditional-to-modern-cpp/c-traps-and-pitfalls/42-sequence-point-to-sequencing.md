---
title: "C 的序列点对 C++17 的赋值：i 回到 1，写入的却是下标 2"
description: "用分句的 C17 代码给两处自增做对照。C++17 直接赋值打印 self=1 和 a=9,9,1，GCC 仍然警告，Clang 的两处警告消失了。"
chapter: 17
order: 42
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
  - "从左结合对调用顺序：2 个实参，GCC 打出 GF，Clang 打出 FG"
cpp_standard: [11, 14, 17]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# C 的序列点对 C++17 的赋值：i 回到 1，写入的却是下标 2

这一篇是重读经典 C 系列的第四十二案，写给把 C 函数改成 C++ 后发现编译器少报了两处警告的您。咱们把同一个 `i++` 放到赋值号右边，左边的写法分别是 `i` 和 `a[i]`。

## 怎么做这个实验

配套代码放在了 `code/volumn_codes/traditional-to-modern-cpp/42-sequence-point-to-sequencing/`。咱们在 `c01_self.c` 和 `c02_index.c` 里各放了一个表达式。`run.sh` 按 GCC 16.2.1、Clang 23.1.7 的顺序检查 C17、C++11、C++14 和 C++17。咱们还把 `steps.c` 编成了两个程序。C 版把自增和赋值分成了两句，而 C++ 版只在刚才列出的最后一档直接赋值。两版运行的都是有定义的写法，结果交给了 `diff` 核对。

## 让 C 的两次修改隔开一句

咱们让 `i` 从 1 起步。请您读到第一行的分号就停一下，看看 `old` 和 `i` 各存了什么值：

```c
int old = i++;
i = old;
```

`old` 拿到了 1，`i` 增到了 2。咱们停下来的地方正好在两个完整表达式之间，这里就有一个 C 书里说的序列点。等您开始执行下一句时，自增带来的修改已经完成了。咱们又把 1 写回了 `i`，所以打印出来的是 `self=1`。

要是您把两句合成 `i = i++`，中间的序列点就没有了。在 C17 的规则下，自增和赋值都修改了 `i`，而这两次修改没有定序，所以行为未定义。C++11、C++14 对这个例子的判定也一样。

如果您换成 `a[i] = i++`，赋值要写的已经是数组元素了，怎么还有问题？选元素的时候得读 `i`。按 C17 的规则，左边的读和右边自增造成的写没有定序，所以读写同样会冲突。Clang 的两句警告用了不同的词：

```text
warning: multiple unsequenced modifications to 'i' [-Wunsequenced]
warning: unsequenced modification and access to 'i' [-Wunsequenced]
```

## C++17 规定了哪一边在前

C++17 把赋值右操作数的求值排在左操作数之前。这里的求值也包括自增引起的修改。咱们看 `i = i++` 的右边：它留下旧值 1，同时把 `i` 改成了 2，轮到赋值时又写回了旧值。

咱们让 `i` 重新从 1 起步，把数组填成了 `{9, 9, 9}`。`steps.c` 里有一段这样的条件编译：

```c
#ifdef DIRECT
    a[i] = i++;
#else
    old = i++;
    a[i] = old;
#endif
```

咱们只给 C++17 版定义了 `DIRECT`。这回旧值的去处变了：赋值时 `i` 已经增到了 2，所以用 `i` 选中的是 `a[2]`，写进去的是旧值 1。两份程序给出的结果相同：

```text
self=1
i=2 a=9,9,1
```

## 一张表

| 语言档 | `i = i++` | `a[i] = i++` | GCC / Clang 各有几个文件报警 |
|---|---|---|---|
| C17 | 未定义 | 未定义 | 2 / 2 |
| C++11、C++14 | 未定义 | 未定义 | 每档 2 / 2 |
| C++17 | 写回旧值 | 用新下标存旧值 | 2 / 0 |

## 这些差别提醒了什么

::: warning
您再读一遍 GCC 在 C++17 档给出的警告，留意里面的 `may`。下面摘的是警告正文：

```text
operation on 'i' may be undefined
```

`may` 表达的是一种可能，您还得核对编译用的语言和版本，不能只凭警告就把表里的末行改回未定义。
:::

如果您想给当前元素填上它自己的下标再移到下一个位置，咱们就写 `a[i] = i`，把 `++i` 放到单独的一句里。上面的 C++17 写法即使已经有了明确含义，写入的却是另一个位置。

## 参考

- [cppreference：C 的求值顺序和序列点](https://cppreference.cn/c/language/eval_order)
- [cppreference：C++ 的求值顺序，含 C++17 增补的规则](https://cppreference.cn/cpp/language/eval_order)
