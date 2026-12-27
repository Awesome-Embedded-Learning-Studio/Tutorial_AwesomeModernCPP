---
title: "占了 4096 字节，怎么还要写 alignas？"
description: "在手写内核中定义 Page，用 C++23 的 sizeof 和 alignof 区分一页的大小和起始地址要求，再检查相邻两页。"
chapter: 2
order: 2
tags: [host, cpp-modern, beginner, 实战]
difficulty: beginner
platform: host
cpp_standard: [23]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 占了 4096 字节，怎么还要写 alignas？

[上一篇咱们用 `std::array` 放了 512 个数](./01-headers.md)。整个数组恰好占了 4096 字节，笔者现在把它放在 `0x80400008` 这个地址上，能不能拿它当一页用？

您不妨算一下这个数组的最后一个字节放到了哪儿。头一个字节的偏移是 0，末尾的偏移就是 4095。咱们一加就到了 `0x80401007`。这下麻烦了，从 `0x80401000` 开始的那 8 个字节，已经在下一页里了。

## 咱们打算怎么分内存

第一站咱们给内核留了 64 KiB 的栈，函数里临时用的整数放在栈上就很好。可是下一站咱们要做一张表，处理器以后查地址的时候还得回过头来读它。您要是在建表函数里写个普通的局部数组，等咱们从函数里返回，数组的生存期就结束了。那以后处理器再来查表怎么办？咱们得另找一块内存，等处理器不再查表了才能还。

笔者打算让内核自己留出一片内存，每次借出去的都是整整 4096 字节。咱们把这样一块按边界排好的物理内存叫作**页框**，平常说借一页指的就是它。咱们用 QEMU 模拟 RISC-V 处理器，也用它模拟处理器能访问的物理内存。等会儿您在 Linux 里跑小程序，看到的则是 Linux 进程里的地址，咱们借它检验 C++ 对象怎么排。

为什么偏偏是 4096 呢？下一站咱们要用 RISC-V 的 Sv39，也就是一种让处理器查表转换地址的办法。您拿一页里的任意一个字节来看，它在页里的位置就写在地址最低的 12 位上。咱们把这个数叫作页内偏移。用 12 位能写出的数从 0 到 4095，正好给一页里的 4096 个字节各编了个号。<RefLink :id="1" preview="Sv39 的 12 位页内偏移、基本页大小以及页表的对齐要求。" />

您把地址写成十六进制就好认了。末尾三个数字是 `000` 的地方才是页首，到了 `fff` 就是这一页的最后一个字节。再往后加 1 呢？偏移又从 0 开始了，变的是前面的页号。咱们按这个大小分配基本页，拿到页号就能算出页首的地址，每一页有多长也是定好的。

咱们这时再看 `0x80400008`，末尾的 `008` 分明说的是跳过了页首的 8 个字节。假如笔者把页表放在这里，只把它所在的页号交给处理器，处理器找到的表头就会是 `0x80400000`。您看连头一个数的位置都差了 8 字节，后面还怎么查？

## 第一站写过的 4096 还能不能用

请您回到手写工程里，打开当时给链接脚本提供地址的头文件。咱们从这一篇开始改 `mine`。

```bash
cd ~/cppos-lab/mine
nano kernel/memory/page_config.h
```

您按 `Ctrl+W` 搜索 `kPageSize`，就能找到咱们原来写的常量。这里不用改了。

```cpp
CPPOS_LAYOUT(size_t, kPageSize, 4096);
```

请您再往下找 `#undef CPPOS_LAYOUT`。紧接着的 `#ifdef __cplusplus` 里面已经有两条 `static_assert`，咱们在它们**前面**添两行。笔者把文件末尾一起贴出来，免得您把新常量写到了 `memory` 的右花括号外面。

```cpp
#undef CPPOS_LAYOUT

#ifdef __cplusplus
inline constexpr size_t kPageCount      = 256;
inline constexpr size_t kEntriesPerPage = kPageSize / sizeof(uint64_t);

static_assert(kKernelText % kKernelRegion == 0);
static_assert(kKernelStack % kStackAlignment == 0);
}
#endif
```

这里咱们用 `uint64_t` 把每个数的宽度写明白。每个数占了 8 个字节，咱们用 `kPageSize` 除以 8 就得到了 `kEntriesPerPage` 的值 512。另一个数 `kPageCount` 却是笔者自己定的。咱们只留 256 页给后面借用，光是页的内容就占了 `256 × 4096 = 1048576` 字节，也就是通常说的 1 MiB。

假如您把这 256 页全借走了，内核的代码还在不在？当然在，连咱们刚才提到的 64 KiB 栈也还在。以后您看到空闲页数是 0，用完的只是内核特地留出来给咱们借的那部分内存。哪怕您给 QEMU 多配了些内存，写在这里的 `kPageCount` 也不会跟着变。

您还记得第一站预处理链接脚本的时候吗？链接器也要读这个头文件展开后的内容。咱们把常量写在 `#ifdef __cplusplus` 里面，链接器就看不到 `sizeof(uint64_t)` 这样的 C++ 写法了。您要是把它放到条件外面，链接器可就读不懂了。

