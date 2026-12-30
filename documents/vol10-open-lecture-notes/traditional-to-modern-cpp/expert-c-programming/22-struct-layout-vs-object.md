---
title: "同样的成员换个顺序，sizeof 从 12 变 8：结构体布局、对象表示和对齐"
description: "在 x86_64 上用 GCC 16.2.1 量布局：结构体调换成员顺序后从 12 字节变到 8 字节。带虚函数的类占 24 字节，开头是 8 字节的虚表指针，首个数据成员从偏移 0 移到 8。空类对象占 1 字节而非 0。另测 alignas(64) 后的 128 字节和 #pragma pack(1) 后的 5 字节。"
chapter: 17
order: 22
difficulty: intermediate
platform: host
reading_time_minutes: 8
tags:
  - host
  - cpp-modern
  - intermediate
  - 基础
prerequisites:
  - "卷一·ch04: 指针基础"
related:
  - "把成员都改成指针，对象小了复制却贵了八倍"
cpp_standard: [11, 17]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 同样的成员换个顺序，sizeof 从 12 变 8：结构体布局、对象表示和对齐

这一篇是重读经典 C 系列的第二十二案。您写结构体的时候，有没有把每个成员的大小加起来，跟 `sizeof` 的结果比过？咱们把同样的成员换个顺序排一遍，看看多出来的字节都在哪儿。

## 怎么做这个实验

配套代码放在了 `code/volumn_codes/traditional-to-modern-cpp/22-struct-layout-vs-object/`。咱们在 x86_64 上用 GCC 16.2.1 跑 `run.sh`，`layout.c` 和 `packing.c` 用的是 `-std=c17`，`layout.cpp` 用的是 `-std=c++17`。下面咱们只摘尺寸、对齐和偏移，分组标题做了简写。`@` 后面是成员相对起点的字节偏移。

```text
=== C struct layout ===
A: size=12  c@0 i@4 d@8
B: size=8  i@0 c@4 d@5
alignof A=4 B=4

=== C++ object layout ===
Plain:        size=12 align=4
WithVirtual:  size=24 align=8 c@8 i@12
Empty:        size=1  align=1
WithAlignas:  size=128 align=64 i@64

=== packed ===
Normal: size=8 i@4 align=4
Packed: size=5 i@1 align=1
```

## padding：成员顺序决定大小

咱们来看 `layout.c` 里的两个结构体，成员是一样的，而顺序不同：

```c
struct A { char c; int i; char d; };     /* 1 + 3 pad + 4 + 1 + 3 pad = 12 */
struct B { int i; char c; char d; };     /* 4 + 1 + 1 + 2 pad = 8 */
```

咱们从 `A` 的偏移 0 开始数，`c` 占了 1 字节。`i` 的对齐要求是 4 字节，所以偏移 0 的 `c` 后面空出了 3 字节。编译器为了对齐而留出的空位就叫填充（padding）。

咱们接着从偏移 4 数，`i` 占了 4 字节，`d` 从偏移 8 起占了 1 字节。您把偏移和长度加起来，算出的是 8 加 1 等于 9 字节。可结构体本身的对齐要求也是 4，为了让数组里下一个元素的起点也对齐，末尾又填了 3 字节，咱们才得到 12。

`B` 里的 `i` 从偏移 0 起占了 4 字节，占 1 字节的 `c` 在偏移 4，紧挨着它的 `d` 在偏移 5 也占了 1 字节。咱们只在末尾看到了填充，填充的范围从偏移 6 开始到偏移 8 之前。

要是结构体只给咱们自己用，咱们可以像 `B` 这样，把对齐要求高的成员放到前面，再量量省了多少。

可要是老项目把结构体原样写进了文件，您换了顺序，以前写进去的成员就未必能按原来的偏移读回来了。网络协议里约定好的位置也不能随便改。

## C++ 对象：vptr 和 Empty

咱们看 `layout.cpp` 里的四个类：

```cpp
struct Plain { char c; int i; char d; };            // 和 C 的 struct A 一样
struct WithVirtual { char c; virtual void f(); int i; char d; };   // 多一个 vptr
struct Empty {};
struct WithAlignas { char c; alignas(64) int i; };  // 对齐到缓存行
```

