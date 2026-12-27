---
title: "用软件查表写 `read` 和 `write`，跨页的请求按页逐段搬"
description: "检查整个用户缓冲区后用 span 分页复制。把第二页放到别处，检查写失败后第一个字节有没有变。"
chapter: 3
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

# 用软件查表写 `read` 和 `write`，跨页的请求按页逐段搬

请您接着[上回最后的例子](./03-map.md)往下想。咱们想从 `0x10fff` 开始写入 `"x"`，连同末尾的零一共两个字节。存放 `x` 的地方倒是能写，可末尾的零要放在哪里呢？刚好落在只读页的开头 `0x11000`。

要是咱们每查到一页就往里面写，等发现第二页不能写的时候，`x` 已经写进去了。就算 `write` 返回了 `false`，您还能从 `0x10fff` 读到原来的字节吗？笔者希望因为权限不够而失败的写入，连第一个字节也别改了。为此咱们得多走一遍页表。

## 第一遍咱们只问能不能写

请您打开 `kernel/memory/space.cpp`，今天写的函数都接在 `map` 后面。咱们把读写两种检查合到 `check` 里，`writing` 表示这次要不要改用户页里的内容。

```bash
cd ~/cppos-lab/mine
nano kernel/memory/space.cpp
```

```cpp
bool Space::check(uintptr_t address, size_t size, bool writing) const {
    if (address >= memory::kUserTop || size > memory::kUserTop - address) {
        return false;
    }
    const auto kNeed = kValid | kRead | kUser | (writing ? kWrite : 0U);
    for (uintptr_t cursor = address; cursor < address + size;
         cursor += memory::kPageSize - (cursor % memory::kPageSize)) {
        const auto* entry = walk(cursor, false);
        if (!entry || (*entry & kNeed) != kNeed) {
            return false;
        }
    }
    return true;
}
```

您要是直接写 `address + size > memory::kUserTop`，笔者就给它传个 `0x10000`，再配上 `size_t` 能表示的最大长度 `SIZE_MAX`。在咱们的 64 位环境下，无符号数相加的结果绕回了 `0xffff`，居然比起点还小了。连循环条件 `cursor < address + size` 都不成立了，咱们一页没查就能走到 `return true`。<RefLink :id="1" preview="C++ 无符号整数算术按类型宽度取模。" />

所以笔者把问题反过来问了。从您给的起点到用户区上界还容得下几个字节？确认了起点小于 `kUserTop`，咱们就能放心地做减法。只有请求的长度没超过剩下的空间，您才会在循环里看到刚才的加法。

接着请您取 `cursor = 0x10fff`，页内剩下的长度是 `4096 - 4095` 个字节。咱们只加 1 就到了 `0x11000`，还没到循环的终点 `0x11001`，所以得再查一次。若您每回都加 4096，第二回就到 `0x11fff` 了，连循环都进不去了，第二页的权限也就没查。

这里咱们查的是用户程序交来的地址。内核的数据段也能读写，可咱们不能让用户程序把它当自己的缓冲区。`walk` 限制了用户地址的范围，查到的表项还得有 `U`。写的时候 `kNeed` 是 `0x17`，您把有效位的 `0x01`、读权限的 `0x02`、用户位的 `0x10` 和写权限的 `0x04` 加起来就看出来了。

为什么不直接比较 `*entry == kNeed` 呢？上回咱们把物理页号也写进表项了呀。`*entry & kNeed` 只留下咱们要检查的位，少了任何一位都不会等于 `kNeed`。要读同一页的时候，咱们去掉写权限的要求就行了。

您要是传了长度 0，只要给的起点低于 `kUserTop`，`check` 就跳过循环直接返回 `true` 了。所以咱们不能靠一次零长度读来判断某个地址有没有映射。要问某一页读不读得了，请您至少读一个字节。

## 第二遍从哪儿开始复制

请您看看 `read` 的两个地址。`source` 是用户程序眼里的整数地址，`dest` 是咱们在内核或者 Linux 测试程序里准备好的缓冲区指针。哪一个能直接交给 `CopyBytes`？

