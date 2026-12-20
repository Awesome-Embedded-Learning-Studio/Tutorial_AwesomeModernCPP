---
title: "缓存行、预取与局部性"
description: "数据结构 primer 第二十四篇。数组为什么比链表快，咱们从 CPU 按行搬内存讲起：一条缓存行常见 64 字节，空间局部性让顺序访问把整行用上，硬件预取猜得到下一步，指针追逐和随机下标把这两样都破坏掉。一个依赖链实验量出从 1.2 ns 到 115 ns 的延迟台阶，两百万个 int 的三路对比给出了顺序读、list 顺序读和随机读的耗时。"
chapter: 7
order: 24
tags:
  - host
  - cpp-modern
  - 容器
  - 基础
  - 入门
  - beginner
difficulty: beginner
platform: host
reading_time_minutes: 9
prerequisites:
  - "动态数组：一块会搬家的内存"
  - "三份代价：没有下标、缓存、指针开销"
related:
  - "Cuckoo 哈希"
  - "建堆为什么是线性的，为什么还吃缓存"
cpp_standard: [11]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 缓存行、预取与局部性

[三份代价：没有下标、缓存、指针开销](04-linked-list-three-costs.md)量过链表和数组的耗时，那时候咱们把差出来的那部分统一叫作缓存，没有往下问。为什么数组读得快，为什么链表节点挨个走却慢，为什么把数组的访问顺序打乱以后，同一个数组也会慢下来。答案全在 CPU 跟内存打交道的方式上，这一篇把缓存行、预取和局部性三件事摆开讲。

## CPU 从内存搬数据，按行搬

咱们看 CPU 取一个字节时到底拿了多少。内存被切成一段段等长的块，一段叫一条缓存行，常见的 x86-64 处理器上一条 64 字节。CPU 读某个变量，机器会把包含它的整条行一起取进缓存，读一个 4 字节的 int，另外 60 字节也一起到了。写也一样，改一个字节，整条行都得在缓存里。本机跑 `getconf LEVEL1_DCACHE_LINESIZE` 给出 64，C++17 的标准常量 `std::hardware_destructive_interference_size` <RefLink :id="1" preview="cppreference, std::hardware_destructive_interference_size 页面" /> 也给出 64，咱们没写死一个数字，机器报了才算。

缓存层级也是按这个粒度搭的，靠近核心的 L1 小、快，往外 L2、L3 一层层变大变慢，最外面是主内存。咱们用一条依赖链把延迟量出来，工作集从小到大，看每次访问要等多久：

```terminal
$ g++ -std=c++23 -O2 code/examples/vol3/primer_24_cache_locality.cpp -o /tmp/primer_24_cache_locality && /tmp/primer_24_cache_locality
== 实验一：工作集与一次依赖访问的延迟 ==
  N=    1024     1.21 ns/次访问
  N=    8192     1.22 ns/次访问
  N=   65536     2.87 ns/次访问
  N= 1048576     9.72 ns/次访问
  N=16777216   115.00 ns/次访问

== 实验二：两百万个 int，三种走法 ==
  vector 顺序读                0.41 ms
  list 顺序读                  1.81 ms
  vector 随机读                1.08 ms

sink=2000001000000
```

咱们逐段念上面的输出。一千个 int 是 4 KiB，全装得进 L1，一次访问 1.21 ns。到八兆字节，工作集跳出 L3，延迟跳到八十多倍。实验里的依赖链每个节点指向随机下一个下标，访问之间互相依赖，CPU 没法提前算，只能等。数字会随机器变，量级差和跳变的趋势在每个平台上都看得到。

## 空间局部性：把一整行用上

顺序读数组是缓存最喜欢的工作方式。您读 `v[0]`，缓存行把 `v[0]` 到 `v[15]` 一起取回来，后面十五次访问全落在 L1 里。咱们在实验心里默数，一趟 `sum += v[i]` 循环，每十六个元素只触发一次内存访问。链表没有这个便宜：每个节点有自己的地址，节点之间靠指针串着，读完一个节点得等下一个地址算出来，每跳一次都要跳到另一条行，缓存行剩下的空间多半白拿了。

链表还有一个隐藏的开销，节点本身比元素大。咱们比一下两百万个 int 的体量，数组占 8 MB，`std::list<int>` 每个节点多两个指针，整个表要几十 MB，同样的访问量，要搬的字节数就多出几倍。`list 顺序读`那行 1.81 ms 跟 `vector 顺序读`的 0.41 ms，在两处上都吃了亏，一处是每条节点换一次行，一处是总字节数大。

<StructureTrace kind="stride" />

## 预取：硬件猜您下一步要读什么

顺序访问还有一个加速来源，硬件预取器。CPU 看到您连续访问相邻地址，会主动把后面的几条行提前取进缓存，等您读到时数据已经到了，等待的时间被藏进计算里。指针追逐和随机下标不满足这个条件，下一个地址要等当前节点读完才知道，预取器猜不出来，只能一次一次等内存。实验一里故意把路由堵死，依赖链的数值升到 115 ns，原因就在这里。

顺序读数组的 0.41 ms 和随机读数组的 1.08 ms 把差别摆得很明白。随机读还是同一个数组，一个字节都没多，只是相邻两次访问跳来跳去，每次都可能遇到没取回的行，预取器也帮不上。您要是写的是 `for (int i : perm) s += data[i]`，`perm` 本身是顺序的，`data[i]` 是随机的，编译器也没法替您把地址算到前面去。

## 缓存行怎么影响容器设计

咱们挑容器时看布局。`std::vector` 把同类型元素一个挨一个排，下标访问没有指针跳转，遍历时地址单调递增，硬件预取和空间局部性都能用上。`std::list` 把每个元素包进节点，节点在堆上各自分配，遍历退化成串行的指针追逐。`std::deque` 在分块内部保持数组的样子，跨块时才换一次指针，属于折中。

多线程还会碰到另一面。咱们让两个线程各改自己的变量，变量若落在同一条缓存行上，两个核心得来回争夺这一行的写权限，假共享能拖慢一大截。C++17 给的 `std::hardware_destructive_interference_size` <RefLink :id="1" preview="cppreference, std::hardware_destructive_interference_size 页面" /> 就是给对齐用的常量，让两个热点变量隔开足够远。

## 下一篇接什么

缓存的这些脾气不只影响读数组，后面还会反复用到。哈希表把 key 算成下标，下标落在哪个桶、怎样连成一片，都会回到这一篇讲的行与预取。下一篇 [通用哈希与哈希 DoS](25-universal-hashing-and-dos.md)，咱们看一个所有人都能算的哈希函数怎样被故意造出一堆冲突，把平均情形拖成最坏情形。

<OnlineCompilerDemo
  title="缓存行实验：工作集延迟与三种遍历走法"
  source-path="code/examples/vol3/primer_24_cache_locality.cpp"
  description="依赖链在同一台机器上量工作集从小到大的访问延迟，第二个实验对比 vector 顺序读、list 顺序读与 vector 随机读。计时数字随机器变化，量级和倍数关系不变。"
  allow-run
/>

<ReferenceCard title="参考文献">
  <ReferenceItem
    :id="1"
    author="cppreference.com"
    title="std::hardware_destructive_interference_size"
    publisher="cppreference.com"
    chapter="避免假共享所需的最小间隔，C++17 起提供，值由实现定"
    url="https://en.cppreference.com/w/cpp/thread/hardware_destructive_interference_size"
  />
</ReferenceCard>
