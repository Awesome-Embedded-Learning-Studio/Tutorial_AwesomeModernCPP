---
title: "flat 容器查找为什么快：一次 find 碰了几次内存"
description: "上一篇数过 map 与 flat_map 的比较次数，本篇往下挖一层，看每次比较背后内存是怎么走的。笔者用 perf 量了两个容器在 100 万个键上的缓存计数，用 <chrono> 量了查找和遍历的耗时，把 P0429 提案者关于 find 与遍历的两段话译出来，再用小程序对照 P0429R6 写进标准的三条不变量。"
chapter: 7
order: 3
tags:
  - host
  - cpp-modern
  - intermediate
  - 容器
  - map
difficulty: intermediate
platform: host
reading_time_minutes: 10
prerequisites:
  - "map 与 set 深入"
  - "为什么要有 flat 容器：从红黑树节点跳转讲到连续数组上的二分"
related:
  - "flat 容器增删为什么慢：搬一个元素要付多少钱"
  - "新标准容器：flat_map、inplace_vector 与 mdspan"
cpp_standard: [23]
contributors:
  - github: Charliechen114514
    roles: [author, maintain]
    note:
      zh: "文章撰写与长期维护"
      en: "Article writing and ongoing maintenance"
---

# flat 容器查找为什么快：一次 find 碰了几次内存

[上一篇](02-why-flat-containers.md) 咱们数过比较次数：1024 个元素查最坏的键，`std::map` 要比 19 次，`std::flat_map` 用二分只要 12 次。可比较次数只是事情的一半，另一半藏在每次比较背后，CPU 为了拿到被比较的那个键，得去内存里走一趟。树上的节点散在堆里，一趟很可能走出了缓存，数组上的二分访问的位置挨着，一趟大多留在缓存里。本篇笔者就把这一半展开：用 `perf` 量一遍缓存计数，用 `<chrono>` 量一遍查找和遍历的耗时，再把提案者写下的两段判断译给您看，收在 P0429R6 写进标准条文的三条不变量上。实验程序没随文贴全，您看趋势对得上就行。

## 缓存行：一次比较背后的一次内存旅程

现代 CPU 从内存搬数据有最小单位，叫缓存行，本机是 64 字节，您哪怕只要一个字节，硬件也搬一整行过来。程序在短时间内访问地址相邻的数据，第二次数过头一次搬回来的那行还在缓存里，这叫空间局部性，硬件预取器还会顺着访问规律把后面的行提前搬好。`flat_map` 的键数组是连续内存，二分每一步看的下标虽然跳，相邻两步的下标差距随范围减半迅速缩小，中段的下标常常落在同一个缓存行里，上一篇地址实验里 0x586f098c20f4 和 0x586f098c20f8 只差四个字节，相邻元素共用一个缓存行，咱们在上一篇的输出里已经见过一回。`map` 那边没有这个待遇，每个节点单独分配，上一篇量出相邻节点隔着 48 字节的空隙，地址看着挨着，可挨着的原因是这一小片堆的巧合，元素一多，节点散在整个堆上，相邻两次比较落在同一缓存行里的把握就没有了。

咱们用 `perf` 把两个容器各量一遍。`perf` 是 Linux 自带的性能计数工具，能让程序把 CPU 硬件计数器上的数字报出来。两边都装 100 万个 `int` 键，把查找顺序打乱以后把每个键 `find` 一遍，量的计数是缓存引用、末级缓存未命中和一级数据缓存未命中，对应输出里的 `cache-references`、`cache-misses` 和 `L1-dcache-load-misses`。末级缓存是多级缓存里离 CPU 最远、容量最大的那层。输出里计数器名后面的 `:u` 表示只统计用户态的事件，`seconds user` 和 `seconds sys` 是程序在用户态和内核态里各花的时间，程序自己打印的 `sink=` 是查找结果的累加和，用来防止编译器把整个查找循环当死代码优化掉：

```terminal
$ perf stat -e cache-references,cache-misses,L1-dcache-load-misses ./find_map
sink=499999500000

 Performance counter stats for './find_map':

        66,331,311      cache-references:u
        16,300,301      cache-misses:u
        50,596,352      L1-dcache-load-misses:u

       0.736454890 seconds time elapsed

       0.719748000 seconds user
       0.011995000 seconds sys
```

```terminal
$ perf stat -e cache-references,cache-misses,L1-dcache-load-misses ./find_flat
sink=499999500000

 Performance counter stats for './find_flat':

        44,037,880      cache-references:u
        14,912,078      cache-misses:u
        35,607,600      L1-dcache-load-misses:u

       0.110547722 seconds time elapsed

       0.110592000 seconds user
       0.000000000 seconds sys
```

