---
title: "给一百万个键建索引：map 和排序 vector 各申请了多少内存"
description: "一百万次插入，原字符串对象共 32 MB。本机 map 建表申请约 95 万次，共 68.5 MB，首遍用时约 865 毫秒。存放 string_view 和下标的排序 vector 申请一次，共 24 MB，首遍用时约 236 毫秒。"
chapter: 16
order: 21
difficulty: intermediate
platform: host
reading_time_minutes: 8
tags:
  - host
  - cpp-modern
  - intermediate
  - map
  - span
  - 优化
prerequisites:
  - "卷一·ch04: 指针基础"
related:
  - "查了二十万次，每次都从头遍历：查询多少次才值得建索引"
cpp_standard: [17]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 给一百万个键建索引：map 和排序 vector 各申请了多少内存

这一篇是 Ineffective C++ 的第二十一案，排在算法里多做的工作组的第五篇。咱们要按 key 查东西的时候，`std::map<std::string, int>` 是最顺手的索引，插进去就能查了，而且不用管顺序。

## 一段看起来很合理的索引

配套代码放在了 `code/volumn_codes/ineffective-cpp/21-index-build-cost/`。咱们给一百万个带 `user_` 前缀的键建索引，查到键时想拿回它原来的下标。下面摘的是 `ineffective.cpp`，省去了开头 8 行注释和一个空行：

```cpp
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <new>
#include <random>
#include <string>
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
    constexpr int N = 1000000;
    std::vector<std::string> keys(N);
    std::mt19937 rng(11);
    for (auto& k : keys) k = "user_" + std::to_string(rng() % 10000000);
    std::printf("raw vector<string>: %zu bytes of string objects\n", N * sizeof(std::string));

    g_allocs = 0; g_bytes = 0;
    auto t0 = std::chrono::steady_clock::now();
    std::map<std::string, int> idx;
    for (int i = 0; i < N; ++i) idx.emplace(keys[i], i);
    auto t1 = std::chrono::steady_clock::now();
    std::printf("map build: %lld us, allocs=%ld bytes=%ld (%.1f MB)\n",
                static_cast<long long>(std::chrono::duration_cast<std::chrono::microseconds>(t1 - t0).count()),
                g_allocs, g_bytes, static_cast<double>(g_bytes) / 1e6);
    return 0;
}
```

您可以在配套目录里用 `g++ -std=c++17 -O2` 分别编译 `ineffective.cpp` 和 `fixed.cpp`。咱们各跑了三遍。源码开头注释里的两项耗时都跟这次的读数不同，下面比较的是两个程序各自第一遍的输出。咱们从 `map` 看起：

```text
raw vector<string>: 32000000 bytes of string objects
map build: 864628 us, allocs=951646 bytes=68518512 (68.5 MB)
```

咱们在本机量到 `string` 对象的大小是 32 字节，一百万个对象本身就占了 32 MB。建 `map` 索引花了约 865 毫秒，分配函数收到了约 95 万次请求，合计申请了 68.5 MB，是字符串对象所占字节数的两倍多。

您看 `operator new` 里累加的是传入的 `sz`，后面才为对齐而把长度向上取整。这个数既不含分配器自己的开销，也没扣掉已经释放的空间，所以咱们量的是累计请求量。咱们另加 `-Wall -Wextra` 编译时没收到警告，不过代码里显式关掉了 GCC 的 `-Wmismatched-new-delete` 诊断。

## 一节点一分配

cppreference 对 `std::map` 是这么说的，咱们贴一下原文：

```text
Search, removal, and insertion operations have logarithmic complexity. Maps are usually implemented as Red–black trees.
```

您留意原文里的 `usually`，这里讲的是常见实现。咱们这次用的是 GCC 配套的 C++ 标准库 libstdc++。它把 `map` 实现成了红黑树，也就是一棵按键排序的平衡二叉树。咱们另用 `sizeof` 查到 `_Rb_tree_node<pair<const string, int>>` 占 72 字节。节点头的 32 字节里有父子指针、颜色和填充，存键值对的部分占了 40 字节。

咱们尝试插入了一百万次，可最后的节点数有多少？每个节点占了 72 字节，咱们拿总申请量 68518512 除以分配次数 951646，得到的也正好是 72。咱们在 100 万次插入里遇到了重复的键，实际建成的节点约有 95 万个。

插入的时候，为了维持平衡有时还得做旋转，也就是调整局部几个节点的父子关系来恢复平衡。咱们量到的 865 毫秒里，比较键、分配节点和维持树的平衡都算在内了。

## 三种索引摆在一起

刚才量的是单独运行的 `map` 版。为了把哈希表也放进来比，咱们另写了一个变体。咱们给三个容器用了同一批键，每次建表之前都把计数器清了零，计时也是各算各的。您复现的时候，给 `unordered_map` 预留空间用的是 `reserve(N * 2)`，再按 `map` 的顺序逐个 `emplace`。下面摘的是变体第一遍的建表结果：