```cpp
bool Space::read(void* dest, uintptr_t source, size_t size) const {
    if ((!dest && size != 0) || !check(source, size, false)) {
        return false;
    }
    std::span output(static_cast<unsigned char*>(dest), size);
    while (!output.empty()) {
        const auto* page = frame(*walk(source, false));
        const auto kBytes =
            std::as_bytes(std::span(page->words)).subspan(source % memory::kPageSize);
        const size_t kCount = std::min(output.size(), kBytes.size());
        CopyBytes(output.data(), kBytes.data(), kCount);
        output = output.subspan(kCount);
        source += kCount;
    }
    return true;
}
```

您看 `dest` 可以直接用，`source` 却得交给咱们写的 `walk`。把返回的指针解引用就拿到了表项，再用 `frame` 找到页池里的 `Page`。到这里咱们拿到的是页首，距想读的字节还差一个页内偏移量。

`page->words` 的元素是 64 位整数，您要是拿偏移量 4095 去做 `subspan`，跳过的可就是 4095 个整数了，一页总共才 512 个呀。所以咱们用 `std::as_bytes` 把它看成连续的 4096 个字节，再用 `subspan` 略过开头的 4095 个字节，剩下的恰好就是页尾的一个字节。<RefLink :id="3" preview="as_bytes 与 as_writable_bytes 返回按字节访问的视图。" />

咱们在 C++23 里用的 `std::span` 从 C++20 就有了。它让咱们用一段连续的元素和长度来描述缓冲区，`output = output.subspan(kCount)` 只把接下来要填的范围往后挪，刚才填好的字节还在原处。<RefLink :id="2" preview="span 的子范围及按字节查看对象表示的函数。" />

如果您从一页倒数第二个字节读六个字节，头一回 `output.size()` 给的是 6，`kBytes.size()` 给的是 2，所以咱们只取 2。接着变的是虚拟地址 `source`。您可别顺着刚才的 `Page` 往后读，咱们得拿新的 `source` 重新查表，才能知道下一页的内容放在哪儿。新页从头读能拿到的有 4096 字节，可 `output` 只剩了 4 个位置，所以这回取 4 就够了。

请您把方向反过来写 `write`。这回用户地址在 `dest`，咱们要改页里的内容，所以用 `as_writable_bytes`。别忘了把 `check` 最后那个参数也改过来。

```cpp
bool Space::write(uintptr_t dest, const void* source, size_t size) const {
    if ((!source && size != 0) || !check(dest, size, true)) {
        return false;
    }
    std::span input(static_cast<const unsigned char*>(source), size);
    while (!input.empty()) {
        auto* page = frame(*walk(dest, false));
        const auto kBytes =
            std::as_writable_bytes(std::span(page->words)).subspan(dest % memory::kPageSize);
        const size_t kCount = std::min(input.size(), kBytes.size());
        CopyBytes(kBytes.data(), input.data(), kCount);
        input = input.subspan(kCount);
        dest += kCount;
    }
    return true;
}
```

::: warning 第二次查表为什么敢直接解引用
从 `check` 开始到复制结束的这段时间里，咱们没有别的代码在撤销映射或者改权限。您如果允许并发撤销映射，就得保证复制期间查到的页仍然有效。咱们也只查了用户地址这一边，另一边的普通指针得由调用者保证空间够大，而且和用户页不重叠。
:::

## 只知道字符串最多有多长怎么办

假设您要从 `0x10ffe` 读一个字符串，页尾刚好放了 `'a'` 和一个零，咱们没给下一页建映射。手里的数组倒是能放 32 个字符，可您要是请 `read` 一次读满，它查不到下一页的映射就会返回 `false`。咱们明明读到第二个字节就该停了呀。笔者这里宁愿多查几次表，每次只让 `read` 取一个字节回来看看是不是结尾的零。

