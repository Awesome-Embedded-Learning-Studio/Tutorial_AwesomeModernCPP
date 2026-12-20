---
title: "为什么要有 flat 容器：从红黑树节点跳转讲到连续数组上的二分"
description: "std::map 的每个元素各自住在堆上的一个节点里，查找时在节点之间跳来跳去。C++23 的 flat_map 把键和值分别放进一条排好序的连续数组，查找改成二分。本篇是专题的概览，实测两者的元素地址和 find 的比较次数，把 flat 容器的结构、收益和代价各过一遍，增删搬移、缓存与计时的实测都在后面几篇。"
chapter: 7
order: 2
tags:
  - host
  - cpp-modern
  - intermediate
  - 容器
  - map
difficulty: intermediate
platform: host
reading_time_minutes: 8
prerequisites:
  - "map 与 set 深入"
  - "新标准容器：flat_map、inplace_vector 与 mdspan"
related:
  - "map 与 set 深入：红黑树、异构查找与节点句柄"
  - "新标准容器：flat_map、inplace_vector 与 mdspan"
  - "flat 容器怎么用：flat_map、flat_set 与 multi 版本"
cpp_standard: [23]
contributors:
  - github: Charliechen114514
    roles: [author, maintain]
    note:
      zh: "文章撰写与长期维护"
      en: "Article writing and ongoing maintenance"
---

# 为什么要有 flat 容器：从红黑树节点跳转讲到连续数组上的二分

回答这个问题，我认为我们可以单刀直入，从地址上看看：

## 看一眼地址：map 的元素住在哪，flat_map 的元素住在哪

咱们直接把两个容器里每个值的地址打印出来。两个容器都装三个元素 `{1, 10}`、`{2, 20}`、`{3, 30}`：

<OnlineCompilerDemo
  title="打印 map 和 flat_map 里每个值的地址"
  source-path="code/examples/vol3/flat-containers/02_addr.cpp"
  description="运行后对比两组地址。map 相邻两个值差 48 字节，中间是节点的结构开销，flat_map 的值一个挨着一个，每个只隔 4 字节，末尾还打出键数组和值数组的首地址。地址每次运行会变。"
  run-options="-std=c++23"
  allow-run
>

```cpp
#include <cstdio>
#include <flat_map>
#include <map>

int main()
{
    std::map<int, int> tree{{1, 10}, {2, 20}, {3, 30}};
    std::flat_map<int, int> flat{{1, 10}, {2, 20}, {3, 30}};

    for (auto& [k, v] : tree) std::printf("map      key=%d 值的地址=%p\n", k, (void*)&v);
    for (auto kv : flat) std::printf("flat_map key=%d 值的地址=%p\n", kv.first, (void*)&kv.second);
    std::printf("flat_map 键数组首地址=%p 值数组首地址=%p\n", (void*)flat.keys().data(),
                (void*)flat.values().data());
}
```

</OnlineCompilerDemo>

```terminal
$ ./addr
map      key=1 值的地址=0x586f098c2044
map      key=2 值的地址=0x586f098c2074
map      key=3 值的地址=0x586f098c20a4
flat_map key=1 值的地址=0x586f098c20f0
flat_map key=2 值的地址=0x586f098c20f4
flat_map key=3 值的地址=0x586f098c20f8
flat_map 键数组首地址=0x586f098c20d0 值数组首地址=0x586f098c20f0
```

您把两组数字对一下。`map` 里三个值的地址相邻两个差 0x30，也就是 48 字节，中间那些空间是节点自己的开销，也就是 [map 与 set 深入](../06-map-set-deep-dive.md) 里画过的三个指针和颜色位，跟您存的数据没关系。`flat_map` 里三个值的地址紧紧挨着，一个 `int` 四个字节，整条数组就 12 字节。cppreference 对 `std::flat_map` 结构的描述也是这样 <RefLink :id="1" preview="cppreference, std::flat_map 页面" />：它是一个容器适配器，包装了两个底层容器。存键的数组是排好序的，每个键对应的值在存值的数组里占同一个下标，两条数组的元素个数始终相同。`sizeof` 量出来也跟这个结构对得上：