```text
map<string,int>                       allocs=951646  68.5 MB   784804 us
unordered_map<string,int>             allocs=951647  70.5 MB    89939 us
sorted vector<pair<string_view,int>>  allocs=1       24.0 MB   213704 us
```

咱们这一遍量到的 `map` 建表时间约为 `unordered_map` 的九倍，两者的累计请求量却很接近。哈希表还得算上桶占的空间，咱们在排序的 `vector` 上则只用 `reserve(N)` 申请了一次。

那 24 MB 怎么来的？咱们在本机量到 `string_view` 占 16 字节，`int` 占了 4 字节，组成一对再算上对齐填充就占了 24 字节。一百万对恰好占了 24 MB。这里用的 `string_view` 只引用原来的字符，咱们连键的存法也换了，所以不能把全部差额都算给树节点。

## 查询呢

咱们另拿建好的三个索引，各查了 100 万次。建表的键和前面一样。您可以在每个查询循环前把 `std::mt19937 qrng` 的种子重设为 7，用 `keys[qrng() % N]` 取查询的键。这样取出的键一定在原数组里，三版的命中次数也确实都等于查询次数。建表的时间不算在内，生成随机下标的时间算在内。下面是查询变体的第一遍：

```text
map<string,int>                       1056197 us
unordered_map<string,int>              152856 us
sorted vector<pair<string_view,int>>   633242 us
```

咱们把第一遍的结果换成毫秒，`unordered_map` 用了约 153 毫秒，`map` 用了约 1056 毫秒，排序的 `vector` 用了约 633 毫秒。您用后两项的差除以 `map` 的时间，能算出二分查找少用了约四成时间。

不论您按键查 `map` 还是在有序数组里二分，比较次数都是 O(log n) 的量级。咱们知道数组里的索引项连续存放，可咱们没有测缓存命中率。哈希查询也可能得比较桶里的键，别把这个时间当成只算一次哈希的开销。

## 修法：排序的 vector

咱们回到单独编译的 `fixed.cpp`。下面省去了开头 3 行注释、一个空行、9 行头文件和分配计数代码，只摘建表和查找的部分：

```cpp
std::vector<std::pair<std::string_view, int>> idx;
idx.reserve(N);
for (int i = 0; i < N; ++i) idx.emplace_back(keys[i], i);
std::sort(idx.begin(), idx.end());

auto it = std::lower_bound(idx.begin(), idx.end(), keys[500000],
                           [](const auto& a, const auto& b) { return a.first < b; });
```

您再看 `lower_bound` 返回的迭代器，它指向第一个键不小于查询值的位置。咱们还要像配套程序那样检查 `it != idx.end() && it->first == keys[500000]`，才能确认找到了相等的键。咱们按键和下标排好序以后，重复键里下标最小的那项排在前面，跟 `map` 只留下首次插入的键值对相对应。

咱们单独跑修法版的第一遍花了约 236 毫秒。两边都取单独运行的首遍，`map` 的建表时间约为排序版的 3.7 倍，排序版的累计请求量约为树的三分之一。这里用的 `string_view` 从 C++17 开始就有了。

您要让 `keys` 里的字符在用索引期间一直有效，还不能随便改键的内容。原数组一旦重新分配了存储，原来的视图就可能悬空。即使地址没变，改了键也可能破坏咱们二分查找所依赖的顺序。

## -O0 也一样

咱们把配套程序的 `-O2` 换成 `-O0`，两个版本各自的分配次数和请求字节数都没变，建表时间倒是变长了。咱们只能说本机两次都观察到了约 95 万次节点分配。换了标准库或者键的长度，您还得重新量。

## 原来的写法什么时候还能用

如果您要边插边查，还得按键的顺序遍历，`map` 的有序性就派上用场了。要是键已经定了，原来的字符又能一直留着，咱们可以考虑排序的 `vector`。只关心按键查找的时候，您也可以把 `unordered_map` 放进自己的测试里，尤其要试试查不到的情形。键是稠密的非负整数时，咱们还可以用 `vector<int>` 的下标直接定位，单次访问的复杂度是 O(1)。

## 参考

- [std::map](https://en.cppreference.com/w/cpp/container/map) 讲的是有序关联容器。咱们量到的约 95 万次分配取自本机的红黑树实现。
- [std::basic_string_view](https://en.cppreference.com/w/cpp/string/basic_string_view) 讲的是只记指针和长度不拷贝内容，咱们修法版本省下的内存靠的就是它。
- [std::lower_bound](https://en.cppreference.com/w/cpp/algorithm/lower_bound) 讲的是有序区间上的二分，O(log n)。
