---
title: "给内核建一棵页表，恒等映射原样写进去"
description: "用两张表记下内核的两段 2 MiB 映射，在 Linux 里沿根表找到代码和数据表项。"
chapter: 3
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

# 给内核建一棵页表，恒等映射原样写进去

咱们要给 `0x10000` 找一页内存，怎么笔者反倒从 `0x80200000` 写起了？假定您只给 `0x10000` 建了映射，就让处理器按咱们的表去取内核的下一条指令。请您拿内核入口附近的地址[算一下根表下标](./01-page-number.md)，算出来的是 2。可咱们刚才只动过第 0 项啊，处理器连内核的指令都取不到了。

还记得咱们在链接脚本里给 `.text` 定的起始地址吗？内核的第一条指令已经在 `0x80200000` 了。笔者希望处理器拿 `0x80200000` 查完表，得到的物理地址仍然是 `0x80200000`。您往 `0x80400000` 开始的页池写数据，也得写到原来的地方。虚拟地址和物理地址相等的映射，咱们叫它**恒等映射**。

那费劲查一回表到底图什么呢？如果有人想往同一个地址写数据，咱们可不希望他改了正在执行的指令。页表里就有几个位专门管访问的权限。等咱们给另一个程序也建一份页表，只要在它的表项里也填上原来的地址和权限就够了，完全用不着复制一份内核的代码和数据。

## 中间那一项能不能直接填物理地址？

请您算一下 `kKernelRegion` 的值 `0x200000` 是多大。刚好是 `512 × 4096` 字节呀，咱们要是按 4 KiB 一页来填，光内核代码这边就要填满一张底层表了。既然整段的物理地址都挨着，用的又是相同的权限，咱们能不能把起始地址直接记在中间表里呢？

Sv39 允许咱们这么做。您看表项最低的四位，`V` 是表项的有效位，`R`、`W`、`X` 管的是读、写和执行。咱们填好了页号以后，如果只把 `V` 置成了 1，查表的时候就得拿页号去找下一级表。要是在合法有效的表项里还开了 `R` 或 `X`，咱们就查到头了。这就是咱们常说的**叶表项**。您可别只开 `W` 而不开 `R`，规范把这个组合保留了下来，处理器查到它就要报缺页异常了。<RefLink :id="1" preview="Sv39 各级叶表项的对齐和读写执行权限。" />

咱们在中间表就找到了叶表项，原来要拿去查底层表的 9 位就和低 12 位合在一起，成了大页里的 21 位偏移量。所以虚拟页首和物理页首都得按 2 MiB 对齐。您拿 `0x80201234` 试试，根表的第 2 项指向中间表，中间表的第 1 项给出 `0x80200000`，加上偏移量 `0x1234` 就回到了原地址。

再往后到 `0x80400000` 就是中间表的第 2 项了。请您对照 `scripts/kernel.ld` 里的两处地址检查，看看咱们为什么不许 `.rodata` 的末尾越过 `kKernelData`，也不许栈顶越过后一个大页的末尾。因为前一个大页咱们只许读和执行，后一个才是可以写的地方。要是栈顶越了界，咱们压栈时可能连映射都找不到。

## 给每棵树留一个根

请您新建 `kernel/memory/space.hpp`。从根表的各个表项往下找，每一项都可以有自己的下一级表，所以咱们也管整份页表叫一棵树。笔者让一个 `Space` 管一棵树。咱们这回只调用 `create`、`satp` 和 `reset`，后面添用户页用的几个函数也一并声明在这里了。

```bash
cd ~/cppos-lab/mine
nano kernel/memory/space.hpp
```

```cpp
#pragma once

#include <stddef.h>
#include <stdint.h>

#include <memory>

#include "kernel/memory/pages.hpp"

enum class Access : uint8_t {
    kRead,
    kWrite,
    kExecute,
};

class Space {
public:
    [[nodiscard]] bool create();
    void reset() { root_.reset(); }
    [[nodiscard]] uintptr_t satp() const;
    [[nodiscard]] bool map(uintptr_t address, Access access, const void* bytes = nullptr,
                           size_t size = 0);
    [[nodiscard]] bool read(void* dest, uintptr_t source, size_t size) const;
    [[nodiscard]] bool write(uintptr_t dest, const void* source, size_t size) const;
    [[nodiscard]] bool string(char* dest, uintptr_t source, size_t capacity) const;

private:
    struct ReleaseTree {
        void operator()(Page* table) const noexcept;
    };
    using Tree = std::unique_ptr<Page, ReleaseTree>;
    [[nodiscard]] uint64_t* walk(uintptr_t address, bool allocate) const;
    [[nodiscard]] bool check(uintptr_t address, size_t size, bool writing) const;
    Tree root_;
};
```

上回咱们让一个 `unique_ptr` 管一页，出了花括号还一页。现在 `root_` 管的是根表的指针，可您要是只还根表，谁还知道下面的中间表在哪儿呢？笔者给它换了个删除器 `ReleaseTree`，把顺着表项往下找的事也交给它。

