---
title: "业务用完了，缓存还攥着：只加不减的 map 涨到十倍"
description: "做了一个缓存，查询的时候顺手把结果塞进去，可只加不减。10 轮业务每轮 1000 个新 key，缓存涨到 10000 条。这 10000 条占着 720 KB，业务只用最后一轮的 1000 条。这不是泄漏，是该淘汰的没淘汰。治本是加 LRU 淘汰，缓存稳在容量上下。"
chapter: 16
order: 15
difficulty: intermediate
platform: host
reading_time_minutes: 7
tags:
  - host
  - cpp-modern
  - intermediate
  - 容器
  - 优化
prerequisites:
  - "卷一·ch04: 指针基础"
related:
  - "缓存命中了，为什么还在加载数据:try_emplace 的第二个参数"
cpp_standard: [11, 17]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 业务用完了，缓存还攥着：只加不减的 map 涨到十倍

这一篇是 Ineffective C++ 的第十五案，也是所有权与内存组的第三篇。写过缓存的您可能也这样做过：查询没命中就把结果塞进去，想着内存反正也够用了，就没想过业务用完了该不该把它拿出来。

## 一段看起来很合理的缓存

咱们要看的代码就是这么来的：写这段代码的人要一个缓存，查询没命中的时候就调 load 把结果算出来，塞进 map 里就算完事了，下一次查同一个 key 就能直接命中了，看着挺顺的。文件开头是八行的注释加一个空行，咱们把它省了，下面贴出来的代码从 include 开始。

```cpp
#include <cstdio>
#include <map>
#include <string>

std::map<int, std::string> cache;

std::string load(int k) {
    return "value_" + std::to_string(k);
}

const std::string& get(int k) {
    auto it = cache.find(k);
    if (it == cache.end()) {
        it = cache.emplace(k, load(k)).first;    // 只加
    }
    return it->second;                           // 不减
}

int main() {
    for (int round = 0; round < 10; ++round) {
        for (int i = 0; i < 1000; ++i) {
            get(round * 1000 + i);               // 每轮 1000 个新 key
        }
        std::printf("round %d: cache size=%zu\n", round, cache.size());
    }
    std::printf("final: %zu entries, only the last 1000 will ever be read again\n", cache.size());
    return 0;
}
```

配套的代码放在 code/volumn_codes/ineffective-cpp/15-cache-never-evicts/ 里，里头的两个文件，`ineffective.cpp` 是只加不减的原版，`fixed.cpp` 是加了 LRU（最近最少使用，满了就淘汰最久没用过的）的修法版，后文说的 ineffective 版和 fixed 版指的就是它们，咱们把它编译跑一遍就清楚了：第 1 轮打出来的是 `cache size=1000`，往后每一轮的增量都是 1000 条，到第 10 轮的时候就涨到 10000 条，收尾还打了 `final: 10000 entries`。可您回头看业务的用法就明白了，每一轮用的都是当轮新来的 1000 个 key，前一轮的 key 再也没有人碰，所以 10000 条里只有最后 1000 条还会有人读，而 get 只往 map 里加、从来不删，前九轮的条目就一直留在内存里了。

## 720 KB 的内存，九成白占着

光说占了内存还不算数，咱们把每一笔申请都数出来给您看，靠的是重载 `operator new`，它是 `new` 背后真正申请内存的函数，程序每一回申请内存都逃不过咱们的计数器。带计数器的测量程序和后文的 static 变体都是咱们临时写在 /tmp 下的，它们的源码没进配套目录。ineffective 版本数出来的结果是这样的：累计申请了 720000 字节，正好是 10000 个节点、每个 72 字节的乘积，而释放的次数是 0，也就是说这版程序跑到了最后，申请下来的内存一块都没还回去。节点里存的 `value_N` 都是短短的字符串，装它们靠的是 SSO，也就是字符串的一种小优化，内容够短的时候，`string` 就把内容装在自己对象的空间里，也就不用再去堆上申请内存了。所以这 10000 回申请，每一回拿到的都是 `map` 节点自己的 72 字节。要紧的几行和跑出来的结果是下面这样。

```text
static long g_allocs = 0, g_bytes = 0, g_frees = 0;
void* operator new(std::size_t sz) { ++g_allocs; g_bytes += (long)sz; if (void* p = std::malloc(sz)) return p; throw std::bad_alloc(); }
void operator delete(void* p) noexcept { ++g_frees; std::free(p); }
void operator delete(void* p, std::size_t) noexcept { ++g_frees; std::free(p); }
$ g++ -std=c++17 -O2 -Wall -Wextra alloc_count.cpp && ./a.out
operator new 10000 times, 720000 bytes, delete 0 times
```

函数里的 `static std::map` 咱们也让它跑了一遍，要紧的两个函数和跑出来的结果是下面这样，同样涨到了 10000 条的规模。

```text
std::map<int, std::string>& cache() {
    static std::map<int, std::string> c;    // 函数内 static，一样只加不减
    return c;
}
const std::string& get(int k) {
    auto& c = cache();
    auto it = c.find(k);
    if (it == c.end()) it = c.emplace(k, load(k)).first;
    return it->second;
}
round 9: cache size=10000
```

