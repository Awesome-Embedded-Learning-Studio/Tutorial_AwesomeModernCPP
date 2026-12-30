---
title: "void* 对函数模板：同为 4 字节，交换后计数变成了 1069547520"
description: "把 42 和 7 交换，两版都对。把第二个计数器换成初值为 1.5f 的浮点变量，C 版把浮点表示写进了计数器，C++17 版在推导 T 时拒绝了调用。"
chapter: 17
order: 3
difficulty: intermediate
platform: host
reading_time_minutes: 7
tags:
  - host
  - cpp-modern
  - intermediate
  - 类型安全
  - 模板
prerequisites:
  - "卷一·ch04: 指针基础"
related:
  - "从 void* 到模板容器：类型用错了怎么办，扩容失败了怎么办"
cpp_standard: [17]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# void* 对函数模板：同为 4 字节，交换后计数变成了 1069547520

这一篇是重读经典 C 系列的第三案，写给维护着 `void*` 加字节数的通用函数的您。咱们要交换两个计数器。您已经把两边的 `sizeof` 都检查过了，还特地把不等长的调用拒绝了。如果咱们把第二个计数器换成浮点缩放系数，原来的检查还够用吗？

## 怎么做这个实验

配套代码放在了 `code/volumn_codes/traditional-to-modern-cpp/03-void-ptr-vs-template/`。您在目录里执行 `./run.sh`，`bytes.c` 和 `typed.cpp` 编出来的程序都会交换两个同类型的计数器。等咱们把右边换成浮点变量，能运行的就只有 C 版了，C++ 版得看编译器的诊断。咱们用的是 x86_64 上的 GCC 16.2.1，分别选了 C17 和 C++17，两边都开了 `-Wall -Wextra`。为了让长度检查真过关，C 版还用 `_Static_assert` 确认了 `uint32_t` 和 `float` 一样宽。

## C 版知道该搬多少字节

```c
static void swap_bytes(void* a, void* b, size_t n)
{
    unsigned char tmp[sizeof(uint32_t)];
    if (n > sizeof tmp) return;
    memcpy(tmp, a, n);
    memcpy(a, b, n);
    memcpy(b, tmp, n);
}
```

临时数组只留了一个计数器的空间。咱们调用 `swap_bytes(&x, &y, sizeof x)` 后，原来装着 `42` 和 `7` 的两个 `uint32_t` 互换了内容，程序印了 `C: 7 42`。您可以顺着三次 `memcpy` 读一遍，暂存的是 `x` 的表示，写回给 `y` 的也还是那几个字节。

咱们只换掉右边的对象，传进去的长度保持不变：

```c
uint32_t count = 42;
float scale = 1.5f;
_Static_assert(sizeof count == sizeof scale, "need equal widths");
swap_bytes(&count, &scale, sizeof count);
```

GCC 没有给咱们报出警告。为了看清两边发生了什么，咱们按 `uint32_t` 读回 `count`，再把 `scale` 的字节复制到另一个 `uint32_t` 里，用十六进制印出复制过来的值：

```text
mixed: bytes=4 count=1069547520 scale_bits=0000002a
```

`0000002a` 正是原来的整数 `42` 用十六进制写出来的样子。另一头的 `1069547520` 则是本机上 `1.5f` 的字节按无符号整数解释的结果。要是做了数值转换，您哪里会得到这么大的计数？这里从头到尾都没做浮点到整数的转换。

::: warning 这个实验刻意让读写都落在对象之内
两个对象的存储互不重叠，复制的长度也确实合适。咱们没把 `float*` 强转成整数指针去解引用，也没有把换过字节的 `scale` 当浮点数求值。如果您让 `memcpy` 往较小的对象里多写了几个字节，问题就变成了越界，不能拿上面的输出推测结果。
:::

## C++ 版让两个形参共用一个 T

```cpp
template<class T>
void swap_values(T& a, T& b)
{
    std::swap(a, b);
}
```

咱们照旧传入 `x` 和 `y`，C++ 版印了 `C++: 7 42`。脚本再用 `-DMIXED` 打开了 `swap_values(count, scale)`，G++ 给出的诊断是（略去位置）：

```text
error: no matching function for call to 'swap_values(uint32_t&, float&)'
```

您把手指停在两处 `T&` 上就好理解了。从左边的实参推出来的 `T` 是 `uint32_t`，而右边要求同一个 `T` 是 `float`。两边推导的结果不一致，编译器在挑函数的时候就找不到可用的版本，连函数体里的交换都还没轮到执行。

## 一张表

| 咱们交给接口的东西 | C 的 `swap_bytes` | C++17 的 `swap_values` |
| --- | --- | --- |
| 两个同类型的计数器 | 得到 7 和 42 | 也得到 7 和 42 |
| 一个计数器和一个缩放系数 | 搬了 4 字节，计数变成 1069547520 | 推不出同一个 `T` |
| 调用方要不要报长度 | 要，函数只知道 `n` | 不用，调用处保留了类型 |

## 这些差别提醒了什么

读到 `void*` 这样的形参时，咱们得回到调用处，看看地址和长度分别从哪个对象来的。多比一回 `sizeof` 能查出来吗？这里两个对象的大小恰巧相同。

如果老库提供的只有字节交换，您可以把两个形参写成同一个 `T&`，在 C++ 入口就排除这里的混用。至于对象的内容能不能按字节交换，还得看您允许哪些类型传进来。咱们直接用 `std::swap`，这样给 `std::string` 换内容的时候也不会把它交给上面那个临时字节数组。

## 参考

- [cppreference：C 的 memcpy](https://en.cppreference.com/w/c/string/byte/memcpy.html)，核对复制长度和不重叠的要求。
- [cppreference：函数调用中的模板实参推导](https://en.cppreference.com/w/cpp/language/template_argument_deduction.html)，看多个形参的推导结果怎样合在一起。
