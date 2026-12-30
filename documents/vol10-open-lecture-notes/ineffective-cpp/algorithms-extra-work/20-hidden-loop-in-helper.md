---
title: "辅助函数里藏着一个遍历，外层又循环了一遍：O(n) 里面套着 O(n)"
description: "给两千个词各查一次词典，线性扫描最多比较四百万次。把词典换成 unordered_set 后，首遍连建词典带查词从约 10.9 毫秒降到 181 微秒，两版都命中 43 次。"
chapter: 16
order: 20
difficulty: intermediate
platform: host
reading_time_minutes: 7
tags:
  - host
  - cpp-modern
  - intermediate
  - 优化
prerequisites:
  - "卷一·ch04: 指针基础"
related:
  - "批量删除元素，循环里调 erase 搬了五亿回：erase-remove 惯用法省下的功"
cpp_standard: [11, 17]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 辅助函数里藏着一个遍历，外层又循环了一遍：O(n) 里面套着 O(n)

这一篇是 Ineffective C++ 的第二十案，排在算法里多做的工作组的第四篇。咱们查一个词在不在词典里，写了个 `is_known` 辅助函数，函数里做的是对词典的线性扫描，这是最自然的封装，所以调用方用着也舒服。

## 一段看起来很合理的封装

配套代码放在了 `code/volumn_codes/ineffective-cpp/20-hidden-loop-in-helper/`。咱们要查两千个词，把查词的操作写进了 `is_known`。下面是 `ineffective.cpp` 省去开头 8 行注释和一个空行后的内容。您要是打开源文件，会看到注释里还写了修法版的耗时。它跟咱们这次跑的三遍都不同，下面只用本次实验的读数：

```cpp
#include <chrono>
#include <cstdio>
#include <random>
#include <string>
#include <vector>

const std::vector<std::string>& get_dict() {
    static std::vector<std::string> dict;
    if (dict.empty()) {
        std::mt19937 rng(5);
        for (int i = 0; i < 2000; ++i) dict.push_back("key_" + std::to_string(rng() % 100000));
    }
    return dict;
}

// 辅助函数：这个词在不在词典里
bool is_known(const std::string& w) {
    for (const auto& d : get_dict()) {           // 藏在这里的遍历
        if (d == w) return true;
    }
    return false;
}

int main() {
    std::mt19937 rng(6);
    std::vector<std::string> words;
    for (int i = 0; i < 2000; ++i) words.push_back("key_" + std::to_string(rng() % 100000));

    long long hits = 0;
    auto t0 = std::chrono::steady_clock::now();
    for (const auto& w : words) {                // 外层看着是 O(n)
        if (is_known(w)) ++hits;
    }
    auto t1 = std::chrono::steady_clock::now();
    std::printf("nested linear: %lld us\n",
                static_cast<long long>(std::chrono::duration_cast<std::chrono::microseconds>(t1 - t0).count()));
    std::printf("hits=%lld\n", hits);
    return 0;
}
```

您在配套目录里把 `ineffective.cpp` 和 `fixed.cpp` 分别用 g++ 开 `-O2` 编译，运行的时候都不用传参数。咱们各跑了三遍，下面是线性版头一遍的输出：

```text
nested linear: 10878 us
hits=43
```

两千次查询花了 10.9 毫秒。这里连建词典的时间也算进去了，因为咱们第一次调用 `is_known` 才会往空词典里填词。咱们另开 `-Wall -Wextra` 编译，没收到编译器的警告。

## 调用方看不出来的那个 n

您看 `main` 里的循环，咱们对每个词只调了一次 `is_known`。可每次调用都可能把词典里的两千个词条看完。词典和查询的规模都是 n 时，最坏要做的字符串比较就是 O(n²)。咱们这个规模算出来的上限是四百万次，碰到匹配的词就能提前返回。