咱们量到 `Plain` 和 C 的 `struct A` 一样是 12 字节。`Plain` 是标准布局类型的一个例子。标准对这类对象的成员和继承关系有一系列限制，比如它的成员都公开，而且没有虚函数也没有虚基类。您可以用 `offsetof` 查它的成员偏移。不过两边大小一样还不够，跨语言传结构体还得核对成员的类型、偏移和对齐，确认两边用的二进制接口兼容。

咱们量到 `WithVirtual` 是 24 字节，`c` 的偏移从 0 变成了 8。在本机的布局里，开头放的是 8 字节的虚表指针（vptr），`i` 也挪到了偏移 12。算总大小时还得把末尾增加的填充算进去。

有了虚函数，`WithVirtual` 就不再是标准布局类型了。对它用 `offsetof` 属于有条件支持的用法。咱们在 `run.sh` 里数到了两条警告，您单编 `layout.cpp` 就能看到原文里的 `is conditionally-supported`。

咱们量到 `Empty` 是 1 字节。为了让同类型的不同完整对象有不同地址，空类的完整对象也至少占 1 字节，所以大小不能是 0。您把 `Empty` 排成数组，相邻元素的地址在这里就差 1 字节。两个分别定义的变量可没有相邻的保证。

咱们最后看 `WithAlignas`，它的大小是 128 字节，`i` 落在了偏移 64。`alignas(64)` 把 `i` 的对齐从 4 提到 64，`c` 的位置在偏移 0，`i` 是从 64 开始的，中间是 63 字节的 padding，`i` 占了 4 字节到 68，结构体的总大小要对齐到 64，所以补到 128。您看，咱们只给成员写了 `alignas(64)`，整个结构体的对齐要求也跟着变了。

## pack：去掉 padding

咱们看 `packing.c`：

```c
struct Normal { char c; int i; };     /* 8 字节 */
#pragma pack(1)
struct Packed { char c; int i; };     /* 5 字节 */
#pragma pack()
```

咱们把两个结构体放一起看：`Normal` 是 8 字节的，`c` 在 0 的位置，`i` 在 4 的位置（对齐到 4），多出来的 3 字节做了 padding。`Packed` 倒是 5 字节，`c` 还是在 0 的位置，`i` 却在 1 的位置，padding 没有了，可 `i` 是没对齐到 4 的。

`pack` 给咱们省了 3 字节，代价是结构体不再保证 `i` 的地址自然对齐。`packing.c` 只量了布局，并没有读取这个成员的值。您要在 x86_64 或者 ARM 上判断实际的访问代价，还得看生成的指令和地址。要是您打算把文件里的字节直接读进 `Packed`，咱们还要核对字节序和字段宽度。

## 一张表

```text
写法                 大小    对齐    多出来的
struct A             12      4       3 + 3 padding
struct B              8      4       2 padding
Plain                12      4       和 struct A 一样
WithVirtual          24      8       8 字节 vptr + padding
Empty                 1      1       完整对象至少占 1 字节
WithAlignas         128     64       63 + 60 padding
Packed                5      1       没填充，不保证 i 自然对齐
```

咱们从表里读到的 `sizeof` 包括了成员间和末尾的填充。这里 `alignas` 提高了对齐要求，而 `pack` 限制了编译器给成员采用的对齐。

## 这些差别提醒了什么

读老代码的时候，咱们可以从 `#pragma pack` 往回找，看看哪些地方依赖现有的成员偏移。要是有人取出了紧凑结构里成员的地址，您还得查用这个指针的代码要求怎样的对齐。

咱们写新结构体时可以试几种排法，再用 `sizeof` 和 `offsetof` 比较不同的结果。`alignas(64)` 改变了布局，但多线程程序因此变快了吗？这得靠您的程序实测。

## 参考

- [对象表示](https://en.cppreference.com/w/cpp/language/object) 解释了对齐和填充，完整对象的大小至少是 1 字节。
- [alignas](https://en.cppreference.com/w/cpp/language/alignas) 讲的是 `alignas` 说明符，`WithAlignas` 从这儿来。
- [offsetof](https://en.cppreference.com/w/cpp/types/offsetof) 里列出了非标准布局类型的支持条件。