> 计数和耗时换了机器、换了编译器版本都会变，您看趋势就行，这几个数别记。

咱们把三组计数放在一起看。一级数据缓存未命中差距最明显，`map` 的 5060 万对上 `flat_map` 的 3560 万，`map` 多出四成上下，这正是节点散落堆上的直接后果，树上每比较一次就要碰一块大概率不在一级缓存里的内存。末级缓存未命中两边接近一些，1600 万对 1490 万，说明大头的差距发生在离 CPU 最近的一级缓存里。程序整个跑完的耗时差距更狠，0.74 秒对 0.11 秒，差出六倍多，缓存计数解释了其中一部分，剩下的部分咱们到下一节接着看。

## 二分的分支，预测器帮不上忙

缓存之外还有一层因素，咱们逐层看过去。CPU 流水线希望每条条件分支的方向都能被猜中，猜中了就提前把后面的指令准备好。二分往左还是往右取决于被比较的键，键的分布对预测器没有规律可讲，所以二分的分支预测命中率天生不高。树上的查找同样受这个限制，而且它比较的次数更多、每次比较的内存代价更贵，两头吃亏。二分这边编译器改不改写、怎么改写各家不一，分支这一层咱们不单独量。

提案者对这一点有交代，咱们看原话。P0429R0 的 2.3 节 <RefLink :id="2" preview="Zach Laine, A Standard flat_map, P0429R0, 2016" /> 在贴完 find 的基准图以后写了一句，说 find 的性能才是有意思的地方。他还补了半句，不同平台给出的结果差异惊人，原文是 strikingly different。也就是说这块常数受实现和硬件的影响很大。

咱们拿 1024 个键量趋势，两个容器各把每个键查 1000 遍，`<chrono>` 的 `steady_clock` 计时，结果累加到 `sum` 里末尾打印出来，防止编译器把整个循环当死代码优化掉，连跑五遍：

```terminal
$ ./time_find
== run 1 ==
map find      3764 us
flat_map find 3147 us
sink=1047552000
== run 2 ==
map find      3613 us
flat_map find 3075 us
sink=1047552000
== run 3 ==
map find      4577 us
flat_map find 3207 us
sink=1047552000
== run 4 ==
map find      3787 us
flat_map find 3336 us
sink=1047552000
== run 5 ==
map find      3553 us
flat_map find 3267 us
sink=1047552000
```

五遍全是 `flat_map` 更快，快的幅度在三成以内浮动。趋势稳定，幅度别当常数记：小表能整个塞进缓存，两者差距就缩到这一成上下，表一大到缓存装不下，差距就拉开，上面 100 万键的 `perf` 实验里已经拉开到六倍了。上一节没解释完的那一部分，笔者倾向于记在节点访存的随机性头上，树越高，一次 `find` 顺着的指针越多，每一根都可能在缓存外面。

## 遍历才是赢得最多的地方

查找的对数优势讲完了，提案者认为更大的红利在遍历。P0429R0 的 2.5 节 <RefLink :id="2" preview="Zach Laine, A Standard flat_map, P0429R0, 2016" /> 开头他写道：对连续存储的版本来说，遍历便宜得多，任何基于节点的关联容器遍历起来都比拍平的版本慢，对遍历大户来说，这一点可能就是决定运行时表现的考虑。道理咱们已经备齐了：顺序遍历连续数组是硬件预取最爱的访问模式，一行接一行搬进来，每个元素几乎不花额外成本，红黑树的遍历却要在整棵树里按中序来回跳，跳一次是一段没有把握的内存。

咱们照提案者的说法量一遍。两个容器各装 100 万个元素，顺序遍历把值累加进 `sum`，计时打在末尾，同样连跑五遍：

```terminal
$ ./time_iter
== run 1 ==
map iterate      3635 us
flat_map iterate 191 us
sink=999999000000
== run 2 ==
map iterate      3525 us
flat_map iterate 201 us
sink=999999000000
== run 3 ==
map iterate      3400 us
flat_map iterate 191 us
sink=999999000000
== run 4 ==
map iterate      4061 us
flat_map iterate 196 us
sink=999999000000
== run 5 ==
map iterate      3479 us
flat_map iterate 189 us
sink=999999000000
```

