---
title: "怎么选：一张表收尾"
description: "数据结构 primer 第十六篇，也是收尾。把前面各篇各留下的交换并成一张八行的总表，从手里的活出发给一张选路图，再用十万个 int 对五种结构做四种活的实测（本机 g++ 16.2.1，各跑五遍取中位数），看哪些格子差出数量级、哪些格子谁都可以。标准库层面的复杂度速查与决策树在本卷容器选择指南里，本篇不重抄。"
chapter: 7
order: 16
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
  - "堆：数组里的完全二叉树"
  - "红黑树：五条性质"
related:
  - "容器选择指南：按操作、内存与失效规则挑对容器"
  - "哈希函数：把 key 算成下标"
cpp_standard: [11]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 怎么选：一张表收尾

[堆：数组里的完全二叉树](15-heap.md) 的结尾把问题留给了本篇：数组、链表、栈和队列、环形缓冲区、deque、哈希表、搜索树、红黑树、堆都见了面，各管各的事，挑哪一个要看您手里的查询长什么样。咱们本篇不添新面孔，做两件事收尾。一件是把前面各篇留下的交换并成一张八行的总表，另一件是拿一组实测，把每种活差几倍、差几个数量级摆在格子里。

## 八笔交换，并成一张表

十五篇读下来，每个结构都在它那一篇里留了一句拿什么换了什么。咱们把它们摘回一处，就成了下面的表。表里各件的复杂度数字，前面各篇引 cppreference 的时候都带过出处，本篇不再重抄，您顺着最后一列回去翻就行。

| 结构 | 拿什么换了什么 | 标准库里对应 | 讲过它的篇 |
|---|---|---|---|
| 动态数组 | 随机访问一步命中，缓存顺着走，换来的是中间插删要挪后半段，满了还得搬家 | `std::vector` | [动态数组：一块会搬家的内存](01-dynamic-array.md) |
| 链表 | 插删只改指针，节点从生到死住在同一个地址，代价是没有下标、吃缓存的亏、每个节点多背指针 | `std::list`、`std::forward_list` | [三份代价：没有下标、缓存、指针开销](04-linked-list-three-costs.md) |
| 栈与队列 | 收窄接口换来的稳，它们没有自己的内存布局，栈落在数组的尾巴上 | `std::stack`、`std::queue` | [栈与队列：收窄接口的数组](06-stack-and-queue.md) |
| 环形缓冲区 | 出队入队时元素一步不挪，代价是容量定死，装多少得提前知道 | 标准库没有直接对应件 | [环形缓冲区：绕一圈的数组](07-ring-buffer.md) |
| deque | 两头插删都是常数，能按下标取，还能随时长，代价是对象比 vector 大，中间插删仍是线性 | `std::deque` | [deque 的分块](08-deque-blocks.md) |
| 哈希表 | 把查找做到了平均常数，代价是它完全不记得插入的顺序，rehash 一来手里的迭代器全部作废 | `std::unordered_map`、`std::unordered_set` | [装填因子与 rehash](11-load-factor-and-rehash.md) |
| 搜索树 | 一层层问路换来的是顺序，查找对数，节点多背一个颜色位或高度 | `std::map`、`std::set` | [二叉搜索树：有序为什么要长在树上](12-binary-search-tree.md)、[旋转：把歪的树扶正](13-rotation-avl.md)、[红黑树：五条性质](14-red-black-tree.md) |
| 堆 | 只管最值，入堆出堆对数，整棵完全二叉树摁进数组里，连指针都省了 | `std::priority_queue` | [堆：数组里的完全二叉树](15-heap.md) |

栈与队列那一行要念仔细，它们是接口，底下踩的还是数组或者链表，[栈与队列：收窄接口的数组](06-stack-and-queue.md) 里立的就是这个判断。标准库层面的东西本篇不重复，本卷 [容器选择指南：按操作、内存与失效规则挑对容器](../01-container-selection-guide.md) 里有按操作的复杂度速查、迭代器失效速查和一棵选择决策树，叶子上是标准库容器。您到了挑容器那一步，去那里查。本篇管的是再往下一层，数据结构各自管什么、代价是什么。