请您用 `nano kernel/memory/space.cpp` 新建实现文件。从这里往下的代码按顺序接到这个文件里。咱们把前一篇验算过的 `index_of` 搬过来，再试试看表项里的地址怎么放。

```cpp
#include "kernel/memory/space.hpp"

#include <stddef.h>
#include <stdint.h>

#include <algorithm>
#include <bit>
#include <memory>
#include <span>
#include <utility>

#include "kernel/drivers/console.hpp"
#include "kernel/memory/page_config.h"
#include "kernel/memory/pages.hpp"

namespace {
constexpr uint64_t kValid    = 1U << 0U;
constexpr uint64_t kRead     = 1U << 1U;
constexpr uint64_t kWrite    = 1U << 2U;
constexpr uint64_t kExecute  = 1U << 3U;
constexpr uint64_t kUser     = 1U << 4U;
constexpr uint64_t kAccessed = 1U << 6U;
constexpr uint64_t kDirty    = 1U << 7U;
constexpr uint64_t kLeaf     = kValid | kRead | kAccessed | kDirty;
constexpr unsigned kPpnShift = 10;
constexpr unsigned kIndexBits = std::countr_zero(memory::kEntriesPerPage);
constexpr unsigned kMiddleShift = memory::kPageShift + kIndexBits;
constexpr unsigned kRootShift = kMiddleShift + kIndexBits;
constexpr uintptr_t kSatpSv39 = 8ULL << 60U;
static_assert(std::has_single_bit(memory::kEntriesPerPage));

constexpr size_t index_of(uintptr_t address, unsigned shift) {
    return (address >> shift) & (memory::kEntriesPerPage - 1U);
}

constexpr uint64_t encode(uintptr_t address) {
    return (address >> memory::kPageShift) << kPpnShift;
}

uint64_t encode(const Page* page) {
    return encode(reinterpret_cast<uintptr_t>(page));
}

Page* frame(uint64_t entry) {
    auto* page = Pages::self().resolve((entry >> kPpnShift) << memory::kPageShift);
    Require(page != nullptr, "invalid physical frame");
    return page;
}
```

为什么刚右移了 12 位，咱们又左移 10 位？您拿 `0x80200000` 在纸上算一下，去掉低 12 位得到的物理页号（PPN）是 `0x80200`。表项留给页号的位置从第 10 位开始，所以放进去就成了 `0x20080000`。咱们把代码页的 `V`、`R`、`X` 和 `A`、`D` 置成 1，得到的表项就是 `0x200800cb`。要是写进去的是页首地址和权限按位或的结果，您再按 `frame` 里的方向还原，地址就不对了。

咱们暂时不用 `A` 和 `D` 统计哪些页访问过、哪些页写过，所以填叶表项时就把两位都置成了 1。您看代码页虽然有 `D`，但是决定能不能写的 `W` 仍然是 0。咱们也没给内核的两个叶表项加上 `U`，所以等启用了分页，用户态的程序就不能借它们访问内核了。

反过来呢？在内核运行的主管态，咱们能直接拿用户地址读数据吗？开了分页以后还得看主管态的控制位 `SUM`。只要它的值是零，哪怕用户页的 `R` 是 1，咱们也不能直接从这个用户地址加载数据。即便您打开了 `SUM`，处在主管态的处理器也不能从用户页取指令。眼下咱们连分页都没开，稍后读用户数据靠的是自己检查 `U` 再去页池找页。

## Tree 要还几页

请您接着写。`ReleasePage` 用的还是上回 `boot/kernel.cpp` 里的写法，原文件里的定义也留着，等咱们换启动实验时再拿掉。下面 `using` 后的 `}` 结束的是刚才的匿名命名空间。

```cpp
struct ReleasePage {
    void operator()(Page* page) const noexcept {
        Require(Pages::self().release(page), "invalid page release");
    }
};
using OwnedPage = std::unique_ptr<Page, ReleasePage>;
}

void Space::ReleaseTree::operator()(Page* table) const noexcept {
    for (const auto kEntry : table->words) {
        if ((kEntry & kValid) == 0) {
            continue;
        }
        if ((kEntry & kRead) == 0) {
            (*this)(frame(kEntry));
        } else if ((kEntry & kUser) != 0) {
            ReleasePage{}(frame(kEntry));
        }
    }
    ReleasePage{}(table);
}
```

请您跟着刚才算的下标走一遍。根表里唯一有效的是第 2 项，因为它的 `R` 是 0，所以咱们带着中间表的地址再调用一遍删除器。到了中间表，第 1 项和第 2 项的 `R` 都是 1，而 `U` 都是 0。您看哪个分支能进得去？两个都进不了。内核在咱们借表之前就已经在运行了，总不能把它还给页池吧。中间表的循环结束时还掉的是中间表，咱们退回到外层把剩下的根表项看完，才轮到了根表自己。

