---
title: "缓存已经删了旧条目，为什么访问统计还在涨？"
description: "给缓存设了 1000 条的上限。跑完 10 万次请求，缓存里只剩 1000 条，旁边的访问统计却存了 95327 个键。跟着一次淘汰看哪些记录该删，哪些需要单独保留。"
chapter: 16
order: 43
difficulty: intermediate
platform: host
reading_time_minutes: 8
tags:
  - host
  - cpp-modern
  - intermediate
  - unordered_map
  - 内存管理
prerequisites:
  - "卷一·ch04: 指针基础"
related:
  - "业务用完了，缓存还攥着：只加不减的 map 涨到十倍"
cpp_standard: [11, 17]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 缓存已经删了旧条目，为什么访问统计还在涨？

咱们给缓存加了条数上限，旧记录也确实删了。可您在旁边加了个功能，想知道访问次数最多的是哪个键。一个键离开了缓存，它的访问次数还留不留呢？

## 把最近最少用的条目移出去

配套代码放在了 `code/volumn_codes/ineffective-cpp/43-cache-grows-forever/`。咱们从 `ineffective.cpp` 里摘出缓存类，省去了开头的 8 行注释。请您找找每次访问都会更新哪张表：

```cpp
#include <cstdio>
#include <list>
#include <random>
#include <string>
#include <unordered_map>

struct Cache {
    size_t cap;
    std::list<std::string> order;                                        // LRU 顺序
    std::unordered_map<std::string, std::pair<std::string, std::list<std::string>::iterator>> data;
    std::unordered_map<std::string, size_t> key_stats;                   // 每个 key 被访问几次，只加不减
    size_t evictions = 0;

    explicit Cache(size_t c) : cap(c) {}

    std::string get(const std::string& k) {
        ++key_stats[k];                                                  // 索引，淘汰的时候不清
        auto it = data.find(k);
        if (it != data.end()) {
            order.splice(order.begin(), order, it->second.second);
            it->second.second = order.begin();
            return it->second.first;
        }
        std::string v = "v_" + k;
        order.push_front(k);
        data[k] = {v, order.begin()};
        if (data.size() > cap) {
            data.erase(order.back());
            order.pop_back();
            ++evictions;
        }
        return v;
    }
};
```

咱们用 `data` 保存键值对，链表 `order` 记录最近的使用顺序。刚访问过的键移到链表头，容量不够时就删掉末尾的键。这就是按最近最少使用的顺序淘汰，常用的缩写是 LRU。您看 `get` 的开头，查找之前还给 `key_stats` 里的访问次数加了一。

咱们用 g++ 加 `-O2` 编译，打开 `-Wall -Wextra` 也没收到编译器的警告。程序发出了 10 万次请求，用的键大多没有重复：

```text
cache size=1000 (cap 1000), evictions=98886
key_stats size=95327
order size=1000
```

咱们把 `data` 的大小和上限对了一下，两边的数都是 1000 条。程序已经淘汰了 98886 次，可 `key_stats` 里已经存了 95327 个键。

您看这 10 万次请求留下了约 9.5 万条统计。照刚才的比例外推到一千万次，您觉得会留下 950 万条吗？咱们还得看生成键的那行代码。咱们用 `rng() % 1000000` 取余数，前面加的又是同一个 `key_` 前缀。所以就算您把请求数增到一千万，键名也至多只有一百万种不同的取值。

## 被删掉的键还在哪张表里

咱们沿着 `order.back()` 指向的键看一次删除过程：

```cpp
if (data.size() > cap) {
    data.erase(order.back());
    order.pop_back();
    ++evictions;
}
```

咱们用链表末尾的键删掉了 `data` 里的条目，又把链表尾部的节点移走了。可您从头读到尾也找不到对 `key_stats` 的删除操作。等到下次又来了同一个键，程序还会接着原来的次数往上加。

> 您要是给缓存另配了过期队列，队列里也会记下键和失效的时间。咱们查完主表以后，还得看看队列里的内容，确认过期的记录什么时候才会清掉。

## 追踪内存去哪了

咱们把各个容器的 `size()` 和缓存上限放在一起看，下面是从同一次运行里整理出来的条目数：

```text
data       1000     淘汰对上了 cap
order      1000     淘汰对上了 cap
key_stats  95327    没淘汰
```

您看前两行，主表和链表的长度都等于上限。咱们再往下找，只有统计表的条目数超过了上限。这里数的是键，没量进程实际占了多少字节。

要是您只能看到进程内存的变化，可以用 `heaptrack` 或 `valgrind --tool=massif` 收集内存分配的记录，再去查哪些分配来自统计表的插入操作。

## 只保留当前缓存中各键的访问次数

假如您只想统计当前缓存里的键，咱们就得在删掉链表节点前把键留下来。`fixed.cpp` 里的删除分支改成了这样：

```cpp
if (data.size() > cap) {
    std::string victim = order.back();
    data.erase(victim);
    key_stats.erase(victim);                                     // 索引一起淘汰
    order.pop_back();
    ++evictions;
}
```

咱们用 `victim` 依次删除两张表里的条目。您再用同样的输入跑一遍，看看淘汰的次数有没有变：

```text
cache size=1000 (cap 1000), evictions=98886
key_stats size=1000
order size=1000
```

您看三个容器里各有 1000 条记录，咱们数到的淘汰次数仍是 98886。变的是统计表留了哪些键。

## 统计真的要留吗

您要是还想知道一个键从程序启动以来被访问了多少次，这个改法就不合适了。原来的键淘汰后再次出现，咱们只能从 0 重新计数。

如果咱们要保留分时段的精确次数，可以把每段时间的统计写入文件，写成功了再清空内存里的表。要是您手里已经有几个想查的键，可以用固定大小的 `Count-Min Sketch` 估计它们的访问次数。它只存散列后的计数，没法直接列出原来的键名。咱们要找热门键，还得另留一组候选键再比较各自的估计值。

## -O0 也一样

咱们用 `-O0` 重编了两个版本，逐行对照 `-O2` 下的输出。原版留下的统计条目仍然比缓存条目多，修改版里的三个容器仍然一样长。

## 原来的写法什么时候还能用

咱们查到同一个键在好几个容器里出现时，会分别问每处的记录要保留到什么时候。统计窗口还没结束的话，您删缓存时就不该顺手删掉累计次数。如果您只统计当前条目，咱们就得把两张表放在同一次淘汰里检查。

## 参考

- [cppreference：unordered_map 的下标访问](https://cppreference.cn/cpp/container/unordered_map/operator_at)，核对 `key_stats[k]` 遇到新键时插入的内容。
