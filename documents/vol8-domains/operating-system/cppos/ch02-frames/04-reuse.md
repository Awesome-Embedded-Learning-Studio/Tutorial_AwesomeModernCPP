---
title: "还回来的页，再借出去之前要清零"
description: "往一页写满 99，归还后再借同一个地址，数一数旧值还剩多少，再给 RV64 补上字节操作函数。"
chapter: 2
order: 4
tags: [host, cpp-modern, beginner, 实战]
difficulty: beginner
platform: host
cpp_standard: [23]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 还回来的页，再借出去之前要清零

[上回咱们还了两页](./03-pool.md)，`available()` 又报了 256。要是笔者在里面存的是刚从控制台读进来的一行字，您跟着借一页，能不能把这一行字读出来？

咱们手上已经有了一个能做实验的页池，笔者想原样跑一回。请您回到 WSL 终端，咱们在 `lab` 里另写一个小程序。

```bash
cd ~/cppos-lab/mine
nano ../lab/reuse.cpp
```

## 怎么知道借到的是原来那一页

笔者想把整页都写上 99。趁这一页还在咱们手里的时候，把它的地址记成一个整数。等第二次借成功了，咱们再拿新地址来比较。这样您在下面的循环里读到的数，全都取自新借来的指针 `next`。

```cpp
#include "kernel/memory/pages.hpp"
#include <cstdio>

int main() {
    auto& pool = Pages::self();
    auto* page = pool.take();
    if (!page) return 1;
    page->words.fill(99);
    auto old = reinterpret_cast<uintptr_t>(page);
    if (!pool.release(page)) return 2;
    auto* next = pool.take();
    if (!next) return 3;
    size_t dirty = 0;
    for (auto word : next->words) {
        if (word != 0) ++dirty;
    }
    std::printf("same: %d, dirty: %zu\n", reinterpret_cast<uintptr_t>(next) == old, dirty);
    return pool.release(next) ? 0 : 4;
}
```

您看 `page->words.fill(99)`，这里咱们用的是 C++23 的 `std::array`，`fill` 给**每个元素**都赋了同一个值。每个元素占了 8 个字节，所以咱们写进去的是 512 个值为 99 的整数。<RefLink :id="1" preview="array::fill 给容器中每个元素赋指定的值。" />

明明读一个 `next->words.front()` 就能知道开头有没有清零了，笔者怎么还写了个循环？您想想只把头一个数改成 0 的情形。咱们拿 `front()` 一查当然是 0，可页尾的 99 还好好地待在那里。所以笔者让 `dirty` 数一数整页里有多少个数不等于零。咱们也不限定它非得等于 99，万一清零的时候错写了别的数，照样算一个没清干净的元素。

```bash
cd ~/cppos-lab/mine
clang++ -std=c++23 -I. ../lab/reuse.cpp kernel/memory/pages.cpp kernel/memory/page_access.cpp \
    -o ../lab/reuse
../lab/reuse
```

笔者用上回的 `take` 跑出来的是：

```text
same: 1, dirty: 512
```

咱们写了 512 个数，留下来的也是 512 个。您再看 `same: 1`，上回写的循环每次都从下标 0 找起，刚刚还回来的第 0 页又是第一个空位。所以咱们确实从同一页读回了这些数。要是您改过找空页的办法，看到的是 `same: 0`，哪怕 `dirty` 打出了 0，咱们测到的也只是另一页。请您恢复[上回 `take` 里的循环](./03-pool.md)再跑一次。

## 明明给数组写了大括号

请您回头看看 `kernel/memory/pages.hpp` 里那句 `Page frames_[memory::kPageCount]{};`。咱们给页池做初始化的时候，数组里的数确实都是零。可是咱们还页的时候还会再执行一次初始化吗？

笔者把上篇函数里归还成功时的几句摘了出来，您不必重新敲。

