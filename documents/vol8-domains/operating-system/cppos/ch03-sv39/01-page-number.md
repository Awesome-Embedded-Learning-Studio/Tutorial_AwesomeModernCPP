---
title: "虚拟地址怎么变成物理地址，拿 Sv39 手算一次页号"
description: "拿 0x10000 和跨过 2 MiB 边界的两个地址，算出三级索引，再用 C++23 检查页表下标。"
chapter: 3
order: 1
tags: [host, cpp-modern, beginner, 实战]
difficulty: beginner
platform: host
cpp_standard: [23]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 虚拟地址怎么变成物理地址，拿 Sv39 手算一次页号

[上回咱们在内核里找到了页池](../ch02-frames/07-boot-pages.md)，笔者这里头一页的地址是 `0x80400000`。要是笔者借了两页，只往其中的一页写了 `Sv39 ok`，您从另一页的开头读一个字节会读到什么？还记得咱们在 `take()` 里写的 `fill(0)` 吧？所以您读到的应当是零。

现在笔者想把两页分给两个程序，还想让它们读的都是 `0x10000`。麻烦来了，您把 `0x10000` 传给上回写的 `resolve()` 试试看，咱们的页池里哪有这么个地址呀？

## 下标一样，数组可不一样

如果笔者把问题改成了读 `first[16]` 和 `second[16]`，您大概就不觉得奇怪了。下标都是 16 可有什么关系？咱们读的是两个数组呀。那就给每个程序各准备一份表吧，咱们把程序用的地址叫作**虚拟地址**，拿它算出下标以后去程序自己的表里找，找到的才是内存里实际要访问的**物理地址**。咱们把两者的对应关系叫作映射。一个程序能用的虚拟地址，连同相应的映射和权限，就构成了它的地址空间。

不过笔者可不想为了记下每个字节的位置，再花八个字节放它的地址。上回咱们已经把内存按 4096 字节分好了，只记每页的开头不就行了？比方说您要取 `0x10003` 处的字符，咱们拿地址除以一页的大小 `0x1000`，得到的商是 `0x10`（十进制的 16），还余了 3。这个商就是咱们查表用的虚拟页号，余数则是字符在页内的偏移量。

假定您从第一个程序的表里查到物理页首是 `0x80404000`，咱们往后数 3 字节就读到了 `0x80404003` 处的字符。要是另一个程序的表里记的是 `0x80407000`，您就得去读 `0x80407003` 了。笔者为什么要假定两次页首呢？因为您从虚拟地址里只能算出页号和偏移量，算不出页池把哪一页借给了咱们。

## 这张表，咱们放得下吗？

咱们按 RV64 的分页方案 Sv39 来写页表。明明传的是 64 位地址，怎么名字里写的是 39 呢？从最低的第 0 位数起，您能自由填写的只有第 0 到 38 位。最高的 25 位（第 63 到 39 位）都得跟第 38 位相同。下面的小实验只让您填低半区的地址，所以第 38 位和它左边的位都是 0。高半区的地址则从第 38 位往左全是 1。<RefLink :id="1" preview="Sv39 的地址格式、页表项宽度与多级查表。" />

真按刚才的想法写一个大数组，咱们得给 Sv39 两半的每个 4 KiB 页都留个位置。扣掉页内偏移占的 12 位，咱们还有 27 位可用来做下标。Sv39 的表项每个占 8 字节，光数组就占了 `2^27 × 8` 字节（1 GiB）。您还没往里面填一个地址，上回准备的 256 页就连数组的千分之一都放不下了。

再看看咱们手头的 `Page::words`。一页的容量正好是 512 项，取 9 位就够咱们从 0 数到 511 了。那就把 27 位分三次用吧。咱们用最高的 9 位查第一张表（根表），从表项里取出中间表的位置。中间的 9 位用来查中间表，找到了底层表以后，咱们再用最低的 9 位查出数据放在哪个物理页。