```terminal
$ g++ -std=c++23 -o sizes sizes.cpp && ./sizes
sizeof flat_map<int,int>=48 map<int,int>=48 flat_set<int>=24 set<int>=48
```

空对象的 `sizeof` 两者都是 48，这个数字看不出差别，笔者当初也没想到空对象会一样大。差别在装了元素以后：`map` 每多一个元素就多一个堆节点，本机上这个节点占了 48 字节，而 `flat_map` 每多一个元素只往数组里多塞键和值本身。所以节点容器的开销是每个元素一份，连续数组的开销是整个容器一份，元素越小、越多，这个比例拉得越开。

> 上面 `sizeof` 那一行换了编译器或机器数值会变，看的是趋势，您别把 48 记成常数。

## 查找时内存是怎么走的：树上是跳，数组上是二分

现在咱们回到开头那个问题：一次 `find` 到底碰了几次内存。

在红黑树上查一个键，每比较一次就得顺着指针跳到一个新节点。上面咱们已经看到节点是分散的。元素一多，一次查找要访问的节点数随树高增长，每个节点都单独分配在堆上，彼此不相邻，CPU 的缓存行（CPU 从内存搬数据的最小单位，一般 64 字节）装不下几个，比较次数一样是 O(log n)，但每次比较背后很可能是一次缓存未命中。咱们接下来看 flat 容器是怎么把这块常数压下去的。

`flat_map` 的做法是把这棵树拍平：键排好序放进一条连续数组，查找改成二分。笔者写一段裸的二分，把每次看的下标打出来，您就能看到它在数组上是怎么走的。键是 1 到 8，要找 6：

<OnlineCompilerDemo
  title="手写二分，打出每次看的下标"
  source-path="code/examples/vol3/flat-containers/02_probe.cpp"
  description="在排好序的 1 到 8 里找 6，运行后能看到二分走了三步，下标依次是 4、6、5，最后停在下标 5。"
  run-options="-std=c++23"
  allow-run
>

```cpp
#include <cstdio>
#include <vector>

int main()
{
    std::vector<int> keys{1, 2, 3, 4, 5, 6, 7, 8};
    int key = 6;
    std::size_t lo = 0, hi = keys.size();
    while (lo < hi) {
        std::size_t mid = lo + (hi - lo) / 2;
        std::printf("看下标 %zu（键 %d）\n", mid, keys[mid]);
        if (keys[mid] < key) lo = mid + 1;
        else hi = mid;
    }
    std::printf("停在下标 %zu，键是 %d\n", lo, keys[lo]);
}
```

</OnlineCompilerDemo>

```terminal
$ ./probe
看下标 4（键 5）
看下标 6（键 7）
看下标 5（键 6）
停在下标 5，键是 6
```

三步就停了，走的下标是 4、6、5。这里有意思的地方是下标 4 和 5 只差一个 `int`，它们大概率在同一个缓存行里，而树上相邻两次比较访问的节点没有同样的保证。标准对 `flat_map::find` 的要求跟 `map` 一样，都是对数复杂度 <RefLink :id="4" preview="cppreference, std::flat_map::find 页面" />。所以咱们不指望比较次数变少，省下来的是每次比较之后找数据的那段时间。

不过比较次数到底差多少，咱们也可以数一数。做法是给两个容器各配一个会计数的比较器，装 1024 个元素，把每个键都 `find` 一遍，记最坏的那次：

<OnlineCompilerDemo
  title="数一数 find 的最坏比较次数"
  source-path="code/examples/vol3/flat-containers/02_cmp.cpp"
  description="给两个容器各配一个会计数的比较器，装 1024 个元素把每个键都查一遍。运行后输出最坏那次 map 和 flat_map 各比较了多少次，再单独输出查一个不存在的键时各比较了多少次。"
  run-options="-std=c++23"
  allow-run
>

