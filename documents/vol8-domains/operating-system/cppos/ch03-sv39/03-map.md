---
title: "用 `map` 映射一页内存，缺了分支怎么办？"
description: "从根表第 0 项开始给 0x10000 映射一页，故意只留两张空页，检查失败后原来的表和空页数。"
chapter: 3
order: 3
tags: [host, cpp-modern, beginner, 实战]
difficulty: beginner
platform: host
cpp_standard: [23]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 用 `map` 映射一页内存，缺了分支怎么办？

咱们调用 `create()` 以后还剩 254 页，等给 `0x10000` 映射了一页，您猜还剩多少？要是只看[上回写的页池](../ch02-frames/03-pool.md)，笔者会直接拿 254 减 1。可您看[刚填好的根表](./02-kernel-tree.md)，有内容的只有通往内核的第 2 项。咱们要查的第 0 项下面连中间表都没有呀。

所以除了放数据的页，咱们还得借两页分别放中间表和底层表，算下来就剩 251 页了。那要是页池里只剩两页呢？数据页借到了，中间表也借到了，偏偏底层表没借到。笔者希望 `map` 返回 `false` 之后，您再看根表的第 0 项仍然是零，去页池里也还能借到原来的两页。

## 新借的页里怎么放代码

上一站咱们每次借到的页都是零。给用户程序放代码的时候，咱们还得把开头几个字节填进去。请您新建 `base/bytes.hpp`，留下同目录里给内核补运行库用的 `bytes.cpp`，两个文件各有各的用处。

```bash
cd ~/cppos-lab/mine
nano base/bytes.hpp
```

```cpp
#pragma once

#include <stddef.h>

#include <algorithm>

inline void CopyBytes(void* target, const void* source, size_t size) noexcept {
    if (size != 0) {
        std::copy_n(static_cast<const unsigned char*>(source), size,
                    static_cast<unsigned char*>(target));
    }
}
```

您看 `Page::words` 里一个元素就占了 8 字节，要是咱们直接拿它的元素个数当字节数，复制出来的长度可就不对了。这里把两端都转成了指向 `unsigned char` 的指针，`std::copy_n` 复制的元素数就跟字节数相同了。请您保证源和目标是两段不重叠的有效内存。要是调用 `map` 时省略了初始数据和长度，咱们用的默认长度就是 0，连 `std::copy_n` 也用不着调用了。<RefLink :id="1" preview="C++23 使用 copy_n 从起点复制指定数量的元素。" />

现在请您用 `nano kernel/memory/space.cpp` 打开实现文件。等您找到 `#include "kernel/drivers/console.hpp"`，咱们在它前面补上一行：

```cpp
#include "base/bytes.hpp"
```

咱们再找到 `using OwnedPage = ...`，把下面的函数插到它后面、匿名命名空间结束的 `}` 之前。

```cpp
uint64_t permissions(Access access) {
    switch (access) {
    case Access::kWrite:
        return kLeaf | kUser | kWrite;
    case Access::kExecute:
        return kLeaf | kUser | kExecute;
    case Access::kRead:
        return kLeaf | kUser;
    }
    return 0;
}
```

请您把 `kLeaf` 展开看看，里面已经有了 `kRead`。所以这里选 `kWrite` 给的是可读可写，选 `kExecute` 给的是可读可执行。咱们没给用户程序一页既能改又能执行的内存。那笔者把代码放进去的时候怎么办？等您写到 `map` 的末尾就看到了，咱们往刚借到的物理页里复制代码时，用户程序还没拿到这页的映射。

## 树上缺了一截，该把哪一个位置记下来

假定您只是想读 `0x10000` 处的一个字节，结果根表第 0 项是空的。要是咱们逢空就借一页补上，岂不是读一个不存在的地址也能消耗页池里的内存？笔者给 `walk` 留了个参数 `allocate`，只有建映射的时候才允许它补表。