## 从您手里的活问起

表是倒着用的，拿着它得反过来想。咱们建议您别对着八个结构逐个掂量，从活出发：手里的活是按下标取，是按值找，还是只要最值。活认对了，表上的格子会替您把答案圈出来。

两层图是接着用的。本篇的图把您带到数据结构，您再到本卷 [容器选择指南：按操作、内存与失效规则挑对容器](../01-container-selection-guide.md) 的决策树里挑出标准库容器，环形缓冲区没有对应件，标准库给不了您就手写一个，[环形缓冲区：绕一圈的数组](07-ring-buffer.md) 里有成形的写法。

![六种活各走一条路，叶子上是数据结构](./asset/16-how-to-choose/choose-by-job.drawio)

六条路各自通到哪，咱们挨着说。按下标取，动态数组。按顺序走一遍，也落回动态数组，缓存一路顺着走，散落在动态内存里的节点（这块内存也叫堆，和总表里那个堆结构不是一回事）走起来什么手感，[三份代价：没有下标、缓存、指针开销](04-linked-list-three-costs.md) 量过，节点地址不许变的活才轮到链表，[地址不变与 splice](05-stable-address-and-splice.md) 讲的就是它换来的好处。按值找，哈希表，[哈希函数：把 key 算成下标](09-hash-function.md) 是入口，找完还要按顺序走，那得换成搜索树。取最值，堆。一头进出，栈。两头进出，deque，容量定得下来就退到环形缓冲区。

您要是记不全六条路，记一个问法也够：手里的数据怎么进来，怎么被查，查完要不要保持次序。三个问答下来，路基本就走上了。

咱们拿几个场景把问法走一遍。您写个小工具读入未知行数的输入，数据进来后只按顺序处理一遍，动态数组就够，中间插删它根本不做。您写个词频统计，程序里只剩按值找和计数，哈希表接住，遍历出来的次序乱着也不碍事。您要是写的是内存里那块最忙的任务，得随时把最急的一个拿出来，堆在这等着。

## 数量级是测出来的

表和图给方向，数字得自己跑。咱们写了下面这个程序，十万个 int，值 0 到 99999，拿 `std::mt19937` 种子 42 洗乱后填进 vector、deque、list、map、unordered_map 五种结构，四种活各做十万次。`std::mt19937` 是标准库的伪随机数引擎，种子固定，每次给出的乱序一模一样，您重跑能对上。按下标取一活里 map 与 unordered_map 没有下标，头部插删一活里两家的对应操作也不存在，格子里记 n/a。每种活连跑五遍取中位数，本机 g++ 16.2.1，编译加 `-std=c++23 -O2`，输出逐字照贴。

写计时程序有个您也会碰上的对手，编译器。它看见求和的结果没人用，就把整个循环删掉，咱们头一回跑出来的表里一半格子是零。所以每次计时的返回值都收进一个校验值，跑完打印出来，围栏里那行校验值就是防优化的那一行。围栏头两行是程序自己核对，一行核填进去的数据对不对，一行核按值找是不是每个都找到，都对上了，后面的计时才算数。您改这个程序的时候留着它，数字才作数。

```terminal
$ g++ -std=c++23 -O2 code/examples/vol3/primer_16_choose.cpp -o /tmp/primer_16_choose
$ /tmp/primer_16_choose
数据自检：下标取和=4999950000，vector=4999950000，deque=4999950000，list=4999950000，map=4999950000，unordered_map=4999950000
命中自检：按值找 vector=100000，deque=100000，list=100000，map=100000，unordered_map=100000

计时循环校验值（不参与结果，只为防优化）：40000400000

结构              按下标取  顺序求和     按值找  头部插删
std::vector                 32.5          25.1      769307.6      472129.4
std::deque                  66.7          44.0     1106684.0         549.3
std::list              4035754.9          84.2     4080327.4        1834.2
std::map                     n/a        2428.7       18048.3           n/a
std::unordered_map           n/a         435.4         279.0           n/a
```