::: warning 只拿 R 认叶子有前提
咱们用 `kLeaf` 填出的叶表项都允许读，连代码页也开了 `R`。Sv39 还允许只能执行的页，您要是也想支持它，就得把查表和回收时判断叶表项的条件一起改了。`frame` 只认页池里借出去的页，不能把内核大页的表项也交给它解析。
:::

## 把两段地址放到各自的位置

现在请您接着写 `create`。笔者把两页都借到手以后才开始填。上站的 `take` 已经把页清过零了，咱们只要往两张表里合计写三项。

```cpp
bool Space::create() {
    if (root_) {
        return false;
    }
    Tree root(Pages::self().take());
    Tree supervisor(Pages::self().take());
    if (!root || !supervisor) {
        return false;
    }
    constexpr auto kRoot = index_of(memory::kKernelText, kRootShift);
    constexpr auto kText = index_of(memory::kKernelText, kMiddleShift);
    constexpr auto kData = index_of(memory::kKernelData, kMiddleShift);
    static_assert(kRoot == index_of(memory::kKernelData, kRootShift) && kText != kData);
    supervisor->words[kText] = encode(memory::kKernelText) | kLeaf | kExecute;
    supervisor->words[kData] = encode(memory::kKernelData) | kLeaf | kWrite;
    root->words[kRoot] = encode(supervisor.release()) | kValid;
    root_ = std::move(root);
    return true;
}

uintptr_t Space::satp() const {
    if (!root_) {
        return 0;
    }
    return kSatpSv39 | (reinterpret_cast<uintptr_t>(root_.get()) >> memory::kPageShift);
}
```

请您把 `supervisor.release()` 和上回的 `pool.release(page)` 对比一下。后者把页还给了页池，咱们在 C++23 里调用的 `unique_ptr::release()` 却只交出了指针，原来的智能指针从此不管它了。咱们把指针编码后写进根表，往后 `ReleaseTree` 就能顺着根表的第 2 项找回中间表。要是您换成 `get()`，局部变量 `supervisor` 还管着中间表的归还，刚出 `create` 就把中间表还掉了。<RefLink :id="2" preview="unique_ptr::release 返回原指针并放弃所有权。" />

处理器又怎么知道根表在哪儿？以后咱们要把根表的物理页号告诉它，用的就是 `satp` 寄存器。您看同名函数算出来的数，最高 4 位的 8 表示 Sv39，中间留给地址空间标识的位都填了零，最低 44 位放的是根表页号。这里到 `return` 就结束了，您找不到一条写寄存器的指令。

## 不用等开机，现在就读出那两项

请您用 `nano ~/cppos-lab/lab/root.cpp` 写个小程序。在 Linux 下咱们借进程里的页地址代替物理地址，按相同的规则编码再还原。还原出来的地址能拿去查 `Pages::resolve`，您可别把它当成 RV64 上的物理地址。

```cpp
#include "kernel/memory/space.hpp"
#include "test/check.hpp"
#include <cstdio>

int main() {
    auto& pool = Pages::self();
    Space space;
    Check(space.create());
    Check(!space.create());
    auto* root = pool.resolve((space.satp() & ((1ULL << 44) - 1)) << 12);
    Check(root != nullptr);
    auto* middle = pool.resolve((root->words[2] >> 10) << 12);
    Check(middle != nullptr);
    Check(middle->words[1] == 0x200800cb);
    Check(middle->words[2] == 0x201000c7);
    std::printf("%zu\n", pool.available());
    space.reset();
    std::printf("%zu\n", pool.available());
}
```

咱们借用上站 `test/poison.cpp` 里的 `Require` 和页访问检查。请您回到工程根目录编译，后面的几个小实验也用这个办法。

```bash
cd ~/cppos-lab/mine
clang++ -std=c++23 -I. -g -fsanitize=address,undefined ../lab/root.cpp \
    kernel/memory/{pages,space}.cpp test/poison.cpp -o ../lab/root && ../lab/root
```

笔者这里建好表以后剩 254 页，`reset` 以后又回到了 256 页。您算算咱们只花了 8 KiB 放表，表里记下的却是两段各 2 MiB 的映射。要是检查在 `middle != nullptr` 停住了，请您查查根表下标是不是 2，再看看 `supervisor` 交出了所有权没有。要是只差表项末尾的 `cb` 和 `c7`，咱们把两数按位异或，差的 `0x0c` 正好是执行位和写位。

请您在 `space.reset()` 前面加一句 `Check(root->words[0] == 0);` 再跑一回。咱们还没动过第 0 项，[下一篇咱们往这里添用户页](./03-map.md)。要是您把检查放到了 `reset` 后面，根表可就已经还掉了。

<ReferenceCard title="参考文献">
  <ReferenceItem :id="1" author="RISC-V International" title="Supervisor-Level ISA · satp, Virtual Address Translation Process, Sv39" url="https://docs.riscv.org/reference/isa/v20240411/priv/supervisor.html" />
  <ReferenceItem :id="2" author="cppreference" title="std::unique_ptr::release" url="https://en.cppreference.com/w/cpp/memory/unique_ptr/release.html" />
</ReferenceCard>
