---
title: "只想查一个键，查询完容器变大了：operator[] 的隐式插入"
description: "要查配置里有没有某个键，顺手写了 config[key]。可 std::map 的 operator[] 在键不存在时会插入一个默认值，查询变成了写操作。查 100 个不存在的键，容器多了 100 条垃圾，每条 72 字节。-Wall 零警告，const map 上才编不过。多线程下两个线程同时查是 data race，TSan 能抓。修法是 find、count 或者 C++20 的 contains。"
chapter: 16
order: 3
difficulty: intermediate
platform: host
reading_time_minutes: 6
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
cpp_standard: [11, 20]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 只想查一个键，查询完容器变大了：operator[] 的隐式插入

这一篇是 Ineffective C++ 的第三案，也是容器与标准库组的第三篇。查过 map 的您可能也这样写：`if (config["key"] == 0)`，看着是查询的写法，其实它做的是插入。

## 一段看起来很合理的查询

咱们这一篇要看的代码就这么几行：写它的人想查 100 个键在不在配置里，`config[...]` 是他最顺手的写法，可每一次查询都变成了插入。代码文件 ineffective.cpp 就贴在下面了，顶上的注释头省了，咱们从 `#include` 看起：

```cpp
#include <cstdio>
#include <map>
#include <string>

int main() {
    std::map<std::string, int> config = {{"timeout", 30}, {"retries", 3}};

    // 查 100 个不存在的键，用 operator[]
    for (int i = 0; i < 100; ++i) {
        int v = config["key_" + std::to_string(i)];    // 键不存在，插入默认值 0
        (void)v;
    }
    std::printf("after 100 operator[] lookups: size=%zu\n", config.size());

    // 对照:find 不插入
    std::map<std::string, int> config2 = {{"timeout", 30}, {"retries", 3}};
    for (int i = 0; i < 100; ++i) {
        auto it = config2.find("key_" + std::to_string(i));
        (void)it;
    }
    std::printf("after 100 find lookups:      size=%zu\n", config2.size());

    return 0;
}
```

配套的代码就在 `code/volumn_codes/ineffective-cpp/03-operator-bracket-inserts/` 目录里，咱们把它编译跑了一遍，跑出来的输出也贴在这里：operator[] 的一组报了 `after 100 operator[] lookups: size=102`，find 的一组报了 `after 100 find lookups:      size=2`。查了 100 次，`config` 的 size 就从 2 涨到了 102，多出来的 100 条全是默认值 0，而 find 那一组查完还是稳稳的 2。这样的写法编译器一声都不吭，`-Wall` 全开了也没有一条警告。

## operator[] 为什么非插不可

