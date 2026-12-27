---
title: "写一个页池，take 拿一页，release 还一页"
description: "用两个数组管理 256 个页框，按地址查回正在使用的页，在 Linux 上试着归还同一页两次。"
chapter: 2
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

# 写一个页池，take 拿一页，release 还一页

[上回咱们把一页排好了](./02-page.md)，整整 4096 字节都留给了 `words`。这回咱们把 256 个 `Page` 排成一个叫 `frames_` 的数组。笔者现在想借其中两页，第一回拿到了 `frames_[0]`，第二回可就不能再给第 0 项了。要不然您往第二页上写了一个数，再去读第一页的同一个位置，怎么也跟着改了？

咱们给这 256 页配上 256 个 `bool`。比方说您查到 `used_[0]` 是 `true`，就知道 `frames_[0]` 已经借出去了，接下来该看的是 `used_[1]`。把存页的数组、记着谁空闲的数组和借还的操作放在一起，咱们就有了个管着一批页的对象，笔者管它叫页池。

## 谁来放下这 1 MiB

请您打开上回写的头文件，找到检查页大小的 `static_assert(sizeof(Page) == memory::kPageSize);`。接下来咱们在它后面定义 `Pages`，把想让调用者做的事情写在 `public` 里。

```bash
cd ~/cppos-lab/mine
nano kernel/memory/pages.hpp
```

```cpp
void SetAccessible(const Page& page, bool enabled);

class Pages {
public:
    static Pages& self();
    Pages() = default;
    Pages(const Pages&) = delete;
    Pages& operator=(const Pages&) = delete;
    [[nodiscard]] Page* take();
    [[nodiscard]] Page* resolve(uintptr_t address);
    [[nodiscard]] bool release(Page* page);
    [[nodiscard]] size_t available() const { return memory::kPageCount - allocated_; }

private:
    Page frames_[memory::kPageCount]{};
    bool used_[memory::kPageCount]{};
    size_t allocated_ = 0;
};
```

请您找找 `frames_` 和 `used_` 末尾的 `{}`。咱们一开始就有了内容全为零的页，对应的标记也全是 `false`。笔者单独记着已经借出去多少页，这样您问还剩几页，咱们用总数减去 `allocated_` 就行了。至于为什么记借出去的数量，您看它的初值也是 0，咱们正好用得上第一站写的清零循环。

假如您把 `Pages pool;` 写进 `KernelMain`，光是里面的 `frames_` 就要占去 1 MiB。上回给内核栈留了多大来着？64 KiB。咱们哪怕只往栈里放 16 页，`16 × 4096` 字节也把它占满了，函数自己要用的栈空间又从哪儿来呢？

请您保存好头文件，再敲 `nano kernel/memory/pages.cpp` 打开对应的实现文件。咱们在开头写一个返回引用的函数，以后大家就能用 `Pages::self()` 找到同一个页池了。

```cpp
#include "kernel/memory/pages.hpp"

#include <stddef.h>
#include <stdint.h>

#include "kernel/memory/page_config.h"

Pages& Pages::self() {
    static constinit Pages g_pages;
    return g_pages;
}
```

`static` 让函数里的 `g_pages` 有了静态存储期，您从 `self()` 返回以后它照样在。咱们又用上了[第一站试过的 `constinit`](../ch01-boot/06-static-init.md)，把静态初始化的要求交给编译器检查。至于最后链接到了哪儿，笔者想等内核编出来，跟您一起去符号表里认一认。<RefLink :id="1" preview="C++23 的 constinit 要求静态初始化，不要求对象以后只读。" />

咱们返回的是 `Pages&`，请您接的时候也用 `auto& pool = Pages::self();`。如果忘了 `&`，那就要复制整个页池了。笔者在类里把复制构造和复制赋值都写成了 `= delete`，这样写错了编译器就会指出来。您当然还能另造一个 `Pages` 对象，因为默认构造函数是公开的。咱们在内核里只用 `self()` 返回的 `g_pages`。

## 把空着的那页交出来

