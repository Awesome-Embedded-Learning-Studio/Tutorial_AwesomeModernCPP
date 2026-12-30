---
title: "指针加长度对 std::span：3 个区间逐段比，两版的和都一致，下标 3 却出了子区间"
description: "空区间、中间 3 项和完整数组分别求得 0、9、15。C++20 的下标通过语法检查，改用 C++26 的 at(3) 才捕获到越界异常。"
chapter: 17
order: 5
difficulty: intermediate
platform: host
reading_time_minutes: 7
tags:
  - host
  - cpp-modern
  - intermediate
  - span
  - 内存安全
prerequisites:
  - "卷一·ch04: 指针基础"
related:
  - "数组形参对数组引用：20 字节进了函数，怎么有一边只剩 8"
cpp_standard: [20]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 指针加长度对 std::span：3 个区间逐段比，两版的和都一致，下标 3 却出了子区间

这一篇是重读经典 C 系列的第五案，写给想把接口里的 `int* p, size_t n` 换成 `std::span<int>` 的您。咱们拿一排读数的中间三项来求和，右手边明明还有数组里的另一个数，函数能接着读吗？您也可以试写一版，把求和换成对读数的修改，看看改的是哪几个元素。

## 怎么做这个实验

配套代码放在了 `code/volumn_codes/traditional-to-modern-cpp/05-pointer-len-to-span/`，您可以在目录里跑 `./run.sh`。咱们用 GCC 16.2.1 的 C17 档编 `sum.c`，用它的 C++20 档编 `view.cpp`。脚本只对越界的下标表达式做语法检查，您不会看到它实际执行的结果。脚本末尾还要检查标准库的 C++26 档能不能用 `span::at`，支持的话就多跑一回带检查的访问。

## C 版在调用处决定从哪里算到哪里

```c
static int f(int* p, size_t n)
{
    int sum = 0;
    for (size_t i = 0; i < n; ++i) sum += p[i];
    return sum;
}
```

咱们用的数组是 `{1, 2, 3, 4, 5}`。传 `NULL, 0` 的时候，函数连循环体都没进就返回了。换成 `a + 1, 3` 后咱们从 `2` 加到了 `4`。而 `a, 5` 算的是整排，三个结果都在下面的输出里：

```text
C: empty=0 middle=9 all=15
```

您要是把 `a + 1` 后面的 `3` 写成 `4`，循环仍在原数组的范围内，可末尾的 `5` 也让您算进去了。咱们光查指针有没有越过原数组，查不出多算了哪一项。

## C++20 把选好的区间交给函数

咱们用 `std::span<int>` 借用中间那段连续的 `int`。您在函数里调用 `s.size()`，运行时就能查到借了几个元素。要是您只想把它们加起来，直接遍历传进来的范围就行了：

```cpp
int f(std::span<int> s)
{
    int sum = 0;
    for (int value : s) sum += value;
    return sum;
}
```

调用方用数组初始化了 `std::span<int> all = a`，接着写的是 `auto middle = all.subspan(1, 3)`。括号里的 `1` 是起点相对开头的偏移，`3` 是要取的元素个数。咱们把 `f({})`、`f(middle)` 和 `f(a)` 的结果印在一起，又把子区间末尾和它旁边的数印了出来：

```text
span: empty=0 middle=9 all=15
middle: size=3 last=4 next_in_array=5
```

`middle[2]` 读到原数组的 `a[3]`。您要是往后挪一步，按原数组的下标取 `a[4]` 能读到 `5`，可按子区间写 `middle[3]` 就已经超过了它的范围。两种写法差在您向哪个范围要元素。

## 下标和 at 各管到哪儿

```text
BAD_INDEX: accepted (not executed)
CHECK_AT: rejected
```

第一行是 G++ 接受了 `middle[3]` 的写法。请您留意第二行报错的原因。C++20 档的 `middle.at(3)` 编不过，因为这个版本的 `span` 没有 `at` 成员。咱们在同一套库上改用 C++26 档，保留相同的 `middle` 和下标，程序在 `catch (const std::out_of_range&)` 里印了：

```text
at(3): out_of_range
```

::: warning 别用能不能编过来判断下标合不合法
C++20 的 `span::operator[]` 要求下标小于 `size()`，越界就成了未定义行为，您不能指望它抛出异常。标准库的调试配置可以另加断言。要在 C++20 处理外面传来的下标，咱们得在访问前自己检查它。
:::

## 一张表

| 交给求和函数的范围 | C17 调用 | C++20 调用 | 两版的和 |
| --- | --- | --- | --- |
| 空的范围 | `f(NULL, 0)` | `f({})` | 0 |
| 从 2 算到 4 | `f(a + 1, 3)` | `f(middle)` | 9 |
| 整个数组 | `f(a, 5)` | `f(a)` | 15 |

## 试写：只给选中的读数加一

请您写两版 `increment`，一版的形参是指针和长度，另一版的形参是 `std::span<int>`。每回都从原来的数组开始，调用后把整排的读数印出来。传空区间时数组里的值应该都不变，而只改中间一段时头尾应该保留原值。如果您沿用求和函数里 `for (int value : s)` 的写法，改完再看数组里的数，您觉得哪一个变量真的加了一？

## 这些差别提醒了什么

咱们选好 `middle` 以后，求和与修改用的就是同一个区间，省去了每处调用都重写起点和长度的麻烦。可 `subspan` 也得由您给出正确的范围，而且它借来的元素仍归原数组所有。咱们按值返回的和可以独立保存。要是您在数组销毁后还想用改过的读数，就得在销毁前复制您要保留的元素，视图里并没有元素的副本。

## 参考

- [cppreference：std::span](https://en.cppreference.com/w/cpp/container/span.html)，看动态长度的视图能借用什么。
- [cppreference：operator[]](https://en.cppreference.com/w/cpp/container/span/operator_at.html) 和 [C++26 的 at](https://en.cppreference.com/w/cpp/container/span/at.html)，分别核对下标要求和异常。