咱们对照着看，全局的和函数里的一个样，可见该修的是 get 本身只加不删的写法。

## LRU 淘汰，命中反而更快

前面咱们一直让缓存只进不出，跑得久了内存终归撑不住，所以现在就把淘汰补上，用的是 LRU，也就是最近最少使用的缩写（Least Recently Used），缓存满了就淘汰最久没用过的条目，fixed 版从这里开始就是一个真正的 LRU 缓存了。get 的要紧部分长这样：

```cpp
std::list<int> order;                            // 最近用的在前面
std::unordered_map<int, std::pair<std::string, std::list<int>::iterator>> cache;
constexpr size_t cap = 1000;

const std::string& get(int k) {
    auto it = cache.find(k);
    if (it == cache.end()) {
        order.push_front(k);
        auto inserted = cache.emplace(k, std::make_pair(load(k), order.begin()));
        if (cache.size() > cap) {                // 超了就淘汰最久没用的
            cache.erase(order.back());
            order.pop_back();
        }
        return inserted.first->second.first;
    }
    order.splice(order.begin(), order, it->second.second);   // 命中了挪到前面
    it->second.second = order.begin();
    return it->second.first;
}
```

它的工作方式是这样的：命中的键就挪到 order 链表的最前面，缓存超过 cap 了才淘汰排在最后面的那个键，也就是最久没用过的那个。咱们还是拿前面那十轮来测，每轮结束 size 都稳稳地停在 1000，说明淘汰的边界它守得住，内存也就不会悄悄涨上去了。

照常理说的话，多出来的一条链表要维护，命中的速度就该慢一点，可实测出来的结果是反的。-O2 下咱们让两个版本各跑 1000 万次 get(42)，键是固定的，所以次次都是命中。ineffective 花了 54872055 ns，摊下来一次也就是 5.5 ns 的水平，fixed 只花了 20478057 ns，摊下来一次也就是 2.0 ns 的水平，fixed 反而快了约 2.7 倍。

咱们猜原因在查找结构上，`std::map` 用的红黑树就是一种按序组织的查找树，查一条的时候要从顶层一层一层往下走，而 `std::unordered_map` 做一次哈希就直接落到桶上了。不过两条基准的规模还不一样，一个是在 10000 条里找的，另一个是在 1000 条里找的，而规模本身也影响速度，这个变量咱们没有单独去控，所以 2.7 倍里有几成算在查找结构头上，咱们说不好。要验证的话，两个缓存都装成 1000 条再比就是了。

咱们把 -O0 的结果也拉出来对照了一下，优化全关之后两个版本都慢了一大截，ineffective 的一次涨到了 129.3 ns，fixed 的一次也涨到了 55.7 ns。绝对差从 -O2 时的 3.4 ns（拿原始总耗时算，5.5 和 2.0 是四舍五入过的）扩到了 73.6 ns，不过按倍数看，fixed 的优势反倒从 2.7 倍缩到了 2.3 倍。

淘汰这一步的开销您也不用担心。咱们回头看看 ineffective 那边用的 std::map，它的 erase 按位置删标的复杂度是 `Amortized constant`，按 key 删标的才是 `log(c.size()) + c.count(key)`，式子里的 `c` 是 cppreference 占位用的容器名，换成咱们的就是 `cache`，后文的 `c.count(key)` 也是同一个意思。fixed 走的是 `unordered_map::erase(key)`，它的平均情况标的是 `c.count(key)`，真正的最坏情况才轮到 `c.size()`，再加上 `list::pop_back` 的常数开销，所以淘汰一条记录本身就是平均情况的量级，咱们完全不用把它当成瓶颈。

LRU 多出来的成本就在维护上，咱们要多维护一个链表，还得让哈希表里存的迭代器跟着链表一起更新，而命中的速度它倒是半点没亏，甚至更快了。

## 原来的写法什么时候还能用

正文的两版缓存正好对应了两种情形。前九轮的 key 每轮都在换，map 就跟着涨了上去，这样的业务要一直跑下去的话，咱们就得有淘汰策略来管住内存，fixed 的 LRU 干的就是这件事。要是您的 key 像手里几百条配置那样基本不变，只加不减反而没事，LRU 加了也是白加。除了 LRU，还有 LFU（淘汰用得最少的）、TTL（过了期就删）和随机淘汰。您的 key 是每轮进新的还是基本固定，照这个来选就行了。

## 参考

- [std::map::erase - cppreference.com](https://en.cppreference.com/w/cpp/container/map/erase)：这一页讲了 map 的 erase 怎么用，按迭代器删、按 key 删、按范围删的形式都在，咱们核淘汰开销那段的时候，`Amortized constant` 就是从它查来的。
- [std::unordered_map::erase - cppreference.com](https://en.cppreference.com/w/cpp/container/unordered_map/erase)：这一页对应 unordered_map 的 erase，用法跟 map 的版本差不多，咱们按 key 删缓存条目的时候用得上。
