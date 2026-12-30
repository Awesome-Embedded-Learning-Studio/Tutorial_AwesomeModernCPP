---
title: "给容器加 begin 和 end，为什么这回能排序了"
description: "Vec 的指针迭代器让可写的整数区间能用 std::sort、std::find 和 std::for_each。再用 concept 检查 push 表达式，比较约束不满足和缺少成员的诊断。"
chapter: 17
order: 29
difficulty: intermediate
platform: host
reading_time_minutes: 8
tags:
  - host
  - cpp-modern
  - intermediate
  - 容器
  - 模板
  - concepts
prerequisites:
  - "卷一·ch04: 指针基础"
related:
  - "从 void* 到模板容器：类型用错了怎么办，扩容失败了怎么办"
cpp_standard: [11, 20]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 给容器加 begin 和 end，为什么这回能排序了

这一篇是重读经典 C 系列的第二十九案。顺着《C专家编程》里指针和数组的话题，咱们接着拿[上一篇自己写的动态数组](28-container-evolution.md)做个 C++20 的实验。`Vec<T>` 用 `data_` 指向连续存放元素的数组，用 `size_` 记录已经放了多少个元素。咱们已经能用下标取出每个元素了，为什么直接调标准库的排序算法还编不过？

## 怎么做这个实验

配套代码放在了 `code/volumn_codes/traditional-to-modern-cpp/29-container-iterators-concepts/`，`no_iterators.cpp` 是没有迭代器的版本，`with_iterators.cpp` 是加了的。咱们在 Linux x86-64 上拿 `run.sh` 跑了两版，用的是 GCC 16.2.1，编译选项里加了 `-std=c++20`。

::: warning 这回的 Vec 简化了扩容的写法
上一篇咱们等临时容器里的元素都构造好了，才换掉原来的数组。您看这回两个文件里的 `grow()`，还没执行 `new T[cap_]` 就改了 `cap_`。要是分配失败了，`cap_` 记的容量就比实际的大，您可不能像上一篇那样直接重试。
:::

## 少了 begin 和 end，实参就写不成

`no_iterators.cpp` 的 `Vec<T>` 有 `push`、`operator[]`、`size`，咱们看着挺齐全。可咱们往 `Vec<int> v` 里放了 `3 1 2`，想排个序的时候就编不过了：

```cpp
std::sort(v.begin(), v.end());      // 编不过
```

咱们在脚本里用 `g++ -std=c++20 -fsyntax-only` 检查 `no_iterators.cpp`。您看输出的最后两行，脚本去掉了文件名和行列号，留下了从 `error:` 开始的完整报错：

```text
error: 'class Vec<int>' has no member named 'begin'
error: 'class Vec<int>' has no member named 'end'
```

咱们回头看调用的写法，传给 `std::sort` 的是两个迭代器。可编译器在处理实参的时候就发现 `v.begin()` 和 `v.end()` 都没法调用了。

## 加四个函数

咱们给 `with_iterators.cpp` 加了四个：

```cpp
T* begin() { return data_; }
T* end() { return data_ + size_; }
const T* begin() const { return data_; }
const T* end() const { return data_ + size_; }
```

这里咱们用指针当迭代器。容器不空的时候 `begin()` 指向首元素，`end()` 指向末元素之后的位置，您不能对它解引用。容器空了，两个位置就重合了。给只读容器用的重载返回 `const T*`，咱们可以读元素却不能通过它们改元素。

您看 `with_iterators.cpp` 里的 `main`，这回咱们换了一组数，从 5 到 1 倒着放进了 `v`：

```cpp
Vec<int> v;
for (int i = 5; i >= 1; --i) v.push(i);
std::sort(v.begin(), v.end());
auto it = std::find(v.begin(), v.end(), 3);
int sum = 0;
std::for_each(v.begin(), v.end(), [&](int x) { sum += x; });
```

咱们跑一下，排序后的输出是 `1 2 3 4 5`，下一行打印的是 `found 3 at index 2, sum=15`。

`Vec<int>` 的迭代器是 `int*`，裸指针满足随机访问迭代器的全部要求，`std::sort` 要的就是随机访问。可要是您换成了 `std::list`，它的双向迭代器能往前走、也能往后退，却没有指针那样的随机访问能力。咱们得改用链表自己的 `sort` 成员函数。

