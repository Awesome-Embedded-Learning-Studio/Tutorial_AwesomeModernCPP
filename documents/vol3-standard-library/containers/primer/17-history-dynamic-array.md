---
title: "伸缩数组与摊还的来历"
description: "上一组篇目把每个结构现在的样子摊开了，这一组回头讲来历：程序要一张运行时才知道多大、还得接着长的表，ALGOL 68 用 flexible 名字在语言层开了口子，C 的 realloc 把长大交给分配器，Stepanov 的 HP STL 拿了 2 倍，MSVC 挑了 1.5 倍，folly 的文档给了黄金比的论证，Tarjan 1985 年把摊还这个词定进计算复杂度。全部陈述来自逐条核过的文献出处，配一个对比两种因子总搬运量的最小复现。"
chapter: 7
order: 17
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
related:
  - "哈希函数：把 key 算成下标"
  - "装填因子与 rehash"
cpp_standard: [11]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 伸缩数组与摊还的来历

[怎么选：一张表收尾](16-how-to-choose.md)把十五篇机制翻到了头，来历是另一条线，咱们从这篇起头。开篇的[动态数组：一块会搬家的内存](01-dynamic-array.md)教过咱们，表装满了就换一块更大的，容量翻倍，`push_back` 因此敢承诺摊还常数。这篇回头把问题一个一个问过去：数组能边跑边长，是谁开的头，摊还这个词是谁定的，为什么有的库翻倍、有的库只乘 1.5。

## 表要多大，运行时才知道

把麻烦放回几十年前的机器上看。内存总共几千字，您写一个查表程序，表里要装多少条数据，编译期没有答案，数据要等用户敲、等纸带读进来才出现。定小了表溢出，程序直接废，定大了机器装不下。当时的人手里缺一个基本能力，让一块存数据的内存在程序跑着的时候自己变大。

咱们今天对这件事已经太习惯了，`std::vector` 一个 `push_back` 完事。它背后叠了三层答案，语言一层、机制一层、标准库一层，摊还的价钱则要等理论跟上。

## ALGOL 68 在语言层开了口子

语言层给出答案的是 ALGOL 68。它的修订报告 1976 年出版，里面给一类名字留了专门的叫法，叫 flexible <RefLink :id="1" preview="ALGOL 68 修订报告，第 2.1.3.3.f 条" />。咱们把第 2.1.3.3.f 条的意思译过来：一个模式为 'MODE 的多元值'（multiple value），可以用一个 flexible 名字指称，flexible 名字必须允许把界不同的数组值赋给它，而 fixed 名字可以依赖界在该名字的生命期内保持不变。报告还补了句清醒话，弹性（flexibility）是名字的属性，底下的多元值在两种情况下是同一个值。您把条文多看一眼，数组多长由运行时决定，ALGOL 68 把这个能力安在名字上，写的是语义，没管底下内存怎么挪，挪是下一层的事。

## realloc 把长大交给分配器

机制层的答案在 C 里。UNIX 第七版手册的 malloc(III) 一页（1979）写着 realloc 的语义 <RefLink :id="2" preview="UNIX V7 手册 malloc(III)，realloc 条目" />，咱们把原文译过来：“Realloc 把 ptr 指向的块的大小改成 size 字节，返回指向（可能搬动了的位置）的块的指针。”改大小，原地址不作数，可能搬动这几个字就是全部代价所在，元素要一个个挪到新块里。C 程序员拿 realloc 加一个计数变量，就能自己搓出一张会长的表，`std::vector` 内部干的还是同一件事，只是把计数和搬家包进了类里，[动态数组：一块会搬家的内存](01-dynamic-array.md)里那个三指针雏形就是它。

## Stepanov 的第一版 STL 用了 2 倍

标准库这一层的答案出自 Alexander Stepanov，他是标准模板库（STL，后来进了 C++ 标准库的那套）的主要设计者，咱们从 folly 库给自家 FBVector 写的文档里找到交代，文档开口讲内存处理时就说： <RefLink :id="3" preview="folly 文档 FBVector.md，Memory Handling 一节" />：“Stepanov 最初的 HP 实现用了 2 的增长因子，也就是说，每次 `push_back` 发现没地方了，就把当前容量翻倍。”HP 实现指他当时在惠普实验室做的那一版 STL，2 倍这个决定就是从那里传出来的。