咱们接着在 `pages.cpp` 末尾写 `take`。笔者暂时只管把页借出去，页里的内容留着不动，等会儿咱们还要看看还回来的页里留了什么。

```cpp
Page* Pages::take() {
    for (size_t i = 0; i < memory::kPageCount; ++i) {
        if (!used_[i]) {
            auto& page = frames_[i];
            used_[i] = true;
            ++allocated_;
            SetAccessible(page, true);
            return &page;
        }
    }
    return nullptr;
}
```

咱们跟着循环借两回。头一回 `i` 是 0 就找到了空页，咱们把 `used_[0]` 改成 `true`，借出去的页数也就从 0 变成了 1。等您拿到第 0 页的地址，咱们再调用一次 `take`，循环里的 `i` 可又从 0 开始了。不过这回 `!used_[0]` 不成立，到了下标 1 才能进 `if`。等 256 页都借完了，循环一次也进不了那个 `if`，咱们就拿到了空指针。

这里笔者特意给 `take` 的声明加了 `[[nodiscard]]`。您要是只写一句 `pool.take();`，就算成功了，那一页也记成借出去了，手上却没留下地址。这个标记让编译器有机会提醒咱们别丢掉结果。还页的时候也有可能出错，所以等会儿咱们也要看 `release` 的返回值。

中间多出来的 `SetAccessible` 是笔者给 Linux 测试留的。咱们把借出的那一页标成可以访问，还回来的时候再标成不能访问。眼下咱们还没用上检查工具，请您保存好 `pages.cpp`，然后敲 `nano kernel/memory/page_access.cpp` 新建内核用的空实现。笔者给两个参数加了 `[[maybe_unused]]`，让编译器知道咱们是有意不用它们的。

```cpp
#include "kernel/memory/pages.hpp"

void SetAccessible([[maybe_unused]] const Page& page, [[maybe_unused]] bool enabled) {}
```

## 您递给笔者一个地址，笔者敢不敢收

要是每回都只还刚借出去的页，咱们拿指针减去 `frames_`，就能得到数组下标了。可您完全能另外写个 `Page foreign{};`，传给 `release` 的偏偏是 `&foreign`。咱们还没检查就去算 `&foreign - frames_` 可不行，因为它们压根儿就不指向同一个数组的元素。<RefLink :id="2" preview="C++23 中两个对象指针相减对所属数组的要求。" />

请您敲 `nano kernel/memory/pages.cpp` 回到刚才的文件，咱们在 `take` 后面接着写 `resolve`。在目前的 Linux 和 RV64 环境里，笔者用 `uintptr_t` 存下指针转换成的整数，按字节地址算偏移。下一站从表里读出来的也是一个数，正好能交给 `resolve` 找回对应的 `Page`。

```cpp
Page* Pages::resolve(uintptr_t address) {
    const auto kOffset = address - reinterpret_cast<uintptr_t>(frames_);
    if (kOffset >= sizeof(frames_) || kOffset % memory::kPageSize != 0) {
        return nullptr;
    }
    const size_t kIndex = kOffset / memory::kPageSize;
    return used_[kIndex] ? &frames_[kIndex] : nullptr;
}
```

假定第一页的地址是 `0x80400000`。您拿 `0x80401000` 来，两个地址相差的 `0x1000` 正好是 4096 字节。咱们拿这个数除以页大小，得到的商是 1 而余数是 0，正好找到了下标为 1 的页首。可您要是往后再走 8 个字节，传进来的就成了 `0x80401008`。商倒是没变，余数却成了 8。要是咱们只看商就把这一页收下了，连指向第二个整数的地址也能拿来还页了。

那要是地址比第一页还小呢？咱们在 Linux 和 RV64 上做的都是无符号整数减法。您拿页首前一个字节的地址来减，得到的就是这个无符号类型能表示的最大值，早就超出了 1 MiB 的范围。另一头恰好挨着数组末尾的地址，算出来的偏移正好是 `sizeof(frames_)`，所以您看条件里还带了个等号。咱们能按字节这样算，还得看平台把指针转成整数后怎么表示地址。C++23 并没有给所有机器规定同样的表示。<RefLink :id="3" preview="指针和整数之间的 reinterpret_cast 有哪些实现相关的部分。" />