```cpp
#include <cstdio>
#include <flat_map>
#include <map>

long tree_count = 0;
long flat_count = 0;
struct TreeLess {
    bool operator()(int a, int b) const { ++tree_count; return a < b; }
};
struct FlatLess {
    bool operator()(int a, int b) const { ++flat_count; return a < b; }
};

int main()
{
    constexpr int n = 1024;
    std::map<int, int, TreeLess> tree;
    std::flat_map<int, int, FlatLess> flat;
    for (int i = 0; i < n; ++i) {
        tree.emplace(i, i);
        flat.emplace(i, i);
    }

    long worst_tree = 0, worst_flat = 0;
    for (int key = 0; key < n; ++key) {
        tree_count = flat_count = 0;
        (void)tree.find(key);
        (void)flat.find(key);
        if (tree_count > worst_tree) worst_tree = tree_count;
        if (flat_count > worst_flat) worst_flat = flat_count;
    }
    std::printf("1024 个元素，find 最坏比较次数：map=%ld flat_map=%ld\n", worst_tree, worst_flat);

    tree_count = flat_count = 0;
    (void)tree.find(n);  // 不存在的键
    (void)flat.find(n);
    std::printf("查一个不存在的键：map=%ld flat_map=%ld\n", tree_count, flat_count);
}
```

</OnlineCompilerDemo>

```terminal
$ ./cmp
1024 个元素，find 最坏比较次数：map=19 flat_map=12
查一个不存在的键：map=18 flat_map=10
```

嗯？为什么是这个结果呢？红黑树的比较要沿着树高走，1024 个元素在 libstdc++ 上按顺序插入，最坏要走到 19 次比较。二分每比较一次就砍掉一半，log₂1024 是 10，本机实测最坏 12 次。计数只回答比较次数这一件事，缓存命中情况和真正的计时实测在 [查找为什么快](03-why-lookup-is-fast.md)。

<StructureTrace kind="lookup" />

## 代价：增删要搬元素，迭代器跟着失效

连续数组不是白来的，笔者把代价分成两条讲。往排好序的数组中间插一个元素，后面的元素全部得往后挪一格，删除反过来往前挪。标准对这一点写得很直白：`insert` 的复杂度与 `size()` 成线性 <RefLink :id="2" preview="cppreference, std::flat_map::insert 页面" />，`erase` 同样 <RefLink :id="3" preview="cppreference, std::flat_map::erase 页面" />。而 `map` 的增删是对数复杂度。

搬移实验本篇不跑，[增删为什么慢](04-why-insert-is-slow.md) 会把插入前后的地址变化重新量一遍。这个开销跟着元素个数走，咱们装一百万个元素往最前面插一个，就是一百万次搬移，`map` 则完全不动别的节点。

失效规则跟着存法走。`map` 的元素住在各自的节点上，插入别的键不会动这个节点，所以咱们插入之前拿到的指针、引用、迭代器插完还能接着用，[map 与 set 深入](../06-map-set-deep-dive.md) 里讲失效的地方说的就是这个：插入不失效任何已有迭代器，删除只失效被删的那个。`flat_map` 没有这个待遇，插入一次通常全部迭代器和引用都失效，删除让删除点及其之后的失效，cppreference 的引文和细则笔者放在[增删为什么慢](04-why-insert-is-slow.md)。您要是把 `std::map` 的习惯照搬过来，边遍历边留着某个元素的引用，回头再通过它改值，在 `flat_map` 上就是未定义行为。

::: warning
笔者得提醒两句。线性开销在元素是 `std::string` 这类非平凡类型时更重，因为搬移走的是移动构造或移动赋值，而不是整块 `memcpy`，如果您的用法是一边查一边插，`map` 的对数增删大概率更合适，咱们别只看查找快就换过去。咱们从 `flat_map` 拿到引用或迭代器以后，中间只要插过一次，就全部当失效处理。
:::

## 什么时候选它

讲到这儿，代价和收益都摆在桌上了，笔者把选型判据列一下，您可以逐条对照自己的场景：

- 数据建一次、查很多次：配置表、错误码到文案的映射、枚举到名字的映射。这类数据启动时灌进去，之后只有 `find` 和遍历，线性增删的代价在这里一次付清。
- 元素数量一直很小。这个规模上占大头的是每个元素省下的节点开销和分配次数，上面 `sizeof` 和地址那两组数字说的就是它。
- 没有任何代码长期持有指向元素的引用或迭代器。
- 内存紧的地方，比如嵌入式上几千个元素的查表。每个元素省下的几十字节节点开销，在小板子上是能算出来的。