2 倍这个数跟着 STL 进了各家实现。咱们本机的 libstdc++（g++ 16.2.1 的头文件，笔者直接读了 `/usr/include/c++/16/bits/stl_vector.h` 与 `bits/vector.tcc`）里没有一句写着翻倍的注释，倍数藏在公式里 <RefLink :id="6" preview="libstdc++ 头文件 stl_vector.h 的 _M_check_len，本机 g++ 16.2.1" />：新容量等于 `size() + std::max(size(), n)`。单元素追加时 n 是 1，括号里取出的就是 size 本身，两项相加恰好是旧容量的两倍。要一次塞进很多个时，公式改取 size 加 n，需求说了算。

## MSVC 挑了 1.5 倍，folly 给出了黄金比的论证

另一家没有跟。MSVC 是微软的 Visual C++，它的标准库实现就是 microsoft/STL 那个仓库，仓库里 vector 头文件的扩容公式是 `_Oldcapacity + _Oldcapacity / 2`，旧容量加旧容量的一半 <RefLink :id="7" preview="microsoft/STL 仓库 stl/inc/vector 的 _Calculate_growth" />。接着咱们看 folly 文档给出的算术：倍增时每块新申请都比之前所有旧块加起来还大，vector 只能朝内存前方一路爬，放掉的块永远用不上。增长因子只要小于黄金比 φ（约 1.618），攒下来的空闲块迟早装得下一次新请求，旧块就能被分配器重新发出去。文档按这个式子数了日子，因子取 1.5 时第五次扩容头一回复用成功，1.45 在第四次，1.3 在第三次。

笔者想提醒一句别把话说满。文档自己注明，这里的论证假设放掉的块相邻且能合并，真实的分配器各有各的脾气。folly 自家的 fbvector 也没全程用 1.5，4096 字节以下照旧翻倍，1.5 只用到 128 KiB，再往上又回到翻倍。倍数是权衡出来的参数，搬家次数与内存复用在两头拽着，本卷[vector 深入：三指针、扩容与迭代器失效](../03-vector-deep-dive.md)里有一段对照推导，两条路各自的价钱都算给您看了。

## CPython 选了小幅超配

倍数之外还有第三条路。CPython 给 list 写的扩容代码旁边留着一段注释，理由写得明明白白 <RefLink :id="5" preview="CPython 仓库 Objects/listobject.c，list_resize 的注释与公式" />，笔者把它译过来：“超配的量与列表大小成比例，给后续增长留出余地。超配得很温和，但就是这点余量，让一长串 append 在系统 realloc 不争气的情况下，仍然保持线性的摊还时间。增长序列是 0, 4, 8, 16, 24, 32, 40, 52, 64, 76, ...”公式是新大小加它的八分之一再加 6，向上取整到 4 的倍数。Python 的列表不翻倍，每次只多要约百分之十二点五加几个格子，靠频繁的小幅超配把摊还时间压住。注释里那个 amortized 一词，正好把话头递给下一段。

## 摊还这个词是 1985 年定下来的

咱们前面每篇都在用摊还，这个词有正式的出处。Robert Endre Tarjan 1985 年在 SIAM Journal on Algebraic and Discrete Methods 上发表了 Amortized Computational Complexity，正文开头交代了词的来历 <RefLink :id="4" preview="Tarjan, Amortized Computational Complexity, 1985，第 306 页第 1 节" />：“Webster 词典把 amortize 定义为分期把钱存起来，逐步偿清一笔债款。我们把这个词搬进计算复杂度，意思是随时间平均，说得更准一点，把一串操作里各操作的时间平均到整串上。”

他给的理由也照录：数据结构的很多用法执行的是一整串操作而非单个操作，关心的是整串总耗时，逐项取最坏情况相加，往往悲观得没边。翻倍数组正是这个观察的标本，绝大多数追加便宜，容量边界上偶尔贵一次，贵的那次平摊回去，每次仍是常数。推导本身[动态数组：一块会搬家的内存](01-dynamic-array.md)做过一遍，咱们这里只认领词的出处。后来哈希表的[装填因子与 rehash](11-load-factor-and-rehash.md)，量 rehash 的价钱时用的也是这套算法。

## 把两种因子放到手上称一称

来历讲完，咱们跑一个最小的复现，程序在 `code/examples/vol3/primer_17_hist_growth.cpp`。它做两件事，连追加 16 个数打印本机 libstdc++ 的真实容量序列，再数一数十万次追加在 2 倍与 1.5 倍两种因子下各搬多少个元素：

