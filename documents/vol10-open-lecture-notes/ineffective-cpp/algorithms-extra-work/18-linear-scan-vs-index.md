---
title: "查了二十万次，每次都从头遍历：查询多少次才值得建索引"
description: "十万个整数上查二十万次，首遍线性查找用时 2.8 秒。哈希表建表约 4 毫秒，查询约 2.4 毫秒。按三遍均值估算，约 300 次查询能抵掉这组数据的建表成本。"
chapter: 16
order: 18
difficulty: intermediate
platform: host
reading_time_minutes: 7
tags:
  - host
  - cpp-modern
  - intermediate
  - unordered_map
  - 优化
prerequisites:
  - "卷一·ch04: 指针基础"
related:
  - "从一千万个数里挑最大的 10 个，全排序多比了多少次？"
cpp_standard: [11, 17]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 查了二十万次，每次都从头遍历：查询多少次才值得建索引

这一篇是 Ineffective C++ 的第十八案，排在算法里多做的工作组的第二篇。有一个装着十万个数的 `vector`，咱们要判断某个数在不在里面，`std::find` 是最顺手的写法，只查一次的话确实没问题。

## 一段看起来很合理的查询

配套代码放在了 `code/volumn_codes/ineffective-cpp/18-linear-scan-vs-index/`。咱们要查的是二十万个随机整数，每个待查的数就是一个查询键。下面是线性查找版 `ineffective.cpp` 省去开头 8 行注释和一个空行后的内容：

```cpp
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <random>
#include <vector>

int main() {
    constexpr int N = 100000, Q = 200000;
    std::vector<int> data(N);
    std::vector<int> queries(Q);
    std::mt19937 rng(7);
    for (auto& x : data) x = static_cast<int>(rng() % 1000000);
    for (auto& q : queries) q = static_cast<int>(rng() % 1000000);

    long long hits = 0;
    auto t0 = std::chrono::steady_clock::now();
    for (int q : queries) {
        if (std::find(data.begin(), data.end(), q) != data.end()) ++hits;   // 每次从头扫
    }
    auto t1 = std::chrono::steady_clock::now();
    std::printf("linear find x%d: %lld us\n", Q,
                static_cast<long long>(std::chrono::duration_cast<std::chrono::microseconds>(t1 - t0).count()));
    std::printf("hits=%lld\n", hits);
    return 0;
}
```

您在配套目录里就能编译两个版本。咱们在同一台电脑上用 g++ 开 `-O2`，各跑了三遍。下面是单遍的跑法：

```bash
g++ -O2 ineffective.cpp -o /tmp/linear
g++ -O2 fixed.cpp -o /tmp/indexed
/tmp/linear
/tmp/indexed
```

咱们把线性版头一遍的输出贴出来：

```text
linear find x200000: 2826067 us
hits=19284
```

二十万次查询花了 2.8 秒。咱们另加 `-Wall -Wextra` 编了一遍，没收到编译器的警告。

## 每次扫描多做的功

咱们把 cppreference 里 `std::find` 的复杂度说明摘出来，下面省去了公式的排版，只保留按值查找的部分：

```text
Given N as std::distance(first, last): 1,2) At most N comparisons with value using operator==
```

咱们生成的数据和查询都从 0 开始取值，取到的数都小于一百万。您看 `hits`，大部分查询都没找到要找的数，所以得扫完十万个元素。碰到能找到的数，`std::find` 在第一个匹配处就停了。

所以咱们拿二十万乘十万，算出的两百亿是比较次数的上限。您要是想核对实际要查多远，可以在计时之外累加每次扫描的长度。没找到的按容器大小算，找到的就把首次出现的下标加一。咱们量到的 2.8 秒里，包括了命中和未命中的查询。

您再拿一个找不到的 `q` 连查两次，第二次的 `std::find` 仍然要从头查起。可咱们在两次查询之间根本没动过 `data`，有没有办法把已经做过的工作留下来？

## 修法：建索引

咱们看 `fixed.cpp` 修法版本的要紧部分（注释头 3 行加一个空行加 5 行 include 省了）：

```cpp
std::unordered_map<int, int> idx;
idx.reserve(N * 2);
for (int i = 0; i < N; ++i) idx.emplace(data[i], i);
// ...
for (int q : queries) {
    if (idx.count(q)) ++hits;
}
```

