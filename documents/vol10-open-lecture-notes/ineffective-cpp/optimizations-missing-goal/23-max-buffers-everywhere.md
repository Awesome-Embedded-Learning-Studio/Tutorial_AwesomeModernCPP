---
title: "一千个连接，每个缓冲区都开到 1 MB：省下的几次扩容换不回 1 GB 的常驻内存"
description: "要给一千个网络连接各备一个接收缓冲区，怕不够用，每个都开到 1 MB。可实际平均每个连接只用 4 KB，峰值不到 8 KB。一千个 1 MB 是 1 GB，建这些缓冲区要 284 到 462 毫秒（1 GB 的内存要清零），之后绝大部分永远碰不到。按需增长，初始 4 KB 不够才长到需要的长度，总共 4 MB，建 1 毫秒。省下的那几次扩容换 1 GB 的常驻内存，不值。-Wall 不报，这是合法代码只是浪费。"
chapter: 16
order: 23
difficulty: intermediate
platform: host
reading_time_minutes: 7
tags:
  - host
  - cpp-modern
  - intermediate
  - vector
  - 内存管理
prerequisites:
  - "卷一·ch04: 指针基础"
related:
  - "拼一条日志，申请了三回内存：用 + 连接 string 的隐形代价"
cpp_standard: [17]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 一千个连接，每个缓冲区都开到 1 MB：省下的几次扩容换不回 1 GB 的常驻内存

这一篇是 Ineffective C++ 的第二十三案，排在没有达到预期的优化组的第一篇。给缓冲区留足余量当然是个好习惯，可留足留到什么程度，得看咱们实际用多少。

## 一段看起来很合理的余量

咱们要看的代码在 `code/volumn_codes/ineffective-cpp/23-max-buffers-everywhere/`，写它的人要给一千个网络连接各备一个接收缓冲区，怕的是某个连接来大包，所以每个都开到 1 MB。程序重载了 `operator new` 数申请了几回多少字节，`ineffective.cpp` 开头 9 行注释加一个空行省了：

```cpp
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <new>
#include <random>
#include <vector>

// GCC 16 对 aligned_alloc 配 free 报 -Wmismatched-new-delete，是一对合法组合，这里关掉
#if defined(__GNUC__) && !defined(__clang__)
#pragma GCC diagnostic ignored "-Wmismatched-new-delete"
#endif
static long g_allocs = 0, g_bytes = 0;
void* operator new(std::size_t sz) {
    ++g_allocs;
    g_bytes += static_cast<long>(sz);
    void* p = std::aligned_alloc(alignof(std::max_align_t), (sz + 15) & ~size_t(15));
    if (p) return p;
    throw std::bad_alloc();
}
void operator delete(void* p) noexcept { std::free(p); }
void operator delete(void* p, std::size_t) noexcept { std::free(p); }
void operator delete(void* p, const std::nothrow_t&) noexcept { std::free(p); }

int main() {
    constexpr int CONNS = 1000;
    std::mt19937 rng(9);

    g_allocs = 0; g_bytes = 0;
    auto t0 = std::chrono::steady_clock::now();
    std::vector<std::vector<char>> bufs(CONNS);
    for (auto& b : bufs) b.resize(1024 * 1024);         // 全开 1 MB
    auto t1 = std::chrono::steady_clock::now();
    std::printf("max-buffers: allocs=%ld bytes=%ld (%.0f MB) build=%lld us\n",
                g_allocs, g_bytes, static_cast<double>(g_bytes) / 1e6,
                static_cast<long long>(std::chrono::duration_cast<std::chrono::microseconds>(t1 - t0).count()));

    long long touched = 0;
    t0 = std::chrono::steady_clock::now();
    for (auto& b : bufs) {
        int n = 1000 + static_cast<int>(rng() % 7000);   // 实际平均写 4 KB
        for (int i = 0; i < n; ++i) b[i] = 1;
        touched += n;
    }
    t1 = std::chrono::steady_clock::now();
    std::printf("max-buffers: write ~4KB each: %lld us (touched=%lld)\n",
                static_cast<long long>(std::chrono::duration_cast<std::chrono::microseconds>(t1 - t0).count()), touched);
    return 0;
}
```

咱们用 g++ 开 `-O2` 编了跑三遍，头一遍的输出是下面两行：

```text
max-buffers: allocs=1001 bytes=1048600000 (1049 MB) build=461773 us
max-buffers: write ~4KB each: 316 us (touched=4417442)
```

一千个 1 MB 的缓冲区申请了 1049 MB，建了 462 毫秒（三遍波动挺大，后两遍的数字是 284 和 287 毫秒）。可实际写进去的只有 4417442 字节，不过 4 MB 多一点。咱们编译时开着 `-Wall -Wextra`，等到的警告一个都没有。

## 1 GB 去哪了

咱们翻了一下 cppreference 对 `vector::resize` 的说明，里面写的是：

```text
If value-initialization in overload (1) is undesirable, for example, if the elements are of non-class type and zeroing out is not needed, it can be avoided by providing a custom Allocator::construct.
```