反过来，下面这些情况笔者建议留在 `map`：运行时频繁增删，尤其是元素类型搬起来贵的。有外部结构长期保存元素的指针或引用。需要用节点句柄 `extract` 在容器之间搬节点，这一点在 [map 与 set 深入](../06-map-set-deep-dive.md) 讲过，flat 版本没有节点句柄，[flat_map 跟 map 不一样的地方](07-flat-map-vs-map-differences.md) 会实测。

还有一条边界：如果您要的是无序加均摊常数查找，那该看的是 `unordered_map`。flat 容器保留了有序遍历和 `lower_bound` 这些关联容器的能力，`unordered_map` 没有，两者的适用场景本来就分开。

## 把四个容器认一下

`flat_map`、`flat_set`、`flat_multimap`、`flat_multiset` 是四个模板，头文件分别是 `<flat_map>` 和 `<flat_set>`，都是 C++23 进的标准，`flat_map` 的提案是 P0429 <RefLink :id="5" preview="Zach Laine, A Standard flat_map, P0429R9, 2022" />，`flat_set` 的提案是 P1222 <RefLink :id="6" preview="Zach Laine, A Standard flat_set, P1222R4, 2022" />，咱们这个小专题讲的就是它们。`flat_set` 只有键，`flat_multimap` 和 `flat_multiset` 允许重复键。特征测试宏是标准为每个特性定义的宏，编译器拿它在编译期自报某个特性实现了没有，宏的值按年月编成版本号，下面输出里的 202511L 就是 2025 年 11 月这一版。本机 libstdc++ 上它们的特征测试宏是这样的：

```terminal
$ printf '#include <flat_map>\n' > v.cpp && g++ -std=c++23 -dM -E v.cpp | grep __cpp_lib_flat_map
#define __cpp_lib_flat_map 202511L
```

查找那一头的缓存与计时实测，在 [查找为什么快](03-why-lookup-is-fast.md)。四个容器怎么声明、怎么用 `sorted_unique` 标签和 `insert_range` 批量灌数据、multi 版本的 `equal_range` 和 `count` 怎么用，笔者都放在[flat 容器怎么用](05-four-flat-containers-usage.md)那一篇。

<ReferenceCard title="参考文献">
  <ReferenceItem
    :id="1"
    author="cppreference.com"
    title="std::flat_map"
    publisher="cppreference.com"
    chapter="容器适配器的结构描述与成员类型"
    url="https://en.cppreference.com/w/cpp/container/flat_map"
  />
  <ReferenceItem
    :id="2"
    author="cppreference.com"
    title="std::flat_map::insert"
    publisher="cppreference.com"
    chapter="线性复杂度与迭代器失效说明"
    url="https://en.cppreference.com/w/cpp/container/flat_map/insert"
  />
  <ReferenceItem
    :id="3"
    author="cppreference.com"
    title="std::flat_map::erase"
    publisher="cppreference.com"
    chapter="线性复杂度与失效范围"
    url="https://en.cppreference.com/w/cpp/container/flat_map/erase"
  />
  <ReferenceItem
    :id="4"
    author="cppreference.com"
    title="std::flat_map::find"
    publisher="cppreference.com"
    chapter="对数复杂度"
    url="https://en.cppreference.com/w/cpp/container/flat_map/find"
  />
  <ReferenceItem
    :id="5"
    author="Zach Laine"
    title="A Standard flat_map (P0429R9)"
    publisher="WG21"
    :year="2022"
    chapter="进 C++23 的定稿，修订记录在 0.1 节"
    url="https://www.open-std.org/jtc1/sc22/wg21/docs/papers/2022/p0429r9.pdf"
  />
  <ReferenceItem
    :id="6"
    author="Zach Laine"
    title="A Standard flat_set (P1222R4)"
    publisher="WG21"
    :year="2022"
    chapter="flat_set 的提案"
    url="https://www.open-std.org/jtc1/sc22/wg21/docs/papers/2022/p1222r4.pdf"
  />
</ReferenceCard>