## Concepts：把接口约束写进类型

C++20 的 `concept` 给一组模板约束起了个名字。咱们在 `with_iterators.cpp` 里定义了两个：

```cpp
template <class C, class T>
concept Pushable = requires(C c, const T& v) { c.push(v); };

template <class C, class T>
concept Indexable = requires(C c, size_t i) { { c[i] } -> std::convertible_to<T&>; };
```

咱们看 `Pushable<C, T>`，编译器检查的是拿 `const T&` 传给 `c.push(v)` 能不能调用，允许符合要求的隐式转换。`Indexable` 另外检查了 `c[i]` 的结果能否转换成 `T&`。配套程序只用到了前者，您可以在 `main` 里加上 `static_assert(Indexable<Vec<int>, int>)` 再编译，咱们这里也通过了。

咱们用 `Pushable` 约束函数模板 `fill_with_words`：

```cpp
template <Pushable<std::string> C>
void fill_with_words(C& c) {
    c.push("alpha");
    c.push("beta");
}

Vec<std::string> s;
fill_with_words(s);                 // 编过:Vec<string> 能 push(const string&)
```

您在 `with_iterators.cpp` 的 `main` 里把 `fill_with_words(s)` 改成 `fill_with_words(v)`，传进去的就是刚才排过序的 `Vec<int>` 了。咱们用相同选项再编译，调用处的诊断里有 `no matching function for call to 'fill_with_words(Vec<int>&)'`，往下还能读到它给出的理由 `constraints not satisfied`。编译器指出不成立的是 `c.push(v)`，这里 `requires` 里的 `v` 指的是字符串参数。

咱们用 `static_assert` 在编译期验：

```cpp
static_assert(Pushable<Vec<int>, int>);
static_assert(!Pushable<Vec<int>, std::string>);   // Vec<int> 不能 push string
```

两条咱们都编过。`Vec<int>::push` 收的是 `const int&`，`std::string` 转 `int` 的隐式转换并不存在，所以 `Pushable<Vec<int>, std::string>` 是假。

## 选算法时还得看迭代器

您看，刚才缺 `begin` 报的是成员查找错误。等咱们真拿到了两个迭代器，还得对照算法的要求。下面列的是不用执行策略的常用重载：

```text
算法               要什么迭代器
std::find          输入迭代器(能 *、能 ++)
std::for_each      输入迭代器
std::sort          随机访问(能 +n、能 []、能比较)
std::accumulate    输入迭代器
std::distance      输入迭代器（随机访问时可直接相减）
```

表里只列了迭代器类别。比如您从只读的 `Vec<int>` 拿到 `const int*`，它照样能随机访问容器里的元素，咱们也能拿它查找。可排序得改动元素的次序，指向常量的指针就不够用了。

C++20 里咱们还能写 `std::ranges::sort(v)`，直接把容器传给了算法。它要求的是随机访问范围，迭代器还得支持排序所需的读写和比较。

## 一张表

```text
有什么                   能用什么
push、operator[]、size   自己的循环
可写的 int* 区间         本例的排序、查找和遍历
Pushable 约束            调用时筛掉不满足约束的候选
双向链表                 可用成员 sort，不能直接用 std::sort
```

咱们给 `Vec` 加了迭代器，排序算法就能沿着它们访问元素了。至于能往容器里放什么，您还得看 `push` 的参数类型。

## 这些差别提醒了什么

您要是给容器写迭代器，咱们不妨从具体的算法倒过来看。查找时咱们只读元素，排序却得重新安排元素的位置。光看 `begin` 和 `end` 的名字可看不出这些差别。

写函数模板的时候，咱们也只能指望约束检查写进去的那部分。这里检查的是能不能传字符串，函数体里用的却是字符串字面量。换成别的容器，您还得确认它能直接接受字面量。

## 参考

- [迭代器](https://en.cppreference.com/w/cpp/iterator) 介绍了不同的迭代器类别。
- [排序算法的约束](https://eel.is/c++draft/sort) 列出了 `random_access_range` 和 `sortable`。
- [约束与概念](https://en.cppreference.com/w/cpp/language/constraints) 解释了约束如何影响重载选择。
- [std::ranges](https://en.cppreference.com/w/cpp/ranges) 讲的是 C++20 的范围库，算法直接收容器。
