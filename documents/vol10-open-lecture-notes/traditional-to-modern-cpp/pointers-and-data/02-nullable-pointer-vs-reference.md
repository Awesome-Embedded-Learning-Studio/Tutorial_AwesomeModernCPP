---
title: "指针对引用：传 nullptr 有 1 个版本能过，省掉实参却有 2 个报错"
description: "给 41 加一，指针版和引用版都得 42。指针版用 1 行处理缺席，引用版没有这个分支，省略实参还要另看默认值。"
chapter: 17
order: 2
difficulty: intermediate
platform: host
reading_time_minutes: 4
tags:
  - host
  - cpp-modern
  - intermediate
  - 类型安全
  - 基础
prerequisites:
  - "卷一·ch04: 指针基础"
related:
  - "malloc 对 placement new：同一个地址上，42 和 73 中间能读什么"
cpp_standard: [17]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 指针对引用：传 nullptr 有 1 个版本能过，省掉实参却有 2 个报错

这一篇是重读经典 C 系列的第二案，写给正在把老接口里的 `int*` 换成 `int&` 的您。咱们有个函数，收到了计数器就给它加一，没收到的时候就返回 `-1`。要是调用方有地方写了 `f(NULL)`，另一个地方想写 `f()`，您能用同一个声明满足两边的要求吗？

## 怎么做这个实验

配套代码放在了 `code/volumn_codes/traditional-to-modern-cpp/02-nullable-pointer-vs-reference/`。咱们在目录里跑 `./run.sh`，用 GCC 16.2.1 的 C17 档编 `option.c`，用它的 C++17 档编 `binding.cpp`。C++ 版把两个同名函数放进了不同的命名空间，您试 `nullptr` 的时候就不用担心另一个重载接走实参了。脚本把不合要求的调用各编一遍，免得一处错误把另一处挡了。

## 指针版里多出来的一行

```c
static int f(int* p)
{
    if (!p) return -1;
    return ++*p;
}
```

咱们把计数器 `n` 的初值设成了 `41`，把 `f(&n)` 和 `f(NULL)` 的结果交给同一个 `printf`，印出来的是 `C: value=42 absent=-1`。`value` 对应的是传了地址的调用，`absent` 对应的是传了空指针的调用。您从这行输出看不出两次调用的求值顺序。传入空指针时没有对象让咱们修改，所以 `if` 得写在解引用之前。您要是把 `if` 删了，声明里的 `int*` 仍旧没变，原来的调用方也看不出函数里少了对空指针的处理。

C++ 的 `pointer::f` 沿用同一个函数体，咱们只把调用处的 `NULL` 换成 `nullptr`。两边连返回的数字都一样：

```text
pointer: value=42 absent=-1
```

## 引用版删掉了什么

```cpp
namespace reference {
int f(int& n)
{
    return ++n;
}
}
```

咱们另外取一个 `int y = 41`，调用 `reference::f(y)` 得到的结果是 `reference: value=42`。这里没有判空的那一行了，连表示没收到计数器的 `-1` 分支也一起没了。如果没传计数器本来就有特定的含义，您换完签名就得想想原来的调用方该怎么改。

咱们把 `reference::f(nullptr)` 放回去，G++ 在调用处报了错。下面几行诊断都略去了文件位置：

```text
error: invalid initialization of non-const reference of type 'int&' from an rvalue of type 'std::nullptr_t'
```

`int&` 要绑定到一个可修改的 `int` 左值。这里传来的是空指针字面量，连要改的那个 `int` 都没有。那咱们干脆不传呢？脚本分别打开 `PTR_MISSING` 和 `REF_MISSING`：

```text
error: too few arguments to function 'int pointer::f(int*)'
error: too few arguments to function 'int reference::f(int&)'
```

您看，第二轮的诊断换成了实参数量。`nullptr` 好歹占了一个实参的位置，而空括号要靠声明给出默认值，或者另有一个不带参数的重载。咱们两个函数都没提供。

## 一张表

| 调用方的意思 | `pointer::f(int*)` | `reference::f(int&)` |
| --- | --- | --- |
| 修改手里的计数器 | 把 `x` 设成和 C 版 `n` 相同的初值，传 `&x`，返回 42 | 传 `y`，返回 42 |
| 明说没有计数器 | 传 `nullptr`，返回 -1 | `nullptr` 不能绑定 |
| 只写 `f()` | 缺一个实参 | 也缺一个实参 |
| 函数里为缺席写了几行 | 1 行 | 0 行 |

::: warning 到底谁保证对象还在
您手上只有一个可能为空的 `int* p` 时，别为了让调用通过就写 `reference::f(*p)`。这么写把检查挪到了调用方，您仍要确认 `p` 指向一个活着的 `int`。引用本身也不能让已经销毁的计数器复活。
:::

## 这些差别提醒了什么

读老代码的时候，咱们可以找找 `f(NULL)` 的调用者有没有用过返回的 `-1`。如果它拿 `-1` 作为关闭统计的信号，换成引用就会改变接口能表达的事情。要是计数器本来就是必填的，原来的 `if` 只是在替上游检查错误，您就可以在拿到指针的地方检查它，往后的函数只收引用。

如果您平时不做统计，只有偶尔才用得上计数器呢？您可以在 C++17 的声明处给指针形参加上默认值 `int* p = nullptr`。这样 `f()` 才有了缺省的实参，函数体里处理空值的那行还得留着。

## 参考

- [cppreference：引用初始化](https://en.cppreference.com/w/cpp/language/reference_initialization.html)，函数传参也是一次绑定。
- [cppreference：默认实参](https://en.cppreference.com/w/cpp/language/default_arguments.html)，缺省的实参从哪个声明补进来。