```cpp
SetAccessible(*owned, false);
used_[owned - frames_] = false;
--allocated_;
return true;
```

咱们的 `SetAccessible` 现在还是空函数。后面两句一处改的是旁边的 `bool`，另一处改的是计数。您从头读到 `return true;`，能找出一句改了 `words` 的代码吗？

笔者想请您把 `used_[0]` 和 `frames_[0]` 分别看一眼。前者从 `true` 变成了 `false`，说明刚才借页的人不能再用这一页了。可咱们的页池 `g_pages` 一直都在，作为数组元素的 `frames_[0]` 也还在。咱们没在 `release` 里销毁这个 `Page`，下次 `take` 交出它的地址时也没有重新构造它。开头写的 `{}` 哪有机会再清它一遍呢？

您要是打算在 `release` 里清，趁页还能写的时候把它清完，当然也能让下一位借到一页零。笔者把它放在 `take`，因为以后哪怕咱们给页池添了另一种补进空页的办法，这些页也得经过 `take` 才能交到您手里。只要在交出去之前清完了，您拿到的就是从头到尾全为零的一页。

::: warning 清零的时机和数据留存有关
从咱们还页到下回有人来借，中间哪怕隔了很久，原来的 512 个数也一直留在内存里。如果您要求归还时就擦掉内容，等下回分配才清显然太晚了。眼下还没有硬件拦着拿旧指针的人，笔者后面会让 Linux 测试帮忙找出还页后仍去读写的代码。
:::

## 清零那一行放在哪儿

请您打开 `nano kernel/memory/pages.cpp`，找到 `take` 里的 `SetAccessible(page, true);`。咱们在它和 `return &page;` 中间添上 `page.words.fill(0);`。改完的 `if` 是这样的：

```cpp
if (!used_[i]) {
    auto& page = frames_[i];
    used_[i] = true;
    ++allocated_;
    SetAccessible(page, true);
    page.words.fill(0);
    return &page;
}
```

您要是把 `fill` 写到 `SetAccessible` 前面，眼下的实验照样能跑。等咱们在 Linux 里把还回来的页标成不能访问，给它写零也是写呀。到时候检查工具发现的头一个错误，可能恰好就在咱们的清零代码里。

咱们不用改测试程序。请您再编译一次，这回咱们用 `&&`，前面的编译成功了才运行后面的程序。

```bash
cd ~/cppos-lab/mine
clang++ -std=c++23 -I. ../lab/reuse.cpp kernel/memory/pages.cpp kernel/memory/page_access.cpp \
    -o ../lab/reuse && ../lab/reuse
```

笔者还单独试了一回只写 `page.words[0] = 0;` 的情形，输出果然成了 `same: 1, dirty: 511`。下面才是咱们用 `fill(0)` 清完整页的结果：

```text
same: 1, dirty: 0
```

## 若是 Clang 叫咱们找 memset 呢

上面咱们用 Linux 的编译器驱动程序链接，普通程序能用到本地的 C 库。再想想[第一篇给裸机配头文件时](./01-headers.md)留下来的问题，内核的链接选项里还有个 `-nostdlib`，万一 Clang 生成了调用 `memset` 的指令，咱们到哪儿找它？

笔者查了 Clang 对独立环境的说明。即便传了 `-ffreestanding`，咱们也得准备好 `memset`、`memcpy` 和 `memmove` 的实现。至于刚才写的 `fill` 会不会用到 `memset`，得看生成的指令。咱们不妨趁现在把这几个小函数写好，等到内核链接完了再去找。<RefLink :id="2" preview="Clang 对独立环境所需字节操作函数的说明。" />

```bash
cd ~/cppos-lab/mine
mkdir -p base
nano base/bytes.cpp
```

请您把下面这段放在文件开头。这里笔者用了 Clang 支持的一种写法，给同一个函数另取了个汇编里的名字。咱们在 C++ 里定义 `FillBytes`，链接器见到的名字却是 `memset`。<RefLink :id="3" preview="如何在函数声明上指定汇编符号名。" />