等您保存退出了，咱们在同一个目录下新建头文件。

```bash
nano kernel/memory/pages.hpp
```

咱们把 `alignas` 写到类型上。这样您以后在别处定义 `Page` 数组，也不用再惦记着给数组单独写一回对齐要求了。<RefLink :id="2" preview="C++23 中 alignas 写在类定义上的含义。" />

```cpp
#pragma once

#include <stddef.h>
#include <stdint.h>

#include <array>

#include "kernel/memory/page_config.h"

struct alignas(memory::kPageSize) Page {
    std::array<uint64_t, memory::kEntriesPerPage> words;
};
static_assert(sizeof(Page) == memory::kPageSize);
```

您看最后一行检查的还是 `sizeof`。既然已经有了 `alignas`，怎么又要查大小呢？假如笔者想在 `words` 后面再添个 `bool`，用它记下这一页是不是借出去了，可原来的 4096 个字节已经全给了数组，`bool` 放到哪儿去呀？而且下一个 `Page` 的开头还得对齐。咱们等会儿真加一下看看。

## 用同一个数组，量两次

请您回到工程根目录。咱们接下来写的是个有 `main` 的 Linux 小程序，所以仍旧放在工程外面的 `lab` 里，内核里的入口函数还是原来的 `KernelMain`。

```bash
cd ~/cppos-lab/mine
nano ../lab/layout.cpp
```

这里笔者又写了一个 `Plain`，跟 `Page` 的成员一模一样，只少了 `alignas`。咱们用 `alignof` 询问编译器，这个类型的对象放在内存里，起始地址得是几的整数倍。<RefLink :id="3" preview="alignof 返回类型的对齐要求，单位是字节。" />

```cpp
#include "kernel/memory/pages.hpp"
#include <cstdio>

struct Plain { std::array<uint64_t, memory::kEntriesPerPage> words; };
Page pair_of_pages[2];

int main() {
    std::printf("plain: %zu %zu\n", sizeof(Plain), alignof(Plain));
    std::printf("page: %zu %zu\n", sizeof(Page), alignof(Page));
    for (auto& page : pair_of_pages) {
        auto address = reinterpret_cast<uintptr_t>(&page);
        std::printf("remainder: %zu\n", static_cast<size_t>(address % memory::kPageSize));
    }
}
```

请您注意 `auto` 后面那个引用符号 `&`。咱们要取的是数组里每个元素自己的地址。如果您写成了 `auto page`，量到的就是循环里那个副本的地址。咱们把指针转成这里能装下地址的无符号整数 `uintptr_t`，取它除以页大小的余数。`%zu` 是 `printf` 打印 `size_t` 的格式。

```bash
cd ~/cppos-lab/mine
clang++ -std=c++23 -I. ../lab/layout.cpp -o ../lab/layout
../lab/layout
```

`-I.` 让编译器从咱们当前所在的 `mine` 里找 `kernel`。笔者用 Linux 本地的 Clang 23.1.7 跑了一回。请您对照前两行来看，左边列的是对象大小，右边列的是对齐要求。

```text
plain: 4096 8
page: 4096 4096
remainder: 0
remainder: 0
```

您拿开头的 `0x80400008` 除以 8，得到的余数恰好是 0，放 `Plain` 满足这里的对齐要求。可您看第二行，换成 `Page` 就不行了。下面两个零是咱们这次量到的两个页首地址的余数。就算有一回您给 `Plain` 量出了两个零，也不能把第一行的 8 当作 4096 来用。

::: warning 别在这一页的末尾记它有没有人用
请您只在 `../lab/layout.cpp` 里试。咱们在 `struct Plain` 下面另起一行写 `struct Extra { Page page; bool used; };`，下一行写的是 `static_assert(sizeof(Extra) == sizeof(Page));`。用刚才的命令重新编译，您就能看到编译器报出大小不相等的错误了。试完请您把加进去的两行去掉，等编译成功了再运行。编译失败时原来的可执行文件可能还在，直接运行它就又看见旧数字了。
:::

笔者这里，Clang 在诊断里把两个大小都列出来了。

```text
<stdin>:3:29: note: expression evaluates to '8192 == 4096'
```

笔者把实验代码从标准输入交给了编译器，所以开头是 `<stdin>`。您会看到自己的文件名。咱们只添了一个 `bool`，可为了给下一个对象留好对齐的位置，每个 `Extra` 居然占去了两页！[下一篇咱们把标记放到页数组旁边的小数组里](./03-pool.md)。

<ReferenceCard title="参考文献">
  <ReferenceItem :id="1" author="RISC-V International" title="Supervisor-Level ISA: Sv39" url="https://docs.riscv.org/reference/isa/v20260120/priv/supervisor.html#sv39" />
  <ReferenceItem :id="2" author="cppreference" title="alignas specifier" url="https://en.cppreference.com/w/cpp/language/alignas.html" />
  <ReferenceItem :id="3" author="cppreference" title="alignof operator" url="https://en.cppreference.com/w/cpp/language/alignof.html" />
</ReferenceCard>
