---
title: "三份代价：没有下标、缓存、指针开销"
description: "数据结构 primer 第四篇。链表换来了插删只改指针，代价分三份：没有下标，跳到第 90 万元素 list 与 vector 差出四个数量级开外；节点散落堆上，顺序遍历实测慢约 15 倍，差在缓存；每个节点要多背指针，4 字节的 int 住 24 字节的节点。"
chapter: 7
order: 4
tags:
  - host
  - cpp-modern
  - 容器
  - 基础
  - 入门
  - beginner
difficulty: beginner
platform: host
reading_time_minutes: 8
prerequisites:
  - "节点与指针：把连续拿掉"
  - "插删只改指针"
related:
  - "地址不变与 splice"
  - "vector 深入：三指针、扩容与迭代器失效"
cpp_standard: [11]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 三份代价：没有下标、缓存、指针开销

上一篇收尾时咱们留了一句：list 自己的代价还有三份没有算，没有下标、吃缓存的亏、每个节点多背的指针。头插计时的百倍差距只比了 vector 的贵项对 list 的便宜项，综合胜负得把另一边也摊开才知道。本篇咱们挨个算，每一份都拿输出当证据，算完您再回头看链表值不值。

## 没有下标：找元素只剩问路

vector 的 `v[900000]` 为什么一步到位？因为格子连续，地址有公式：基地址加 900000 乘以格子宽度，纯算术就算出来了。链表的节点散落堆上，第 900000 个节点住在哪，没有任何公式能算，咱们只能从 `head` 出发，顺着纸条走 90 万步，这是唯一的路。所以 `std::list` 干脆没有 `operator[]`，写 `L[5]` 编译都过不了 <RefLink :id="1" preview="cppreference, std::list 页面" />。接口给不出来，O(1) 的下标链表真的做不到，给出来也只能每次从头走。

咱们跑一轮对比，同样是访问第 90 万元素，各来 100 次，链表这边用 `std::next`，它是沿着链走 n 步的标准写法：

```text
jump to elem #900000 x 100 tries | vector = 2 us | list = 164761 us
```

咱们读数字：同样是跳一百次，list 花的时间是 vector 的八万多倍，差出四个数量级开外。更麻烦的是问路的代价没法摊还：vector 的搬家贵在偶尔，摊还之后是常数，链表的问路每次都贵，走 i 步就是 i 步，问第 10 次和问第 100 万次一样实打实。

上一篇[插删只改指针](03-linked-list-insert-erase.md)留过一条限定，说链表插删 O(1) 的主语是已知位置，找位置另算。咱们在本节把计时数字贴出来了，上一篇留的限定有了实测，位置本身要花 O(n) 买。您手里能一步跳到的只有两头（`begin()` 和 `end()`），中间的任何位置都得走着去。

<StructureTrace kind="access" />

## 缓存这一关：散落堆上的代价

顺序遍历是链表最体面的活，咱们再来算第二份代价。从头走到尾一步不绕路，复杂度 O(n) 跟 vector 一样，按复杂度表两家打平。但咱们跑一下，两容器各装 100 万元素，从头到尾求和，跑 20 轮计时：

```text
walk 1000000 elems x 20 rounds | vector = 2462 us | list = 37271 us | sink = 19999980000000
```

咱们同样 100 万元素、同样走一遍，list 慢约 15 倍。复杂度一样，常数差出一个数量级，差在缓存上。输出最后一列的 `sink` 是二十轮里两个容器求和结果的累加。这个数正好等于 2 乘 20 再乘 0 到 999999 的和，说明两边都从头走到了尾。

CPU 取内存不按字节取，按缓存行（cache line，通常 64 字节）整块搬。vector 的 100 万个 `int` 挤在约 4 MB 的连续内存里：一次缓存未命中，64 字节进缓存，16 个 `int` 全在里面，后面 15 次访问全是命中。而且访问模式是严格的地址递增，硬件预取器（prefetcher）认得这个节奏，会提前把后面的行搬进来，等 CPU 真要用时数据已就位。咱们遍历 vector，几乎全程不等待。

链表的节点住得多散，地址清单能给咱们直接看。`std::list` 装 8 个元素，打印每个元素的地址：

```text
list of 8, element addresses:
  [ 0] 0000019B99206B80
  [ 1] 0000019B99206BC0
  [ 2] 0000019B99206C00
  [ 3] 0000019B99206C20
  [ 4] 0000019B99206C40
  [ 5] 0000019B99206C60
  [ 6] 0000019B991FEBB0
  [ 7] 0000019B991FE670
```