咱们翻 [cppreference 的 `operator[]` 页面](https://en.cppreference.com/w/cpp/container/map/operator_at)，上面的话说得很直白：

```text
Returns a reference to the value that is mapped to a key equivalent to key or x respectively, performing an insertion if such key does not already exist.

Inserts value_type(key, T()) if the key does not exist.
```

第二条引文是 until C++11 的措辞，C++11 起的措辞换成了 piecewise_construct 的原地构造，行为是一样的。这里的根子全在返回类型上，`operator[]` 返回的是引用 `T&`，键不存在的时候，内存里没有现成的对象让它引用，标准只好构造一个带默认值的对象，把它插进了容器，再把引用交到咱们手上。`find` 走的是另一条路，它返回的是迭代器，找不到的时候给咱们一个 `end()` 完事，`end()` 是容器末尾再往后一位的迭代器，咱们拿到它就等于没找到，什么也不用造，所以咱们只想查一查、并不打算改内容的话，`find` 才是对的工具。

咱们要是手里是个 const 的 map，偏偏写了 `operator[]`，编译器当场就把咱们拦下来了，报出来的错误长这样：

```text
error: passing 'const std::map<...>' as 'this' argument discards qualifiers
```

换成不带 const 的 map，同样的写法能编过，所以编译器只在 const 的场合拦咱们，非 const 的地方它不管，插入是悄悄完成的。

`at()` 的做法不一样，查不到的时候它什么都不插，直接给咱们抛一个 `std::out_of_range`，`what()` 里报的是 `map::at`，一看就知道是查了个空。`unordered_map` 的 `operator[]` 是同样的脾气，缺的键照样给咱们插，咱们拿它跑一遍，元素的个数从 2 涨到了 102。

## 100 条垃圾，7200 字节

咱们重载了 `operator new`，把申请内存的次数数了一遍（`operator new` 是 new 背后真正申请内存的函数，咱们重载它就能数出申请了几回）。`operator[]` 查 100 个缺失的键，咱们数出 allocations=100 bytes=7200，也就是查了 100 回就分配了 100 回。`find` 查了 100 次，allocations 就停在 0 了，咱们一次分配也没有看到。每个节点就占 72 字节了。`std::map` 的节点都挂在一棵红黑树上，红黑树就是按 key 排好序的平衡二叉树，咱们看到的每个节点头上 32 字节存的是树用的父指针、左右子指针和颜色，再加上 `pair<string,int>` 的 40 字节，键字符串走的是 SSO，短的字符串直接存进节点本身，不过堆，所以这部分没有额外的堆分配。`map` 初始化 2 条的时候 allocations=2 bytes=144，咱们反推出每个节点就是 72 字节。

所以咱们看到的不是泄漏，程序退出的时候这些内存会释放。可垃圾数据偏偏把容器撑大了，后面的遍历、复制、序列化都会多算这 100 条。

## 多线程下，查询成了数据竞争

单线程的行为咱们已经摸清了，咱们把这个查询搬到多线程下试试。程序是在 /tmp 下写的 `e12_race.cpp`，没有进配套的目录，它起了 4 个线程，每个线程把同一个缺失的键查 10000 回，头一个组是 `find` 的只读查询，第二个组用的是 `operator[]`。源码注释里提到的 TSan 是 ThreadSanitizer 的缩写，编译器自带的线程竞争检测器，下面跑的时候咱们会把它打开。源码咱们原样贴在下面，注释头把两个组的跑法都写了，include 和 `main` 也一并带上了，输出的行号才和源码对得上：

```cpp
// /tmp/e12_race.cpp —— 4 个线程并发查同一个不存在的键。
// 先跑对照组: find 只读，TSan 应零报错。
// 再跑 operator[] 组: 键不存在时走插入路径，4 线程同时写同一个 std::map，TSan 应报 data race。
#include <cstdio>
#include <map>
#include <string>
#include <thread>

constexpr int kThreads = 4;
constexpr int kLoops = 10000;

int main() {
    std::printf("== control group: find, %d threads x %d lookups of a missing key ==\n", kThreads, kLoops);
    {
        std::map<std::string, int> config;
        std::thread t[kThreads];
        for (int i = 0; i < kThreads; ++i)
            t[i] = std::thread([&config] {
                for (int j = 0; j < kLoops; ++j) {
                    auto it = config.find("ghost");
                    (void)it;
                }
            });
        for (int i = 0; i < kThreads; ++i) t[i].join();
        std::printf("control group done: size=%zu (expect 0, find never inserts)\n", config.size());
    }
    std::printf("== racy group: operator[], %d threads x %d lookups of a missing key ==\n", kThreads, kLoops);
    {
        std::map<std::string, int> config;
        std::thread t[kThreads];
        for (int i = 0; i < kThreads; ++i)
            t[i] = std::thread([&config] {
                for (int j = 0; j < kLoops; ++j) {
                    int v = config["ghost"];  // key missing -> insertion path -> writes the tree
                    (void)v;
                }
            });
        for (int i = 0; i < kThreads; ++i) t[i].join();
        std::printf("racy group done: size=%zu\n", config.size());
    }
    return 0;
}
```

跑检测的时候咱们把前面说的 TSan 打开，咱们在命令行加上 `-fsanitize=thread` 就能启用，这回用的完整参数是 `-O1 -g -fsanitize=thread -pthread`。它一口气报了 4 个 `WARNING: ThreadSanitizer: data race`，退出码倒是 66，SUMMARY 行给出了文件名、行号和函数名：`SUMMARY: ThreadSanitizer: data race /tmp/e12_race.cpp:34 in operator()`。这个 34 咱们对着上面贴的源码一数就对上了，34 行就是 `config["ghost"]` 所在的那一句，也就是 `operator[]` 的调用点。

写入方的栈里最要紧的两帧是 `_M_emplace_hint_unique (stl_tree.h:3254)` 和 `std::map::operator[] (stl_map.h:559)`，从这里咱们就能看出有线程正在造新节点，把它挂到了树上。读取方的栈是另一条路，它从 `operator[] (stl_map.h:556)` 进到了 `lower_bound`，咱们跟着栈往下走到 `_M_lower_bound`，底下还有几帧是 string 的比较，这一路正是它顺着树一层层往下找的过程。写入的一方在改树，读取的一方在读同一棵树，中间没有任何加锁的动作，所以 TSan 报的就是这个 data race。

find 的对照组咱们也跑了，同样的 4 个线程，同样的 10000 次，跑完了，咱们一个报错也没有看到。所以把上面的两边放在一起看，惹事的源头就落在 `operator[]` 的那一句查询上，键不存在的时候它走了插入的路径，把树改了。只读的查找怎么从 `operator[]` 手里拿回来，下一节咱们就讲这个。

## 修法：find、count、contains，各管各的

只读的查找咱们不再经过 `operator[]`，要拿值的改调 `find`，只问在不在的改调 `count()` 或者 C++20 的 `contains()`，`config` 就不会再越查越大了。下面贴的是 fixed.cpp 里的 `main`，注释头的 4 行加一个空行，连着三个 include 一起省了：

```cpp
int main() {
    std::map<std::string, int> config = {{"timeout", 30}, {"retries", 3}};

    for (int i = 0; i < 100; ++i) {
        auto it = config.find("key_" + std::to_string(i));
        if (it != config.end()) {
            std::printf("found %s = %d\n", it->first.c_str(), it->second);
        }
    }
    std::printf("after 100 find lookups: size=%zu\n", config.size());
    return 0;
}
```

咱们把改好的版本编译跑一遍，看到的输出就一行：

```text
after 100 find lookups: size=2
```

三条路咱们分开来说，您按手里的事挑：

- 要拿值就用 `find`，它返回的是迭代器，键在 `map` 里的时候它指向找到的元素，键不在的时候就返回 `end()`，咱们判断完了再决定读不读值。
- 只问在不在就用 `count()`，它返回的不是 1 就是 0，咱们连迭代器都不用碰。
- C++20 又添了 `contains()`，它返回的就是一个 `bool`，咱们只想知道键在不在的话，拿它替换 `find` 加 `end()` 的判断，一行就问完了。

剩下的 `operator[]` 和 `at()` 也各有各的去处。`operator[]` 咱们就把它留给“没有就插”的场合，咱们真要往 `map` 里添新键的时候才轮到它。要读值又不想插的时候就交给 `at()`，它找不到键的时候就抛 `std::out_of_range`。

## 原来的写法什么时候还能用

咱们也别把 `operator[]` 一棍子打死，它的主场在计数器和累加表上，`counter[key]++` 的写法没有键就默认成 0 再加一，计数的场合正好用得上它。

反过来的场合咱们就得收手了，读配置、查缓存的存在性都是只读的事，咱们用 `find` 和 `contains()` 都行。

## 参考

- [std::map::operator[] - cppreference.com](https://en.cppreference.com/w/cpp/container/map/operator_at)：讲了 `operator[]` 在键不存在时插默认值的行为，还有它返回的引用怎么用。
- [std::map::find - cppreference.com](https://en.cppreference.com/w/cpp/container/map/find)：给了 `find` 的接口说明和返回值定义，找不到键时它返回的就是 `end()` 迭代器。