过了这两项检查，咱们才去读 `used_`。要找的页压根儿没借出去的话，就算地址对得上也只返回空指针。请您继续在文件末尾补上还页的函数。

```cpp
bool Pages::release(Page* page) {
    const auto* owned = resolve(reinterpret_cast<uintptr_t>(page));
    if (!owned) {
        return false;
    }
    SetAccessible(*owned, false);
    used_[owned - frames_] = false;
    --allocated_;
    return true;
}
```

您看，这下笔者敢写 `owned - frames_` 了。因为 `owned` 是 `resolve` 从 `frames_` 里面重新取出来的指针。咱们关掉这一页的访问标记，再去改旁边的 `used_`，不必往刚还回来的页里面写任何东西。

## 同一页连着还两次

咱们直接在 Linux 里试，这样改了几行 C++ 就能马上试一回，用不着每次都等 QEMU 把内核启动起来了。请您打开 `nano ../lab/pool.cpp`，写个很小的调用者。

```cpp
#include "kernel/memory/pages.hpp"
#include <cstdio>

int main() {
    auto& pool = Pages::self();
    auto* first = pool.take();
    auto* second = pool.take();
    if (!first || !second || first == second) return 1;
    std::printf("taken: %zu\n", pool.available());
    auto base = reinterpret_cast<uintptr_t>(first);
    std::printf("start: %d, inside: %d\n", pool.resolve(base) == first,
                pool.resolve(base + 8) != nullptr);
    if (!pool.release(first)) return 2;
    std::printf("again: %d\n", pool.release(first));
    if (!pool.release(second)) return 3;
    std::printf("returned: %zu\n", pool.available());
}
```

这回要把刚写的两个实现也交给 Clang。您要是看见链接器找不到 `SetAccessible`，就回头看看第二行末尾是不是漏了 `page_access.cpp`。

```bash
cd ~/cppos-lab/mine
clang++ -std=c++23 -I. ../lab/pool.cpp kernel/memory/pages.cpp kernel/memory/page_access.cpp \
    -o ../lab/pool
../lab/pool
```

笔者得到的是下面几行。第一行和最后一行打的都是空闲页数。

```text
taken: 254
start: 1, inside: 0
again: 0
returned: 256
```

您看中间的 `again: 0`。头一次还页已经把 `used_[0]` 改成了 `false`，第二回咱们连 `resolve` 都没通过，自然也就走不到 `--allocated_` 了。否则最后一行岂不是要多出一页来？如果程序提早回到了命令行，您紧接着敲 `echo $?`，就能用 `main` 里的 1、2、3 找到停下来的那一行。

::: warning 两次归还之间如果有人借走了这一页呢
您把第一页还了，旁人紧接着又借走了它，这时候 `used_[0]` 又成了 `true`。咱们只拿地址来查，分不出哪一个是上回留下的旧指针。您拿旧指针去还页，反倒把别人正在用的页还掉了。所以归还以后请您别再用旧指针读写或还页。眼下咱们也只能让一处代码借还页。假如两处代码同时进了 `take`，在一方还没写回 `true` 的时候，另一方就有可能读到同一个 `false` 了。
:::

刚才咱们只看了地址和页数。要是笔者在第一页上写满 99 才把它还了，您接着借到它时会看到什么？[下一篇咱们数数还有多少个 99](./04-reuse.md)。

<ReferenceCard title="参考文献">
  <ReferenceItem :id="1" author="cppreference" title="constinit specifier" url="https://en.cppreference.com/w/cpp/language/constinit.html" />
  <ReferenceItem :id="2" author="cppreference" title="Arithmetic operators: Pointer arithmetic" url="https://en.cppreference.com/w/cpp/language/operator_arithmetic.html#Pointer_arithmetic" />
  <ReferenceItem :id="3" author="cppreference" title="reinterpret_cast conversion" url="https://en.cppreference.com/w/cpp/language/reinterpret_cast.html" />
</ReferenceCard>