您可能要问了，原来查一次就够了，怎么笔者还让您多查两次？咱们算算只映射 `0x10000` 所在的 4 KiB 页要借多少页放表。根表的第 0 项指向中间表，中间表的第 0 项指向底层表，底层表里也只用到了第 16 项。其余的表项都留着零就行了，咱们一共才借了三页（12 KiB）。要是再映射紧挨着的 `0x11000`，您在原来的底层表里填第 17 项就行，连一页新表也不用借了。

请您点一下 `0x10000`，看看虚拟页号的三段（`VPN[2]` 到 `VPN[0]`）是不是刚才算的下标。咱们把输入框的末位改成 3，看哪一格动了。

<CpposPageWalk scene="index" />

咱们拿 `0x1fffff` 再试一回。末尾三个十六进制的 `f` 正好占 12 位，表示的页内偏移是 4095。您把末尾的 `fff` 遮起来，剩下的 `0x1ff` 就是页号 511。根表和中间表的下标都还是 0，可咱们已经用到了底层表的最后一项。

现在请您把地址加一。咱们拿 `0x200000` 除以 4096，得到了页号 512 和偏移量 0。再拿页号除以一张表的项数 512，得到的商是 1，余数又成了 0。您看根表的下标没动，可中间表已经改查第 1 项了。咱们得从这里找到另一张底层表，才能接着查它的第 0 项。后面咱们跨过 `0x200000` 写字符串的时候，一共才写了六个字节，居然连放页号的表都换了。

## 把这几个数写回上一站的工程

请您在 WSL 的 Ubuntu 终端里打开上回和链接脚本共用的头文件。咱们继续用 C++23。要是您新开了终端，别忘了把第一站用的 LLVM 20 加回搜索路径。

```bash
export PATH="/usr/lib/llvm-20/bin:$PATH"
cd ~/cppos-lab/mine
nano kernel/memory/page_config.h
```

请您在 `#    include <stdint.h>` 下面添上 `#    include <bit>`，让它留在 `#ifdef __cplusplus` 保护的范围里，这样链接脚本就看不到 C++ 的头文件了。咱们再在 `kStackAlignment` 和 `kKernelText` 之间插入下面的定义，给将来要装的用户程序留出从 `0x10000` 开始、到 `0x400000` 之前的地方。

```cpp
CPPOS_LAYOUT(uintptr_t, kImageBegin, 0x10000);
CPPOS_LAYOUT(uintptr_t, kImageEnd, 0x400000);
```

请您保留 `#undef CPPOS_LAYOUT`，把它后面的内容一直到文件末尾换成下面的代码。咱们只在低地址的前 8 MiB 里给用户程序分配内存，最下面的一页还特意空了出来。`kUserTop` 是咱们定的用户区上界，到了这个地址就不许用了，跟 Sv39 本身能表示多大的地址是两回事。

```cpp
#ifdef __cplusplus
inline constexpr unsigned  kPageShift      = std::countr_zero(kPageSize);
inline constexpr size_t    kPageCount      = 256;
inline constexpr size_t    kEntriesPerPage = kPageSize / sizeof(uint64_t);
inline constexpr uintptr_t kUserTop        = 0x800000;
inline constexpr size_t    kStackPages     = 4;

static_assert(std::has_single_bit(kPageSize));
static_assert(kPageSize * kEntriesPerPage == kKernelRegion);
static_assert(kKernelText % kKernelRegion == 0);
static_assert(kKernelStack % kStackAlignment == 0);
static_assert(kImageBegin % kPageSize == 0 && kImageBegin < kImageEnd);
static_assert(kStackPages > 0 && kStackPages < kUserTop / kPageSize);
static_assert(kImageEnd < kUserTop - (kStackPages * kPageSize));
}
#endif
```

