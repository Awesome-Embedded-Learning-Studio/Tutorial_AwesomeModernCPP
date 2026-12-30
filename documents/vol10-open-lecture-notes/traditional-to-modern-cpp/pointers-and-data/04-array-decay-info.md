---
title: "数组形参对数组引用：20 字节进了函数，怎么有一边只剩 8"
description: "同一个 int[5] 分别传给数组形参和数组引用。sizeof 得到 8 和 20，std::size 能数出 5，std::extent 遇到引用还得去掉引用再查。"
chapter: 17
order: 4
difficulty: intermediate
platform: host
reading_time_minutes: 7
tags:
  - host
  - cpp-modern
  - intermediate
  - array
  - 模板
prerequisites:
  - "卷一·ch04: 指针基础"
related:
  - "void* 对函数模板：同为 4 字节，交换后计数变成了 1069547520"
cpp_standard: [17]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 数组形参对数组引用：20 字节进了函数，怎么有一边只剩 8

这一篇是重读经典 C 系列的第四案，写给在函数内用 `sizeof a / sizeof a[0]` 数过元素的您。咱们在调用处明明数到了五个，怎么把计算挪进函数，连分子都换了？这回请您试写一个接收数组的函数，看看在哪里还拿得到数组的长度。

## 怎么做这个实验

配套代码放在了 `code/volumn_codes/traditional-to-modern-cpp/04-array-decay-info/`。咱们在 x86_64 上跑 `./run.sh`，用 GCC 16.2.1 的 C17 档编 `array.c`，用它的 C++17 档编 `extent.cpp`。两边都故意对写成数组的形参用了 `sizeof`，所以您会看到 `-Wsizeof-array-argument` 警告。等您读到下面的数字，再回头看警告指的是哪个形参。

## C 传进去的是哪个类型

```c
static void f(int a[])
{
    printf("C parameter: bytes=%zu\n", sizeof a);
}
```

咱们在调用处定义了 `int a[5] = {1, 2, 3, 4, 5}`，印完大小就调了 `f(a)`。同一个拼法 `sizeof a` 在两个地方给出了不同的结果：

```text
C caller: bytes=20 element=4
C parameter: bytes=8
```

外面的 `a` 是数组，`sizeof` 量的是整个数组。函数声明里的 `int a[]` 会调整成 `int* a`，调用时数组又能转换成指向首元素的指针。进了函数 `a[0]` 还能读，所以您光看下标很难发现形参已经换了类型。可 `sizeof a` 现在量的是指针，咱们在本机量到的是 `8` 字节。

::: warning 把指针的大小除以元素大小也能整除
拿输出里的 `8` 除以 `4` 恰好得 `2`。如果您把商当成了长度，循环照样能读到开头的两个元素，后面的数据却压根没处理。换一台指针大小不同的电脑，您算出来的商还可能变。
:::

## C++ 给数组加上引用以后

配套里保留了 `adjusted(int a[])`，函数体还放了 `static_assert(std::is_same_v<decltype(a), int*>)`，让编译器核对形参的类型。再请您看另一个函数，括号把 `&a` 圈了起来，所以 `a` 引用的是整个数组：

```cpp
void f(int (&a)[5])
{
    using Array = std::remove_reference_t<decltype(a)>;
    std::printf("reference: bytes=%zu size=%zu raw_extent=%zu extent=%zu\n",
                sizeof a, std::size(a), std::extent_v<decltype(a)>, std::extent_v<Array>);
}
```

```text
caller: bytes=20 size=5 extent=5
pointer: bytes=8 extent=0
reference: bytes=20 size=5 raw_extent=0 extent=5
```

有意思的是，引用版一行里居然同时出了 `5` 和 `0`。`std::size(a)` 收到的是表达式，C++17 给内建数组提供的重载能从数组引用推得元素个数。`std::extent_v<T>` 问的却是类型 `T` 的某一维有多长。您直接塞 `decltype(a)` 进去，交过去的是 `int (&)[5]`，它是引用类型而非数组类型，所以查出来的是 `0`。拿掉引用以后留下了 `int[5]`，咱们才得到 `5`。

那指针版的 `0` 也能这么救回来吗？您把 `int*` 交给同样的 `std::remove_reference_t`，得到的仍然是 `int*`。咱们让脚本打开 `SIZE_POINTER`，试着在函数里调了 `std::size(a)`，G++ 给出的诊断里有这么一句：

```text
no matching function for call to 'size(int*&)'
```

您去掉引用能找回原来的数组类型，可这里的形参已经是指针了，类型里没有数组的长度。

## 一张表

| 咱们在哪里查 | `sizeof a` | `std::size(a)` | `std::extent_v<decltype(a)>` |
| --- | --- | --- | --- |
| C++ 调用处的数组 | 20 字节 | 5 | 5 |
| `adjusted(int a[])` 里 | 8 字节 | 编不过 | 0 |
| `f(int (&a)[5])` 里 | 20 字节 | 5 | 0，去掉引用后为 5 |

## 试写：换个长度还要改函数吗

脚本还试了 `int b[4]{}`，把它传给 `f` 得到的是数组界限不匹配的错误。现在请您另写一个 `count_of`，把写在方括号里的常数换成可以推导的模板参数。调用处只传数组就够了，用不着另报数组的长度。您能让 `count_of(a)` 和 `count_of(b)` 都用在 `static_assert` 里吗？再传 `a + 0` 看看编译器的反应。

## 这些差别提醒了什么

您读老函数时，如果碰到里面算了 `sizeof a`，可以回头看看 `a` 的声明是在函数体内，还是在函数的参数表里。碰到需要截取一段数组交给别人算的情况，原数组的长度就不是您想要的长度了。下一案咱们只取中间几个元素，看看函数怎么知道该停在哪里。

## 参考

- [cppreference：数组到指针的转换](https://en.cppreference.com/w/cpp/language/array.html)，对照数组引用的例子。
- [cppreference：std::size](https://en.cppreference.com/w/cpp/iterator/size.html) 和 [std::extent](https://en.cppreference.com/w/cpp/types/extent.html)，一个接收实参，另一个查询类型。