咱们用 `unordered_map` 把整数和它首次出现的下标存起来。哈希表把键分成了许多组，咱们把每一组叫作一个桶。咱们查找时用键的哈希值定位到桶，还得核对桶里的键。`reserve` 给咱们预留了足够的桶，不过插入新键时仍可能分配节点。

头一遍 `index build` 报的是建表耗时 3947 微秒，`index lookup` 报的是查询耗时 2352 微秒，咱们查到的命中次数 `hits` 还是 19284。建索引花了约 4 毫秒，二十万次查询只花了约 2.4 毫秒。咱们把两项加起来还不到 7 毫秒，线性扫描的 2.8 秒是这个总耗时的四百多倍。

cppreference 给 `unordered_map::count` 标的复杂度是 `Constant on average, worst case linear in the size of the container`。您要是碰到许多键落在同一个桶里的情形，一次查询要做的比较就可能很多。咱们在这里量到了快慢，没量每个桶的分布。

## 查多少次回本

前面贴的是头一遍的输出。您想算算查多少次才划算，咱们用三遍的平均耗时来算。线性扫描二十万次平均用了约 2.9 秒，按没取整的时间算下来每次约 14.7 微秒。而哈希查询的平均总耗时约为 2.8 毫秒，摊到每次的耗时约为 14 纳秒。只比查询的时间，两者差了约一千倍。

建索引三遍平均花了 4463 微秒。咱们拿 4463 除以每次省下的 14.67 微秒，估出来的交点在 304 次附近。这里假定的是每次查询的平均耗时不变，您换个命中率或者换一台电脑，交点就可能移了位置。

咱们还单独跑了小批量的线性查询。您只要改 `ineffective.cpp` 里的 `Q`，保持原来的种子和生成顺序，就能复现各档的查询。下面摘的是线性版的总耗时，咱们没逐档测建表和查询的总时间：

```text
查询次数     线性查找总耗时
       1           13 us
     100         1220 us
     200         2417 us
     500         6399 us
    1000        12700 us
   10000       130469 us
```

咱们拿表里的时间和大约 4 毫秒的建表成本比一比，前三行的线性查找连建表的时间都没用完，后三行就超过了。您看，304 次是用长批次估出来的位置，表里并没有一个精确的分界点。

## 排序加二分：省内存的中间路

咱们另写了一个计数版本，把全局的 `operator new` 换成每次都会累加请求字节数的实现。计数的范围从 `reserve` 之前到插入循环结束。给十万个元素建 `unordered_map<int, int>` 索引的时候，咱们数到的申请量约为 3.1 MB，是原 `vector` 里 40 万字节的 7.8 倍左右。这个数不包括分配器自己的开销。

要是您愿意改变原数组的顺序，可以在查询循环的外面调一次 `std::sort`，再把循环里的查找换成 `std::binary_search`。咱们分开计时，排序花了约 4 毫秒，二十万次查询花了约 13 毫秒。`log2(100000)` 的值约为 17，咱们可以据此估计比较次数的量级。只看查询的耗时，二分的耗时约为哈希的五倍，线性扫描又是二分的两百倍左右。咱们没另建一份索引，原顺序还要用的话就得把副本的空间也算上。

## -O0 也一样

咱们把同样的代码从 `-O2` 换到 `-O0`，两个程序的命中次数都没变，耗时却涨了。您从输出里看不到比较计数，不能据此断言优化前后执行的指令一样多。即使开了 `-O2`，程序写的仍然是对每个查询从头查找。

## 原来的写法什么时候还能用

咱们要是只查一两次，直接用 `std::find` 就省了建表的工夫。要是数据经常变动的话，您还得考虑维护索引的成本。要是查询很多而且数据稳定，咱们就可以把建表成本分摊到各次查询里。

还有个条件您可以看看，键是不是落在很小的整数区间里？比如只问 0 到十万的整数在不在，咱们可以用 `vector<bool>` 给每个数记一位。按位存放的空间只要十几 KB，具体的查找速度还得另测。

## 参考

- [std::find](https://en.cppreference.com/w/cpp/algorithm/find) 给出了比较次数的上界，咱们据此算出了两百亿次这个上限。
- [std::unordered_map::count](https://en.cppreference.com/w/cpp/container/unordered_map/count) 讲的是平均常数时间最坏线性，咱们建索引的那条路靠的就是它。
- [std::binary_search](https://en.cppreference.com/w/cpp/algorithm/binary_search) 讲的是有序区间上的二分，咱们省内存那条中间路用的就是它。