```cpp
bool Space::string(char* dest, uintptr_t source, size_t capacity) const {
    for (size_t i = 0; i < capacity; ++i) {
        if (!read(dest + i, source + i, 1)) {
            return false;
        }
        if (dest[i] == '\0') {
            return true;
        }
    }
    return false;
}
```

请您留意，`string` 跟一次 `read` 的保证不同。要是把容量用完了还没找到零，`string` 返回的是 `false`，可前面读过的字节已经写进了 `dest`。所以咱们得给它传足够大的有效数组，等它返回了 `true` 才能把数组交给 `Print` 当字符串打印。

## 虚拟地址挨着，物理页隔了一页

要是虚拟地址挨着的两页恰好在页池里也挨着，咱们一口气复制六个字节也可能读出正确的结果。请您用 `nano ~/cppos-lab/lab/copy.cpp` 写下面的实验，笔者打算在两个数据页中间夹一页放 `!`，看看跨页写入会不会把它改了。

您可能奇怪笔者怎么从 `0x12000` 开始映射。还记得头一回 `map` 借页的次序吗？咱们借到数据页以后还要借中间表和底层表，直接从 `0x10000` 开始的话，紧挨着它的就成了中间表。让只读的 `0x12000` 把建表的事做完，后面的三次 `map` 才能每次只借一页。

```cpp
#include "kernel/memory/space.hpp"
#include "test/check.hpp"
#include <cstring>

int main() {
    Space space;
    Check(space.create());
    Check(space.map(0x12000, Access::kRead));
    Check(space.map(0x10000, Access::kWrite));
    Check(space.map(0x13000, Access::kRead, "!", 2));
    Check(space.map(0x11000, Access::kWrite));
    char text[6]{};
    Check(space.write(0x10ffe, "abcde", 6));
    Check(space.read(text, 0x10ffe, 6));
    Check(std::strcmp(text, "abcde") == 0);
    Check(space.read(text, 0x13000, 1) && text[0] == '!');
    Check(space.read(text, 0x11000, 4) && std::memcmp(text, "cde", 4) == 0);
    Check(space.write(0x11fff, "Q", 1));
    Check(!space.write(0x11fff, "x", 2));
    Check(space.read(text, 0x11fff, 1) && text[0] == 'Q');
}
```

```bash
cd ~/cppos-lab/mine
clang++ -std=c++23 -I. -g -fsanitize=address,undefined ../lab/copy.cpp \
    kernel/memory/{pages,space}.cpp test/poison.cpp -o ../lab/copy && ../lab/copy && echo OK
```

笔者这里跑出了 `OK`。咱们用的页池总是从头找空位，所以您从根表占的第 0 页往后数，`0x10000`、`0x13000` 和 `0x11000` 用的正好是第 5、6、7 页。要是第 6 页的 `!` 不见了，您就回去查 `write` 每回传给 `CopyBytes` 的长度。

笔者还特意从 `0x11000` 单独读了四个字节，连 `cde` 后面的零也一并比较了。因为万一 `read` 和 `write` 都忘了在页尾换页，光看整串读回来的内容可能还看不出来。

开头举例用的只读页在 `0x11000`，实验里咱们把它挪到了 `0x12000`，所以这回要保护的是 `0x11fff` 处的 `Q`。您要是读不回 `Q`，就看看 `check` 有没有在复制之前查到 `0x12000` 的权限。

要是连根表都换了，您还能读到刚才写进去的六个字节吗？[下一篇咱们把两棵树摆到一起](./05-two-spaces.md)，也把刚才练过的跨页读写加回 CMake 的测试里。

<ReferenceCard title="参考文献">
  <ReferenceItem :id="1" author="cppreference" title="Fundamental types · Unsigned integers" url="https://en.cppreference.com/w/cpp/language/types.html" />
  <ReferenceItem :id="2" author="cppreference" title="std::span" url="https://en.cppreference.com/w/cpp/container/span.html" />
  <ReferenceItem :id="3" author="cppreference" title="std::as_bytes, std::as_writable_bytes" url="https://en.cppreference.com/w/cpp/container/span/as_bytes.html" />
</ReferenceCard>