```cpp
#include <stddef.h>
#include <stdint.h>

extern "C" void* FillBytes(void* target, int value, size_t size) asm("memset");
extern "C" void* RuntimeCopy(void* target, const void* source, size_t size) asm("memcpy");
extern "C" void* RuntimeMove(void* target, const void* source, size_t size) asm("memmove");

void* FillBytes(void* target, int value, size_t size) {
    auto* bytes = static_cast<unsigned char*>(target);
    for (size_t i = 0; i < size; ++i) {
        bytes[i] = static_cast<unsigned char>(value);
    }
    return target;
}
```

请您留意 `bytes` 的类型。咱们每给下标加 1，往后走的只有一个字节。笔者把 `value` 转成 `unsigned char`，每回循环往里写的都是这个字节。咱们用 0 来填，8 个零字节在这儿也就是一个值为零的 `uint64_t`。可要是您传进来的是 99，那 8 个字节就全成了 `0x63`，可跟刚才 `words.fill(99)` 的结果差远了。

接着请您在同一个文件里写复制。咱们给 `memcpy` 的源和目的区域不应重叠，直接从前往后走就行了。

```cpp
void* RuntimeCopy(void* target, const void* source, size_t size) {
    auto* output = static_cast<unsigned char*>(target);
    const auto* input = static_cast<const unsigned char*>(source);
    for (size_t i = 0; i < size; ++i) {
        output[i] = input[i];
    }
    return target;
}
```

可咱们写 `memmove` 的时候就得考虑两块内存重叠了。请您在纸上写下 `A B C D`，咱们试着把前三个字母一起往右挪一格。要是您一上来就把 `A` 写到 `B` 的位置，下一步咱们从哪儿读出原来的 `B` 呀？所以目的地址在后面的时候，笔者从末尾往回写。<RefLink :id="4" preview="memmove 允许源和目的内存区域重叠。" />

```cpp
void* RuntimeMove(void* target, const void* source, size_t size) {
    auto* output = static_cast<unsigned char*>(target);
    const auto* input = static_cast<const unsigned char*>(source);
    if (reinterpret_cast<uintptr_t>(output) > reinterpret_cast<uintptr_t>(input)) {
        for (size_t i = size; i > 0; --i) {
            output[i - 1] = input[i - 1];
        }
    } else {
        for (size_t i = 0; i < size; ++i) {
            output[i] = input[i];
        }
    }
    return target;
}
```

咱们倒着走时从 `size` 开始，每次访问的下标是 `i - 1`。您代入 `size = 0` 看看，头一回判断 `i > 0` 就不成立了，也就不会把无符号的 0 减成一个大数了。咱们只给裸机编译 `base/bytes.cpp`，您不用把它补进刚才 Linux 实验的编译命令里。

现在每次借出来的页都干净了。不过您回头看看 `reuse.cpp` 末尾，万一笔者在打印之前就从函数里返回了，末尾那句 `release` 还有机会执行吗？[下一篇咱们把还页的事交给一个局部对象](./05-owner.md)。

<ReferenceCard title="参考文献">
  <ReferenceItem :id="1" author="cppreference" title="std::array::fill" url="https://en.cppreference.com/w/cpp/container/array/fill.html" />
  <ReferenceItem :id="2" author="LLVM" title="Clang Compiler User’s Manual: Freestanding Builds" url="https://clang.llvm.org/docs/UsersManual.html#freestanding-builds" />
  <ReferenceItem :id="3" author="GCC" title="Controlling Names Used in Assembler Code" url="https://gcc.gnu.org/onlinedocs/gcc/Asm-Labels.html" />
  <ReferenceItem :id="4" author="cppreference" title="std::memmove" url="https://en.cppreference.com/w/cpp/string/byte/memmove.html" />
</ReferenceCard>