咱们读读看：前六个节点恰好住进同一片街区，第七、第八个被分到 30 多 KB 之外的另一条街。这已经是运气好了，连续 `push_back` 时分配器习惯性地把同尺寸的块往一处放。8 个节点就这样，百万节点的链上天南海北。每走一步，`next` 指向的地址都是一次跳跃：一个节点 24 字节，塞不满一条缓存行，一次未命中只服务一个元素。跳跃的地址毫无规律，预取器帮不上忙。每个元素一次缓存未命中，15 倍的差距就是一层一层攒出来的。

![缓存视角：vector 连续格子一行缓存行顺路服务多个元素，链表节点散落堆上每步一次跳跃](./asset/04-linked-list-three-costs/cache-locality.drawio)

笔者想请您把一条经验单独带走：复杂度相同，物理布局不同，性能可以差一个数量级。往后读到任何链表还是数组的讨论，局部性都是绕不开的隐藏变量，咱们讲容器选择、讲数据结构设计时还会反复回到它。

## 每个节点多背的指针

第三份代价最直白，落在内存上。节点要带纸条，纸条本身占地方，咱们量两个手写节点和两个标准容器，双向链表的节点叫 `DNode`，单链表的叫 `SNode`：

```text
sizes: int=4 ptr=8 DNode=24 SNode=16 std::list<int>=16 std::forward_list<int>=8
```

咱们拿 `DNode` 算算：它是双向链表的节点，数据加 `next`、`prev` 两个指针，4 字节的 `int`，配上 16 字节指针再加 4 字节对齐填充，一个节点 24 字节。装 4 字节数据，住 24 字节的房子，六倍开销。单链表的 `SNode` 少一个 `prev`，16 字节，也有四倍。`std::list` 节点同样是“一个值加两个指针”的身材，天生就得这么造。

好消息是比例随元素变大而摊薄。存 `int` 时指针占去节点的大半，您要是存 1 KB 的结构体，指针只占百分之一点五。所以链表内存开销大的说法要限定条件：小元素密集的场景才是重灾区，恰好这类场景又最吃上一节的缓存亏，两个短板经常一起出现。

输出里最后两个数也值得看一眼。`std::list<int>` 对象本身只有 16 字节，里面是一个指向头节点的指针和一个元素个数 <RefLink :id="2" preview="Microsoft STL Team, microsoft/STL 的 stl/inc/list" />，`next` 和 `prev` 住在堆上的节点里，苗条得很。`std::forward_list<int>` 更省，单指针 8 字节。不过单链表省得更狠，连 `size()` 都没提供：要数清自己有几个元素，只能全链走一遍 O(n)，标准索性不给接口 <RefLink :id="3" preview="cppreference, std::forward_list 页面" />。省到接口都跟着改，链表为结构付出的东西，咱们算是数到边了。

三份代价算完，咱们回头看链表最值钱的性质：节点从生到死住在同一个地址。没有下标、吃缓存、背指针，换来的是不搬家，指向节点的指针、引用、迭代器不会因为别的插删而失效。不搬家到底意味着什么，下一篇拿删除后的地址实验和 `splice` 给您看，见 [地址不变与 splice](05-stable-address-and-splice.md)。

连续存储那一侧的完整对照，本卷 [vector 深入：三指针、扩容与迭代器失效](../03-vector-deep-dive.md) 里有，您可以对着看。

<ReferenceCard title="参考文献">
  <ReferenceItem
    :id="1"
    author="cppreference.com"
    title="std::list"
    publisher="cppreference.com"
    chapter="没有 operator[] 的接口说明与复杂度承诺"
    url="https://en.cppreference.com/w/cpp/container/list"
  />
  <ReferenceItem
    :id="2"
    author="Microsoft STL Team"
    title="list 头文件的 _Myhead 与 _Mysize"
    publisher="microsoft/STL 仓库"
    :year="2026"
    chapter="_Myhead（指向头节点的指针）与 _Mysize（元素个数）两个成员，main 分支"
    url="https://github.com/microsoft/STL/blob/main/stl/inc/list"
  />
  <ReferenceItem
    :id="3"
    author="cppreference.com"
    title="std::forward_list"
    publisher="cppreference.com"
    chapter="单链表，以及没有 size() 的设计说明"
    url="https://en.cppreference.com/w/cpp/container/forward_list"
  />
</ReferenceCard>