您把 4096 写成二进制就能看到了，唯一的 1 后面跟了 12 个零。咱们用 C++20 就有的 `std::has_single_bit` 检查是不是只有一个 1，再让 `std::countr_zero` 从最低位数连续的零，得到的 12 就是除以页大小要右移的位数。<RefLink :id="2" preview="countr_zero 从无符号整数的最低位开始数连续的零。" /><RefLink :id="3" preview="C++20 的 bit 头文件也提供了 has_single_bit。" />

请您再读读最后一条断言。要是咱们从用户区顶端往下留出 4 页给栈，装用户程序的地方会不会和栈重叠？现在编译器就能替咱们算出来了。至于用户栈要用的物理页，咱们连一页也还没分配。

## 拿编译器验算

笔者想请您自己试一下，把右移的位数写错 1，刚才算的哪个地址能把错误查出来？咱们把练习放在工程外面，省得改动内核的启动代码。

```bash
mkdir -p ~/cppos-lab/lab
nano ~/cppos-lab/lab/vpn.cpp
```

```cpp
#include "kernel/memory/page_config.h"

constexpr unsigned kIndexBits = std::countr_zero(memory::kEntriesPerPage);
constexpr unsigned kMiddleShift = memory::kPageShift + kIndexBits;
constexpr unsigned kRootShift = kMiddleShift + kIndexBits;
static_assert(std::has_single_bit(memory::kEntriesPerPage));

constexpr size_t index_of(uintptr_t address, unsigned shift) {
    return (address >> shift) & (memory::kEntriesPerPage - 1U);
}

static_assert(index_of(0x10003, memory::kPageShift) == 16);
static_assert(index_of(0x1fffff, memory::kPageShift) == 511);
static_assert(index_of(0x200000, memory::kPageShift) == 0);
static_assert(index_of(0x200000, kMiddleShift) == 1);
static_assert(index_of(0x80200000, kRootShift) == 2);
```

为什么 `index_of` 里右移完了还要跟 511 做按位与呢？请您拿 `0x200000` 右移 12 位试试，得到的 512 已经超出数组的范围了。因为 511 只有最低的 9 位是 1，所以按位与恰好能把属于中间表的那个 1 去掉，留下的 0 才是底层表的下标。咱们让编译器把刚才的几个地址都算一遍。

```bash
cd ~/cppos-lab/mine
clang++ -std=c++23 -I. -fsyntax-only ../lab/vpn.cpp && echo OK
```

您看到 `OK` 就说明断言都成立了。现在把练习里的 `kMiddleShift` 改成 22，咱们再执行一遍刚才的命令。`0x200000` 往右移 22 位就变成了 0，您应该能从报错里找到期望值 1。查完请您把 `kMiddleShift` 改回原来的加法，`kRootShift` 也就跟着恢复了。

::: warning 现在还不能拿 0x10000 当指针
咱们刚才只算了下标，连根表都还没有呀。就算后面填好了表，也得由咱们写的 C++ 函数去查。您在 Linux 进程里直接解引用 `0x10000`，用的是 Linux 给这个进程准备的映射，跟咱们手写的表毫无关系。
:::

还有个数笔者故意留到了最后。请您点一下内核的入口地址 `0x80200000`，咱们查的是根表第 2 项和中间表第 1 项。[下一篇咱们就停在中间表](./02-kernel-tree.md)，看看为什么用不着再借一页。

<ReferenceCard title="参考文献">
  <ReferenceItem :id="1" author="RISC-V International" title="Supervisor-Level ISA, Version 1.13 · Sv39: Page-Based 39-bit Virtual-Memory System" url="https://docs.riscv.org/reference/isa/v20240411/priv/supervisor.html" />
  <ReferenceItem :id="2" author="cppreference" title="std::countr_zero" url="https://en.cppreference.com/w/cpp/numeric/countr_zero.html" />
  <ReferenceItem :id="3" author="cppreference" title="Standard library header bit (C++20)" url="https://en.cppreference.com/w/cpp/header/bit.html" />
</ReferenceCard>