<OnlineCompilerDemo
  title="四种活对五种结构"
  source-path="code/examples/vol3/primer_16_choose.cpp"
  description="十万个 int 的四种活对五种结构，五遍取中位数。您在线跑一遍，绝对数字跟文中围栏不会一样，倍数关系看得出来。"
  allow-run
/>

按下标取那一列，咱们一眼就能看出 list 被甩开多远，数组与 deque 挤在同一个量级里，list 的格子差出去五个数量级上下。问路走 i 步就是 i 步，总路程随下标平均落在一半的地方，您在 [三份代价：没有下标、缓存、指针开销](04-linked-list-three-costs.md) 里见过它量出来的样子，实测矩阵又对了一遍。

按值找那一列最能看出分工。哈希表一格比线性扫的 vector 快出三个数量级开外，map 比哈希表慢约两个数量级，一路维持有序是它收着的税。两边的机制，您分别都读过，[装填因子与 rehash](11-load-factor-and-rehash.md) 讲哈希表的失效，[二叉搜索树：有序为什么要长在树上](12-binary-search-tree.md) 讲顺序长在哪。deque 与 vector 的线性扫同量级，deque 取值要读地图再进块，同一格里略沉一点，[deque 的分块](08-deque-blocks.md) 量过。

剩下两列教咱们认另一类格子。顺序求和里 vector、deque、list 挤在几倍以内，谁都可以，map 一格差出两个数量级，节点链遍历吃缓存的亏，[三份代价：没有下标、缓存、指针开销](04-linked-list-three-costs.md) 算过。头部插删里 deque 与 list 同量级，分出它们的是您要不要下标、要不要随时长，vector 一格差出约三个数量级，挪全体的问题 [动态数组：一块会搬家的内存](01-dynamic-array.md) 开篇就摆过，两家的取舍 [deque 的分块](08-deque-blocks.md) 和 [环形缓冲区：绕一圈的数组](07-ring-buffer.md) 各自摊过，咱们这里不替您挑。

两类格子的用法跟着分开。差出数量级的格子，是您选结构的理由，谁都可以的格子，您挑顺手的就行。

矩阵只量了四种活，活之外的项咱们不拿它代言。中间插一个、节点搬不搬家、内存开销背在谁身上，各篇都有各自的实验，您顺着总表最后一列回去翻。表收的是主干，枝叶在十五篇里。

## 来历另有一组篇

咱们把十五篇翻到头，每个结构现在长什么样、为什么快为什么慢都摊过了。它们是哪一年、被谁、为了什么麻烦想出来的，本系列后面另有文章讲来历，您从 [伸缩数组与摊还的来历](17-history-dynamic-array.md) 起头读就行。

## 参考资源

- [cppreference：std::vector](https://en.cppreference.com/w/cpp/container/vector) 与 [std::deque](https://en.cppreference.com/w/cpp/container/deque)：随机访问与两头插删的复杂度一栏
- [cppreference：std::list](https://en.cppreference.com/w/cpp/container/list) 与 [std::forward_list](https://en.cppreference.com/w/cpp/container/forward_list)：给定位置插删的复杂度一栏
- [cppreference：std::map](https://en.cppreference.com/w/cpp/container/map) 与 [std::unordered_map](https://en.cppreference.com/w/cpp/container/unordered_map)：查找复杂度对数与平均常数的一栏
- [cppreference：std::make_heap](https://en.cppreference.com/w/cpp/algorithm/make_heap)、[std::push_heap](https://en.cppreference.com/w/cpp/algorithm/push_heap)、[std::pop_heap](https://en.cppreference.com/w/cpp/algorithm/pop_heap)：堆三件的复杂度一栏
- 本篇在线示例：`code/examples/vol3/primer_16_choose.cpp`，实测矩阵一个程序跑完，输出逐字对应文中围栏
- 本系列上一篇 [堆：数组里的完全二叉树](15-heap.md)：堆的三件算法与 `std::priority_queue` 的出处在那里