请您把下面的 `walk` 接在 `Space::satp` 的右花括号之后。咱们拿 `allocate` 为 `false` 的情形走一遍，暂时跳过 `if (entry == 0 && allocate)` 里面的部分。

```cpp
uint64_t* Space::walk(uintptr_t address, bool allocate) const {
    if (!root_ || address < memory::kPageSize || address >= memory::kUserTop) {
        return nullptr;
    }
    Page* table = root_.get();
    Tree branch;
    uint64_t* link = nullptr;
    for (unsigned shift = kRootShift; shift > memory::kPageShift; shift -= kIndexBits) {
        auto& entry = table->words[index_of(address, shift)];
        if (entry == 0 && allocate) {
            auto* next = Pages::self().take();
            if (!next) {
                return nullptr;
            }
            if (!branch) {
                branch.reset(next);
                link = &entry;
            } else {
                entry = encode(next) | kValid;
            }
            table = next;
        } else if ((entry & (kValid | kRead)) == kValid) {
            table = frame(entry);
        } else {
            return nullptr;
        }
    }
    if (link) {
        *link = encode(branch.release()) | kValid;
    }
    return &table->words[index_of(address, memory::kPageShift)];
}
```

您把 `shift` 写到纸上，查根表用的是 30，查中间表用的是 21，减到 12 就不进循环了。因为咱们的用户页一律是 4 KiB，所以在循环里只认有效而且没有 `R` 的分支。碰上空项或者已经到了叶表项，咱们都只能返回 `nullptr`。顺利走完了循环，手里的 `table` 才是底层表。

请您再看 `return` 里的取地址符 `&`。不管传进来的是 `0x10000` 还是 `0x10003`，咱们拿到的都是底层表第 16 项的地址。哪怕里面填的还是零，咱们也找到了一个能写页号的地方。碰到空表项该怎么办？得看您是要填一项新映射还是要读已有的映射了。

现在咱们把 `allocate` 改成 `true`，从空的根表第 0 项往下走。借到了中间表，`branch.reset(next)` 就把它交给局部的 `branch` 管，`link` 记下的却是根表第 0 项的地址。您把两根指针画在纸上就看清楚了，一根指向刚借来的表，另一根指向将来要填的空项。此时 `table` 已经指向中间表了，根表的第 0 项却还是零。

等咱们第二次进循环，要填的就是中间表的第 0 项了。如果借到了底层表，咱们直接把它的页号写进去也没关系，因为从根表还找不到新借的中间表。出了循环才往 `*link` 写入中间表的页号。反过来要是页池空了，您看 `return nullptr` 之前可有一句改过根表？局部的 `branch` 会按[上一篇写的删除器](./02-kernel-tree.md)把中间表还了，咱们也就不用回头去擦根表了。<RefLink :id="2" preview="unique_ptr 析构时会对仍持有的对象调用删除器。" />

还有个走法笔者想请您自己试一遍。已经映射了 `0x10000`，接着要给 `0x200000` 建映射了，咱们第一回循环跟着根表走就行，第二回才遇到了空项。那 `link` 记的是哪一项？这回它指向现有中间表的第 1 项，`branch` 管的也就只剩一张底层表。

## 数据页什么时候交出去

请您继续往文件末尾写。咱们刚才只看了借表的过程，要是等 `walk` 把缺的分支接好了才去借数据页，偏偏又没借到怎么办？笔者干脆把借数据页的动作放在了 `walk` 前面。

```cpp
bool Space::map(uintptr_t address, Access access, const void* bytes, size_t size) {
    const auto kFlags = permissions(access);
    if (address % memory::kPageSize != 0 || size > memory::kPageSize || (size != 0 && !bytes) ||
        kFlags == 0) {
        return false;
    }
    OwnedPage page(Pages::self().take());
    if (!page) {
        return false;
    }
    auto* entry = walk(address, true);
    if (!entry || *entry != 0) {
        return false;
    }
    CopyBytes(page.get(), bytes, size);
    *entry = encode(page.release()) | kFlags;
    return true;
}
```

