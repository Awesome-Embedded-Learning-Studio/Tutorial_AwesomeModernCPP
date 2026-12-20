---
title: "建堆为什么是线性的，为什么还吃缓存"
description: "数据结构 primer 第二十九篇。从最后一个非叶子往前逐个下沉，高度为 h 的节点至多 n/2^(h+1) 个，每个下沉最多 h 步，求和收敛到 O(n)。模拟程序在 N 从一千到一千万时量出比较次数稳定在 1.88N，log₂N 从 10 涨到 23 也没把比例拉上去。后半篇看堆的完整二叉树布局怎样让父亲与孩子共处一条缓存行，为什么前面几层基本不花内存带宽。"
chapter: 7
order: 29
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
  - "堆：数组里的完全二叉树"
  - "缓存行、预取与局部性"
related:
  - "怎么选：一张表收尾"
  - "堆：Williams 与 Floyd 的 1964"
cpp_standard: [11]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 建堆为什么是线性的，为什么还吃缓存

[堆：数组里的完全二叉树](15-heap.md)量过 `std::make_heap` 与逐个 `push_heap` 的差距，升序输入下前者比后者少十倍，降序输入下反过来。那一篇只说了一句 `make_heap` 线性，没有把线性怎么来的讲开。逐个插入要 O(n log n) 很容易理解，每次上浮最多爬树高，插 n 回自然乘个 log n。建堆从最后往前走一圈，节点数看着一样多，代价却降到了 O(n)。咱们把求和写出来，再用程序在几个数量级上对一遍。

## 从最后一个非叶子往下沉

咱们看数字数组，它已经是完全二叉树的形状，下标 i 的左孩子是 2i+1，右孩子是 2i+2。下标从 n/2 往后的节点都没有孩子，自然是合法的堆。建堆只管前面那一半，从 n/2−1 号节点开始往 0 走，每个节点做一次下沉，把它压到不违反父亲不小于孩子的约束为止。这么走一遍，咱们手里的数组就是一个合法的最大堆。

咱们要问为什么这比逐个插入省，得数每个节点做了多少活。高度为 h 的节点，下沉最多走 h 步。完全二叉树里高度为 h 的节点至多 n/2^(h+1) 个，把它乘起来再对 h 求和：

```text
总步数 <= sum(h = 0..log n) h * n / 2^(h+1)
        = n/2 * sum(h = 0..log n) h / 2^h
        <= n/2 * 2
        = n
```

咱们看求和怎么收敛。h/2^h 在 h 大时掉得飞快，h=0 是 0，h=1 是 0.5，h=2 是 0.5，h=3 是 0.375，往后越加越小，无穷多项的总和正好是 2。上限里藏着一个常数 2，每个节点下沉一步又可能比较两次，常数会再乘个几。量级上这是 n 的一次方，不是 n 乘 log n。分层看更直观，最底层占了一半节点，它们高度为零，一动不动，倒数第二层占四分之一，最多下一层，加起来的力气大多花在少数上层节点身上。

<StructureTrace kind="heapify" />

## 一千万个元素也只多花常数倍

咱们把这段推导放到程序里对照。程序用固定的随机数种子生成乱序数组，对 n 从一千到一千万各跑一次，数下沉过程中比较的次数：

```terminal
$ g++ -std=c++23 -O2 code/examples/vol3/primer_29_heapify_linear.cpp -o /tmp/primer_29_heapify_linear && /tmp/primer_29_heapify_linear
N=    1000 比较       1876 次，比较/N = 1.88，log2(N)=10.0
N=   10000 比较      18886 次，比较/N = 1.89，log2(N)=13.3
N=  100000 比较     188261 次，比较/N = 1.88，log2(N)=16.6
N= 1000000 比较    1880911 次，比较/N = 1.88，log2(N)=19.9
N=10000000 比较   18813839 次，比较/N = 1.88，log2(N)=23.3
```

