---
title: "在 map 上用 std::find_if，一万条线性扫了六百倍"
description: "要按字符串找 map 里的键，没想起来 map 有自己的 find，顺手用 std::find_if 配 lambda。std::find_if 不知道 map 是有序的，只能从头扫到尾，10000 条平均扫 4000 多条。map 自己的 find 走红黑树，13 次比较就到了。100 万次查询差 600 倍。-Wall 零警告。关联容器用成员 find，别用通用算法。"
chapter: 16
order: 4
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
  - "只想查一个键，查询完容器变大了：operator[] 的隐式插入"
cpp_standard: [11, 17]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 在 map 上用 std::find_if，一万条线性扫了六百倍

这一篇是 Ineffective C++ 的第四案，排在了容器与标准库组的第四篇。要在 map 里找个键的时候，咱们可能也顺手写过 `std::find_if`。

## 一段看起来很合理的查找

咱们要看的代码来自 `ineffective.cpp`，注释头 9 行加一个空行省了，贴出来的部分就从 `#include` 起。写它的人要在一万条数据的 map 里找三个键，键是 `key_1`、`key_5000`、`key_9999` 这样的字符串，一百万次查询也就只在三个键之间来回轮换了。按字符串找键的话，`std::find_if` 配一个 lambda 也就最顺手了，lambda 里偏偏还拿 `const char*` 跟 `string` 比，查找就这么写完了。

```cpp
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <map>
#include <string>

int main() {
    std::map<std::string, int> m;
    for (int i = 0; i < 10000; ++i) m["key_" + std::to_string(i)] = i;

    const char* names[] = {"key_1", "key_5000", "key_9999"};
    constexpr int N = 1000000;
    long long hits = 0;

    auto t0 = std::chrono::steady_clock::now();
    for (int i = 0; i < N; ++i) {
        const char* k = names[i % 3];
        auto it = std::find_if(m.begin(), m.end(),     // 线性扫
                               [&](const auto& p) { return p.first == k; });
        if (it != m.end()) ++hits;
    }
    auto t1 = std::chrono::steady_clock::now();

    for (int i = 0; i < N; ++i) {
        const char* k = names[i % 3];
        auto it = m.find(k);                           // 红黑树，O(log n)
        if (it != m.end()) ++hits;
    }
    auto t2 = std::chrono::steady_clock::now();

    std::printf("std::find_if: %lld us\n",
                static_cast<long long>(std::chrono::duration_cast<std::chrono::microseconds>(t1 - t0).count()));
    std::printf("m.find:       %lld us\n",
                static_cast<long long>(std::chrono::duration_cast<std::chrono::microseconds>(t2 - t1).count()));
    std::printf("hits=%lld\n", hits);
    return 0;
}
```

配套代码的位置在 `code/volumn_codes/ineffective-cpp/04-generic-find-vs-member-find/`，编译开了 `-Wall` 加 `-O2`，咱们跑了三遍。三遍的数都在同一个量级，头一遍的输出是下面三行：

```text
std::find_if: 27371682 us
m.find:       46547 us
hits=2000000
```

27 秒上下的耗时对上 46 毫秒多，差了约 600 倍。咱们把 `-Wall` 开着，咱们也一个警告都没等到。

## 一个从头扫，一个折半找

600 倍的差从两边的复杂度上咱们就能看出来。cppreference 给 `std::find` 和 `std::map::find` 标的原话是这样的：

```text
std::find:       Given N as std::distance(first, last):
                 1) At most N comparisons with value using operator==.
                 2) At most N applications of p.
std::map::find:  Logarithmic in the size of the container.
```

两句话的差别咱们可以数出来。咱们在 /tmp 下写了个计数变体，没有进配套的目录。它给 map 换上一个计数的比较器，就是下面这几行（`std::map` 的第三个模板参数是比较器，默认用的是 `std::less<std::string>`，换成咱们自己写的 `CountingLess` 就能数比较了几回）：

```cpp
struct CountingLess : std::less<std::string> {
    static long calls;
    bool operator()(const std::string& a, const std::string& b) const {
        ++calls;
        return std::less<std::string>::operator()(a, b);
    }
};
// std::map<std::string, int, CountingLess> m;  然后 lambda 里的 == 另数一次
```

lambda 里的 == 不走比较器，所以咱们在 lambda 里也数了。查 `key_5000` 的一回，结果就是下面这两行：

```text
std::find_if: lambda == 4449 次，map 的比较器 0 次
m.find:       比较器 13 次
```