它明说了 `resize` 会把新元素值初始化，`char` 的值初始化就是填零。咱们给一千个 `vector<char>` 各 `resize(1024 * 1024)`，是一 GB 的 `memset(0)`。咱们在程序建完缓冲区、还没写任何字节的时候看了一下 `/proc/self/status` 的 `VmRSS`，这一行读出来的就是进程此刻真正驻留在物理内存里的量，从 3732 kB 涨到了 1032080 kB，一 GB 真的驻留了，这个观察咱们记作 VmRSS 对照。malloc 对照这边用 `malloc` 不清零的话，申请了 1000 MB 其实只驻留 8060 kB，写完了前 4 KB 才涨到 12060 kB，操作系统是 lazy 的，哪一页内存被用到才真的把哪一页分给进程。所以 `resize` 的清零是实打实的，字节是真的写到了物理页上。

这一 GB 里咱们真正用到的只有 4 MB，其余的 1045 MB 从建好到程序退出一个字节都不会被读或写。它们占着的是物理内存，别的进程用不了，页面换出换入的时候还得被操作系统搬来搬去。

本篇几个变体（VmRSS 对照、malloc 对照、生命周期模拟、峰值场景）的源码没进配套目录，都是咱们临时写在 /tmp 下的，实测记录咱们没随仓库发布，正文里贴的数字是当时跑出来的。

## 按需增长多花几次扩容

咱们把修法版本 `fixed.cpp` 的要紧部分挑出来（它和 `ineffective.cpp` 在同一个配套目录里，注释头 3 行加一个空行加 6 行 include 省了，`operator new` 的重载和上面一样）：

```cpp
for (auto& b : bufs) b.resize(4096);                // 初始 4 KB
// ...
if (static_cast<size_t>(n) > b.size()) b.resize(n);   // 不够才长
```

修法版 `fixed.cpp` 编出来的程序叫 `fixed`，它的输出每行都带 `grow-buffers:` 前缀。咱们跑了三遍 `fixed`，申请了 4120000 字节，建缓冲区花了 857 到 1256 微秒，写数据用了 728 到 1173 微秒。建缓冲区从 284 毫秒降到了 1 毫秒，内存从 1 GB 降到了 4 MB。

代价是扩容带来的。咱们模拟一个连接的生命周期（就是清单里的生命周期模拟）时，它的数据是按 4 KB 一批批灌进去、从 0 涨到 64 KB 的，装不下的时候就把容量翻倍，所以申请了 5 回、扩容了 4 回（4K 到 8K 到 16K 到 32K 到 64K），头一回申请的就是初始的 4 KB。每回 `vector` 重新申请一块大的、把旧数据搬过去、释放旧的。这和 `fixed.cpp` 本身的写法不一样，它是收到多大的数据就 `resize` 到多大，一次写到位的。整个生命周期花了 43 微秒，累计申请了 126976 字节。而一千个连接各 43 微秒，其实也就 43 毫秒，不过这些扩容没有一回发生在启动那一下，都是每条连接在自己的生命周期里涨到不够用的时候才扩的。

## 大流量连接来了呢

峰值场景咱们把写入改成 5% 的连接写到 1 MB、其余写 64 KB（合计约 114 MB），两版各跑了一遍：

```text
             build      write      写完常驻
全开 1 MB    477776 us  7189 us    1008 MB
按需增长     916 us     33259 us   114 MB
```

咱们看 write 这一列，按需增长的写慢了 4.6 倍，因为每次 `resize` 都要清零新的区域。大连接从 4 KB 长到 1 MB 的话，峰值场景是一次写到位的，所以修法版只 `resize` 一回，清掉的就是 1 MB 那一整块。咱们再看写完常驻那一列，省了 8.9 倍，建缓冲区快了 500 多倍。所以按需增长其实不怕大流量连接，大连接自己是会长大的，只是不让小连接陪着大连接一起占内存而已。写入慢出来的那点就是这些清零花掉的时间，咱们真在意的话换 `reserve` 加手动管理长度能免掉。

## -O0 也一样

咱们把优化关了，两版都再跑了一遍（`-O0` 不开优化，开优化的是 `-O2`），分配的次数和字节数一个都没变，`-O0` 下建缓冲区的时间和 `-O2` 差不多，涨的是写入。分配是数据结构决定的，优化器动不了它，就算开了 `-O2` 也省不下那一 GB。

## 原来的写法什么时候还能用

缓冲区开到最大真正合适的地方是：连接数少（几十个），每个都真的可能用到那么大，而且延迟敏感（扩容那几十微秒的停顿都不想等）。服务器级的连接数、大多数连接只用小缓冲区的时候，按需增长是对的。咱们要是连扩容的抖动都想省，初始给个合理的上限（比如 64 KB）再按需长，比一上来就 1 MB 的做法划算得多。

## 参考

- [std::vector::resize](https://en.cppreference.com/w/cpp/container/vector/resize) 讲的是新元素会被值初始化，咱们那几百毫秒的清零就是从这儿来的。
- [std::vector::reserve](https://en.cppreference.com/w/cpp/container/vector/reserve) 讲的是只申请内存不构造元素，想预留又不想清零的话用它。