咱们逐行念。n 从一千涨到一千万，涨了一万倍，比较次数除以 n 的比例停在 1.88 左右，几乎没有动。右边的 log₂n 从 10.0 涨到 23.3，如果建堆是 n log n 的，比例该跟着它翻一倍多。实测没翻，线性这件事在程序里站住了。1.88 倍的常数比理论上的 2 还低，原因是高度为零的那半层根本不进循环，理论上限里把每一步的比较次数也往宽里算了。

cppreference 的 `std::make_heap` 页面 <RefLink :id="1" preview="cppreference, std::make_heap 页面" /> 把复杂度写成 “At most 3N comparisons using operator<”，N 是区间长度。标准里给的是最坏上限，咱们手写版本量出来更低，量级一致。两篇 1964 年的原始论文里，Floyd 的 Treesort 3 <RefLink :id="2" preview="Floyd, 1964, CACM 7(12):701" /> 给出的建堆代码就是自底向上的下沉写法，来历在[堆：Williams 与 Floyd 的 1964](23-history-heap.md)里，这里不重复。

## 堆吃缓存的地方

标题后半句提到的缓存红利来自数组布局。咱们看堆把完全二叉树按层序摁进数组，下标为 i 的节点，两个孩子就在 2i+1 与 2i+2，两个数挨着。一次下沉要拿三个值比较，父亲、左孩子、右孩子，三个下标隔着一层，常常落在同一条缓存行里，或者隔着不远的几条。CPU 把一行取回来，下一次比较要的字节已经在手边。

咱们再看指针树，它占不到这个便宜。节点在堆上各自分配，左右孩子各存一个指针，读完一个节点再去追两个地址，每一步都可能跳到新的缓存行。堆的下沉路径每往下一层，下标大约翻两倍，层与层之间的距离在数组前半段很小，前面几层的节点基本全留在缓存里。真正要碰内存的是最底下几层，那里节点多、单个节点高度低，很多节点只下沉一两步就停，读的字节也不多。

咱们合起来看，建堆的 O(n) 来自节点高度的分布，大部分节点靠近叶子、做极少的调整，靠下的层又多又便宜。数组布局把这些调整集中到相邻的地址上，每一层要看的父亲与孩子挤在一起，缓存行取回来能供多次访问。要是换成一棵指针树，同样的自底向上修复要追指针，节点分布四处，便宜的层也会被内存延迟拖住。讲选型的 [怎么选：一张表收尾](16-how-to-choose.md) 里的实测矩阵有一行就是这里量的东西，您可以对照着读。

## 下一篇接什么

堆把数据全装进内存，节点小，一页能放下整棵树的好几层，磁盘上的索引面对的是另一种代价。一块磁盘一次随机读要几毫秒，内存一次读只要几十纳秒，索引得按页组织，一个节点装满一页，向外多分孩子、向内少走几层。下一篇 [B 树与磁盘](30-b-tree-and-disk.md)，咱们算页大小、key 大小与指针大小怎样决定一棵 B 树的高度，再看看十亿个 key 要读几次盘。

<OnlineCompilerDemo
  title="建堆比较次数随规模的实测"
  source-path="code/examples/vol3/primer_29_heapify_linear.cpp"
  description="对 N 从一千到一千万生成乱序数组，按自底向下沉建最大堆，数比较次数并打印比较次数与 N 的比值。"
  allow-run
/>

<ReferenceCard title="参考文献">
  <ReferenceItem
    :id="1"
    author="cppreference.com"
    title="std::make_heap"
    publisher="cppreference.com"
    chapter="复杂度上限 “At most 3N comparisons using operator<”"
    url="https://en.cppreference.com/w/cpp/algorithm/make_heap"
  />
  <ReferenceItem
    :id="2"
    author="Robert W. Floyd"
    title="Algorithm 245: Treesort 3"
    publisher="Communications of the ACM"
    :year="1964"
    chapter="7(12):701，1964 年 12 月"
    url="https://doi.org/10.1145/355588.365103"
  />
</ReferenceCard>