这里没有悬念，五遍全在 18 倍上下，`map` 走完 100 万个元素要三毫秒多，`flat_map` 只要零点二毫秒。咱们把两边的走法对一下就明白，顺序遍历连续数组，硬件预取一趟一趟把数据搬好，红黑树的中序遍历却要在整棵树里来回跳。查找的收益受缓存大小和键分布影响，遍历的收益几乎是存法本身送的，只要您的场景里遍历和顺序扫描占大头，`flat_map` 在这一项上的优势比查找稳得多。

<StructureTrace kind="scan" />

## 三条不变量：标准条文怎么绑住两条数组

快讲完了，咱们回头把标准对 `flat_map` 的要求看一眼。P0429R6 的 21.6.8 节第 4 条 <RefLink :id="3" preview="Zach Laine, A Standard flat_map, P0429R6, 2019" /> 写了它必须维持的三条不变量，逐条译过来是：第一，它装的键和值的个数相同。第二，键按比较对象排好序。第三，值容器里偏移 o 处的值，就是键容器里偏移 o 处的键关联的那个值。前面两条说的是单条数组自己的性质，第三条把两条数组绑在一起，一个下标在两边指同一对键值。这些条文后来经过库演进工作组（LEWG）和库工作组（LWG）一路打磨进了 C++23，两个组各管什么[来历那一篇](01-history-of-flat-containers.md)介绍过。

不变量听起来抽象，落到底就是两块连续内存。咱们写个小程序，把 `keys()` 和 `values()` 两条视图的 `data()` 地址和 `size()` 打出来，再把每个下标上的键值对打印一遍：

<OnlineCompilerDemo
  title="验证 flat_map 两条数组的三条不变量"
  source-path="code/examples/vol3/flat-containers/03_invariants.cpp"
  description="运行后打印键容器和值容器的首地址与元素个数，再逐个下标打印键和值的配对。个数相同、各自连续、同一个下标配同一个键值，三条不变量都能在输出里对上。地址每次运行会变。"
  run-options="-O2 -std=c++23"
  allow-run
>

```cpp
#include <cstdio>
#include <flat_map>

int main()
{
    std::flat_map<int, int> flat{{1, 10}, {2, 20}, {3, 30}};
    std::printf("键容器   data=%p size=%zu\n", (void*)flat.keys().data(), flat.keys().size());
    std::printf("值容器   data=%p size=%zu\n", (void*)flat.values().data(), flat.values().size());
    for (std::size_t o = 0; o < flat.keys().size(); ++o)
        std::printf("偏移 %zu：键 %d 值 %d\n", o, flat.keys()[o], flat.values()[o]);
}
```

</OnlineCompilerDemo>

```terminal
$ ./invariants
键容器   data=0x55ad10956040 size=3
值容器   data=0x55ad10956060 size=3
偏移 0：键 1 值 10
偏移 1：键 2 值 20
偏移 2：键 3 值 30
```

`size()` 都是 3，对上第一条，个数相同。地址差 0x20，两条数组各自连续，键按升序排着，对上第二条。偏移 0 是键 1 配值 10，偏移 1 是键 2 配值 20，对上第三条。您在代码里拿到的 `keys()` 和 `values()` 就是两条数组的视图 <RefLink :id="1" preview="cppreference, std::flat_map 页面" />，标准只管个数、顺序、配对三样对得上，查表时怎么布置缓存行，各家实现自己定。

## 往下看

查找这一侧的收益和依据都摆完了，连续存法的代价在另一头，插入和删除要搬元素。[下一篇](04-why-insert-is-slow.md) 咱们把搬移的代价实测出来，看看搬一个元素到底要付多少钱。

<ReferenceCard title="参考文献">
  <ReferenceItem
    :id="1"
    author="cppreference.com"
    title="std::flat_map"
    publisher="cppreference.com"
    chapter="容器适配器结构与 keys()、values() 视图"
    url="https://en.cppreference.com/w/cpp/container/flat_map"
  />
  <ReferenceItem
    :id="2"
    author="Zach Laine"
    title="A Standard flat_map (P0429R0)"
    publisher="WG21"
    :year="2016"
    chapter="2.3 节 find 的基准讨论，2.5 节遍历的收益"
    url="https://www.open-std.org/jtc1/sc22/wg21/docs/papers/2016/p0429r0.pdf"
  />
  <ReferenceItem
    :id="3"
    author="Zach Laine"
    title="A Standard flat_map (P0429R6)"
    publisher="WG21"
    :year="2019"
    chapter="21.6.8 节第 4 条的三条不变量"
    url="https://www.open-std.org/jtc1/sc22/wg21/docs/papers/2019/p0429r6.pdf"
  />
</ReferenceCard>