`std::find_if` 压根不知道 map 是有序的，它只认得咱们给它的迭代器区间，也就只能一条一条往下走了。lambda 里的 `p.first == k` 走的也不是 map 的比较器，所以 lambda 根本没碰 map 的序。4449 这个数是准确的。咱们的键从 `key_0` 排到 `key_9999`，中间咱们没有补零，字典序里排在 `key_5000` 前面的是 4448 个键，`key_9` 和 `key_501` 这些反倒排在了它后面。所以它扫到第 4449 次才碰上。`m.find` 走的是红黑树，也就是按 key 排好序的平衡二叉树，每比较一次就扔掉了一半，`log2(10000)` 约 13.3 的样子，和咱们数出来的 13 次正好对上了。

临时字符串的开销咱们也量了。lambda 里的 `k` 是 `const char*`，跟 `std::string` 比的时候每次都得把 `const char*` 的长度算一遍，咱们用一个 LD_PRELOAD 探针数 `strlen` 的调用（LD_PRELOAD 是 Linux 的环境变量，能把咱们自己写的库插到加载序列最前面，把 `strlen` 这类调用拦下来给咱们数，探针咱们也没放进配套目录，要紧的几行是下面这样）：

```c
static long g_strlen_calls = 0;
static size_t (*real_strlen)(const char*) = NULL;
size_t strlen(const char* s) {
    ++g_strlen_calls;
    return real_strlen(s);
}
```

配着探针跑的那个计数变体咱们用 -O0 编译，因为 -O2 会把循环里不变的 `strlen` 提到外面去，数出来就不再逐次了。一万次查询下来 `std::find_if` 调了 48165185 次，和 lambda 里 == 的次数一比一。没开透明比较器的 `m.find`（透明的意思下一节说）一万次查询恰好 10000 次。咱们看到它每次查询也只构造一个临时 string 出来，换算回基准的一百万次就是一百万次构造。

## 透明查找：零构造，可没快

C++14 给了咱们一个省掉临时 string 的办法，咱们把比较器换成 `std::less<>` 之后，map 也就有了透明查找。修法版本 `fixed.cpp` 的要紧部分就两行（注释头 5 行加 4 行 include 省了）：

```cpp
std::map<std::string, int, std::less<>> m;         // 透明比较器
// ...
auto it = m.find(k);                               // 不构造临时 string
```

咱们从 cppreference 摘了两句原话，一句是这个重载的，一句是 `std::less<void>` 的：

```text
map::find:    It allows calling this function without constructing an instance of Key.
less<void>:   std::less<void> is a specialization of std::less with parameter and return type deduced.
```

咱们听着它也该更快才对，可 g++ 上实测下来的三遍是 62282 / 60604 / 61776 微秒，没开透明比较器的 `m.find` 是 46547 / 44452 / 45526 微秒，透明版反倒慢了三成多。这个方向也不是一定的，本机上 clang++ 跑出来就是反的了，透明版咱们量到 90724 微秒，非透明版咱们量到 106456 微秒，透明版倒是快了。

探针又数了一遍，g++ 上透明版一万次查询调了 163330 次 `strlen`，平均下来每次查询咱们数到 16.3 次。咱们的解释是树上每比较一次它都得对 `const char*` 现算一回长度，而非透明版构造了一次临时 string 之后，沿树往下用的就都是已经知道的长度了，这是咱们从探针数字推出来的，咱们没有单独验证过。所以透明查找的收益是零构造，键短的时候在 g++ 上耗时反而高三成多，键长到构造一个 string 真要花工夫的时候才划算，而且它快不快还看编译器。

## 修法：关联容器用自己的 find

关联容器查东西的时候，咱们用容器自己的成员函数，`find`、`count`、C++20 的 `contains`，它们走的就是前面说的那棵红黑树，每比较一次就扔掉了一半。开头那约 600 倍的差就是普通 `find` 的成绩，本案要说的是成员 `find` 对 `std::find_if`，跟透明不透明是没关系的。配套的 `fixed.cpp` 是带透明比较器的版本，它的三遍数上一节刚报过，比 `std::find_if` 的 27 秒快四百多倍，少的那一点就是透明版在 g++ 上慢的那三成。

## 原来的写法什么时候还能用

`std::find_if` 该出场的地方是按值找。比如在一万条配置里找第一个值等于 0 的条目，map 的序是按 key 排的，拿它找值的话派不上用场，这时候 `std::find_if` 就是对的工具。按 key 找的话，咱们一律用 `find`。

## 参考

- [std::find](https://en.cppreference.com/w/cpp/algorithm/find) 讲的是通用查找算法的复杂度，咱们用 /tmp 下的计数变体量到的那 4449 次就是按它说的 `At most N` 那句扫出来的。
- [std::map::find](https://en.cppreference.com/w/cpp/container/map/find) 讲的是成员 find 的对数复杂度，透明重载的说明也在这页。
- [std::less<void>](https://en.cppreference.com/w/cpp/utility/functional/less_void) 讲的是透明比较器怎么推出参数类型，咱们用 `std::less<>` 开透明查找靠的就是它。