您可以拿 `0x10003` 和 `0x10000` 对照着读。前者离页首还差了 3 字节，咱们在取余的地方就拒绝了它。要是您拿 `0x10000` 重复建映射，`walk` 找到的还是第 16 项，不过 `*entry` 已经不是零了。咱们把新借的页交给局部的 `OwnedPage` 去还，原来的数据和权限都没动。只有找到了空的底层表项，咱们才复制初值并用 `page.release()` 交出数据页，往后就由树的删除器负责归还了。

::: warning 这段代码按单个执行者来写
`walk` 把分支接上去的时候，咱们还没给叶表项填页号，得等 `map` 复制完了初值才能填。眼下没有别的执行者同时修改这棵树。要是您让两个处理器同时来映射同一页，它们都可能看见空的叶表项，光靠局部的 `unique_ptr` 可管不了谁来写。
:::

## 故意少留一页

请您用 `nano ~/cppos-lab/lab/short.cpp` 新建下面的实验。笔者特意把 `Check(root->words[0] == 0)` 放在归还别的页之前。因为就算空页数回到了 2，咱们也得防着根表里还留着一个指向已归还页的地址。

```cpp
#include "kernel/memory/space.hpp"
#include "test/check.hpp"
#include <array>
#include <cstdio>

int main() {
    auto& pool = Pages::self();
    Space space;
    Check(space.create());
    auto* root = pool.resolve((space.satp() & ((1ULL << 44) - 1)) << 12);
    Check(root != nullptr);
    std::array<Page*, memory::kPageCount> held{};
    size_t count = 0;
    while (pool.available() > 2) {
        auto* page = pool.take();
        Check(page != nullptr);
        held[count++] = page;
    }
    Check(!space.map(memory::kImageBegin, Access::kWrite));
    Check(root->words[0] == 0);
    Check(pool.available() == 2);
    while (count != 0) {
        Check(pool.release(held[--count]));
    }
    Check(space.map(0x10000, Access::kWrite));
    Check(!space.map(0x10000, Access::kRead));
    std::printf("%zu\n", pool.available());
    Check(space.map(0x11000, Access::kRead));
    std::printf("%zu\n", pool.available());
    Check(space.map(0x200000, Access::kExecute, "rx", sizeof("rx")));
    std::printf("%zu\n", pool.available());
}
```

```bash
cd ~/cppos-lab/mine
clang++ -std=c++23 -I. -g -fsanitize=address,undefined ../lab/short.cpp \
    kernel/memory/{pages,space}.cpp test/poison.cpp -o ../lab/short && ../lab/short
```

笔者这里依次剩 251、250、248 页。中间只少了一页，因为 `0x11000` 紧挨着原来的页，咱们连底层表都能接着用。到了 `0x200000`，咱们就得另借一张底层表了，所以除了存放 `"rx"` 的数据页，又多用了一页。

如果您头一回读到的是 250，请看看重复映射返回 `false` 的时候，是不是已经提前调用了 `page.release()`。要是根表的第 0 项没能保持为零，咱们回到 `if (!branch)` 看看，那里该记下来的是 `&entry`，可别急着给 `entry` 赋值呀。

现在请您从 `0x10fff` 往后数两个字节。头一个落在刚才的可写页里，第二个却到了只读的 `0x11000`。咱们能在写了第一个字节以后才说写不进去吗？[下一篇咱们把整个请求交给 `write`](./04-copy.md)。

<ReferenceCard title="参考文献">
  <ReferenceItem :id="1" author="cppreference" title="std::copy_n" url="https://en.cppreference.com/w/cpp/algorithm/copy_n.html" />
  <ReferenceItem :id="2" author="cppreference" title="std::unique_ptr" url="https://en.cppreference.com/w/cpp/memory/unique_ptr.html" />
</ReferenceCard>