咱们把字符串包进一个结构体，给它的 `operator==` 加上计数。两千次调用一共比较了约三百九十六万次，平均每次扫了一千九百八十个词条，差不多是整个词典的规模。

要是您不想每次都扫一遍词典，咱们可以把词条放进 `std::unordered_set` 这个哈希集合里，查词时用哈希值缩小要比较的范围。计数版给包装类型配了一个调用 `std::hash<std::string>` 的哈希函数。咱们数到的 65 次相等比较，连建词典时检查重复键的部分也算进去了。您可以在建完词典后把计数清零再查，单独核对查询做了几次比较。

咱们在[查二十万次整数的实验](18-linear-scan-vs-index.md)里也见过反复从头找的写法。这次您从 `bool is_known(const std::string&)` 的签名里，是看不出每次调用要检查多少词条的。

## 规模一放大就露馅

咱们另写了一个只看查词时间的变体。您要复现表里的计时方式，可以在两个版本的计时起点之前各调用一次 `get_dict()`，等词典建好了再计时。再把生成词典和查询的循环次数一起改成表里的规模，随机数的种子和取值范围都不变：

```text
规模    嵌套线性      哈希集合
 500     682 us       10 us
2000   10742 us       38 us
8000  138328 us      172 us
32000 2098610 us      963 us
```

咱们把两边的规模每次都放大四倍，嵌套线性的耗时大约涨到原来的十三到十六倍，哈希集合则涨到原来的四到六倍。规模为 500 的时候，咱们量到的耗时差了约 68 倍。到 32000 的时候，差距已经超过了两千倍。这里您还得留意，随机数的取值范围没跟着扩大，所以命中率也会随规模变化。

## 修法：词典放进 unordered_set

咱们只贴修法版本 `fixed.cpp` 里要紧的部分（注释头 3 行加一个空行加 6 行 include 省了）：

```cpp
const std::unordered_set<std::string>& get_dict() {
    static std::unordered_set<std::string> dict;
    if (dict.empty()) {
        std::mt19937 rng(5);
        for (int i = 0; i < 2000; ++i) dict.insert("key_" + std::to_string(rng() % 100000));
    }
    return dict;
}

bool is_known(const std::string& w) {
    return get_dict().count(w) != 0;             // 哈希，O(1)
}
```

哈希集合的 `count` 平均花的是常数时间。咱们回到把建词典也计时的配套程序，头一遍用了 181 微秒，命中次数 `hits` 还是原来的 43。线性版头一遍的 10.9 毫秒，约为这次耗时的 60 倍。您对照两版的 `main`，查词的调用一个字也不用改。

cppreference 给 `unordered_set::count` 标了复杂度，咱们把原文贴过来：

```text
Constant on average, worst case linear in the size of the container.
```

平均常数时间说的是一次查找。您要是遇到大量键挤进同一个桶的情况，最坏还得做线性次数的比较。咱们这里的词长度有限，比较字符串和算哈希的成本也跟词的长度有关。

## -O0 也一样

咱们把优化从 `-O2` 换到 `-O0`，配套程序里嵌套线性用了 72.6 毫秒，哈希集合用了约 0.7 毫秒。另跑带计数的版本，咱们在 `-O0` 和 `-O2` 下读到的比较次数相同。您别把计数器记录的调用次数当成机器指令数。

## 原来的写法什么时候还能用

词典很小或者您只查一两次，咱们可以直接扫 `vector`，省掉额外建表的工夫。要是您拿到的词典已经建好了，想比较查词的代价，就用规模表那样的计时方法。要是词典也得临时建的话，就得把生成的时间算回来。

## 参考

- [std::unordered_set::count](https://en.cppreference.com/w/cpp/container/unordered_set/count) 讲的是平均常数时间最坏线性，咱们修法版本靠的就是它。
- [std::unordered_set](https://en.cppreference.com/w/cpp/container/unordered_set) 介绍了哈希集合怎样按桶组织元素。