```terminal
$ g++ -std=c++23 -O2 primer_17_hist_growth.cpp -o primer17
$ ./primer17
libstdc++ capacity sequence: 1 2 4 8 16
n = 100000
factor 2.0 : moved = 131071
factor 1.5 : moved = 276521
```

咱们把围栏读一遍：容量序列一比一复现了公式，1 起步然后每次翻倍。总搬运量的两行是 1.5 倍要付的价，十万元素它多搬了一倍出头，换来的是 folly 文档说的第五次扩容起的块复用。两边的数目都在明处，实现者按自家分配器的脾气挑。

## 谁最早，咱们没查到

线索摆到这儿，有一处空档笔者照实交代。ALGOL 68 的 flexible 名字和 C 的 realloc 都能让数组边跑边长，两份原文笔者都读了，谁出现在前头、更早的表处理语言里有没有同类机制，手头的证据撑不起判断，这里不下断言，您读到别人一口咬定的版本时可以多问一句出处。

回看整条线，三层答案各就各位：语言给语义，分配器给机制，标准库挑倍数，Tarjan 给了量价钱的词。数组解决的是按位置存取，有的活要的却是顺着找下一个，链表为这件事而生，它的来历能追到 1955 年，咱们到[链表：1955 到 1956 年的表处理](18-history-linked-list.md)里接着讲。

<ReferenceCard title="参考文献">
  <ReferenceItem
    :id="1"
    author="IFIP WG 2.1"
    title="Revised Report on the Algorithmic Language ALGOL 68"
    publisher="IFIP"
    :year="1976"
    chapter="第 2.1.3.3.f 条，flexible 名字的定义（Kloke 转写 HTML 勘正版）"
    url="https://algol68genie.nl/en/blog/revised-report-algol-68-html/"
  />
  <ReferenceItem
    :id="2"
    author="UNIX Seventh Edition Manual"
    title="malloc(III): main memory allocator"
    publisher="Bell Laboratories"
    :year="1979"
    chapter="realloc 的语义，DESCRIPTION 一节"
    url="https://www.tuhs.org/cgi-bin/utree.pl?file=V7/usr/man/man3/malloc.3"
  />
  <ReferenceItem
    :id="3"
    author="Facebook, Inc."
    title="FBVector.md, Memory Handling"
    publisher="facebook/folly 仓库文档"
    :year="2026"
    chapter="Stepanov HP 实现的 2 倍与黄金比以下的内存复用论证"
    url="https://github.com/facebook/folly/blob/main/folly/docs/FBVector.md"
  />
  <ReferenceItem
    :id="4"
    author="Robert Endre Tarjan"
    title="Amortized Computational Complexity"
    publisher="SIAM Journal on Algebraic and Discrete Methods"
    :year="1985"
    chapter="6(2):306–318，第 306 页第 1 节（Duke 课程页镜像的论文原件）"
    url="http://www.cs.duke.edu/courses/fall11/cps234/reading/Tarjan85_AmortizedComplexity.pdf"
  />
  <ReferenceItem
    :id="5"
    author="Python Software Foundation"
    title="listobject.c 中的扩容注释与公式"
    publisher="python/cpython 仓库"
    :year="2026"
    chapter="list_resize 慢路径，超配比例与增长序列"
    url="https://github.com/python/cpython/blob/main/Objects/listobject.c"
  />
  <ReferenceItem
    :id="6"
    author="GNU libstdc++"
    title="stl_vector.h 与 vector.tcc"
    publisher="GNU GCC"
    :year="2026"
    chapter="_M_check_len 的容量公式，本机 g++ 16.2.1 头文件逐字核对"
    url="https://github.com/gcc-mirror/gcc/blob/master/libstdc++-v3/include/bits/stl_vector.h"
  />
  <ReferenceItem
    :id="7"
    author="Microsoft STL Team"
    title="vector 头文件的 _Calculate_growth"
    publisher="microsoft/STL 仓库"
    :year="2026"
    chapter="1.5 倍增长公式，main 分支"
    url="https://github.com/microsoft/STL/blob/main/stl/inc/vector"
  />
</ReferenceCard>

这篇的七条出处里，ALGOL 68 条文、realloc 手册页、Tarjan 论文、folly 文档、CPython 注释、libstdc++ 头文件与 MSVC 头文件，笔者读的都是逐字原文，没有转手。悬案的部分（谁最早）按没核到处理，正文里明写了。
