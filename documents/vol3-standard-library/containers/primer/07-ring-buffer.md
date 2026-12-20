---
title: "环形缓冲区：绕一圈的数组"
description: "数组当队列，出队要全体左移，把首尾接成环、让 head 与 tail 两个下标绕着走，元素就一步都不用挪。容量 8 的输出让 9 绕回开头、10 因满被拒收，10 万次入队出队计时对比 vector、std::queue 与手写环形缓冲区，五遍取中位数。读完带走下标怎么绕、空满歧义的两种常见解法去向，以及容量定死换来的是什么。"
chapter: 7
order: 7
tags:
  - host
  - cpp-modern
  - 容器
  - 基础
  - 入门
  - beginner
  - 循环缓冲区
difficulty: beginner
platform: host
reading_time_minutes: 8
prerequisites:
  - "栈与队列：收窄接口的数组"
  - "动态数组：一块会搬家的内存"
related:
  - "deque 的分块"
  - "mini STL 实战(四):RingBuffer,最短的环形入门"
cpp_standard: [11]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 环形缓冲区：绕一圈的数组

上一篇 [栈与队列：收窄接口的数组](06-stack-and-queue.md) 收尾时留了个麻烦。咱们手里是一块普通数组，队列偏偏要两头开口，尾部进、头部出，出一次队就把剩下的全体元素往左挪一格。装十个元素的数组出队一次挪九个，出队次次是 O(n)，问题出在出队之后，后面的元素得顶上来把开头填满。

等一下，真的需要填满吗。咱们换个问法：出队以后开头空出来就空着，读的位置自己往前挪一步，写的位置该怎么走还怎么走，行不行。行。只差最后一步没补上，写的位置走到数组末尾的时候，掉头回到开头。首尾一接，数组在概念上就成了一个环，出队的搬家费从根上免掉了，它有名字，叫环形缓冲区。

## 下标怎么绕：逻辑序号对容量取模

环里的地址运算一行就装得下。逻辑上排在第 i 个的位置，物理下标是 `i % N`（N 是容量），您看两个下标各走各的就够了：

```cpp
buf[tail] = v;            // 入队：写在 tail
tail = (tail + 1) % N;    // 写完 tail 前移，走到 N 就绕回 0
v = buf[head];            // 出队：从 head 读
head = (head + 1) % N;    // 读完 head 前移
```

您留意 `%` 号干的活：它替咱们把线性数组的末端折回开头，容量是 8 的时候，下标 7 再往前一步就回到 0，逻辑序号 8 对 8 取模恰好得 0。数组从建起到销毁还是同一块内存，动的从头到尾只有 head 和 tail 两个整数。

## 亲眼看着它绕一圈

光看公式不够踏实，咱们跑一遍。容量定成 8，空满的区分用牺牲一格的办法，完整程序在 `code/examples/vol3/primer_07_ring_demo.cpp`，下面只列核心几行：

```cpp
constexpr int N = 8;
int buf[N];
int head = 0, tail = 0;

bool full() { return (tail + 1) % N == head; }
bool push(int v) { if (full()) return false; buf[tail] = v; tail = (tail + 1) % N; return true; }
void pop() { head = (head + 1) % N; }
```

咱们让程序入队 1 到 6，出队两次，再入队 7 到 10。入队的每一步各打一行，两次出队并成一个现场，空格子打一个点：

```terminal
$ g++ -std=c++23 -O2 primer_07_ring_demo.cpp -o ring_demo && ./ring_demo
push  1            head=0 tail=1  [ 1 . . . . . . . ]
push  2            head=0 tail=2  [ 1 2 . . . . . . ]
push  3            head=0 tail=3  [ 1 2 3 . . . . . ]
push  4            head=0 tail=4  [ 1 2 3 4 . . . . ]
push  5            head=0 tail=5  [ 1 2 3 4 5 . . . ]
push  6            head=0 tail=6  [ 1 2 3 4 5 6 . . ]
pop x2
after pop head=2 tail=6  [ . . 3 4 5 6 . . ]
push  7            head=2 tail=7  [ . . 3 4 5 6 7 . ]
push  8            head=2 tail=0  [ . . 3 4 5 6 7 8 ]
push  9            head=2 tail=1  [ 9 . 3 4 5 6 7 8 ]
push 10            head=2 tail=1  [ 9 . 3 4 5 6 7 8 ]
```

逐行念给您听。入队 1 到 6，tail 从 0 走到 6，元素全住在右半边。出队两次以后 head 走到 2，1 和 2 的旧值留在原地没擦，打印里成了点。push 8 的时候 tail 从 7 前移，对 8 取模绕回了 0，于是 9 写进了下标 0，整个数组绕起来了。到了 push 10，`(tail + 1) % N` 算出来正好等于 head，`full()` 判定满，10 被拒收，数组最后一行纹丝没动。

图上画的是 push 8 之后的现场，咱们把 head 和 tail 各画各的，箭头标出下一次出队和入队落在哪：

![环形缓冲区绕圈现场：head 指向出队位置，tail 指向入队位置](./asset/07-ring-buffer/ring-loop.drawio)

<StructureTrace kind="ring" />

## head 和 tail 重合：空还是满

麻烦跟着来了。head 等于 tail 时数组是空的，可 tail 绕一整圈追上 head 时数组又是满的，空和满在两个整数上长得一模一样，光看 head 和 tail 咱们分不出来。常见的路有两条。一条是牺牲一个格子不用，让 tail 永远追不上 head，能装 N 减 1 个，代价是浪费一格，本篇实验用的就是它，push 10 被拒收就是它生效的现场。另一条是另存一个计数器，记下当前装了几个，一格不浪费，代价是进出都要多维护一个整数。

## 容量定死，标准库里也没有它

环形缓冲区不扩容，代价得摊开说。您装多少得提前知道，容量 8 就是 8，装满以后的写入要么拒收，要么按策略覆盖最旧的元素。Boost 库里的环形缓冲区实现叫 Boost.CircularBuffer，它的文档 <RefLink :id="2" preview="Boost, Boost.CircularBuffer 文档, 2013" /> 写明满了以后的选择是覆盖。想要两头都快还能随时长的容器，得换标准库的 `std::deque`，cppreference 的 deque 页 <RefLink :id="1" preview="cppreference, std::deque 页面" /> 在复杂度列表里写明两端插入删除都是常数 O(1)，上一篇点过，本篇只回指。

还有一个事实：标准库的容器列表里没有环形缓冲区。cppreference 的容器库页面 <RefLink :id="3" preview="cppreference, Containers library 页面" /> 把序列容器、关联容器、无序关联容器、容器适配器、视图五类列得清清楚楚，五类里都没有它的名字。工业界的环形缓冲区活在库里和内核里，Boost.CircularBuffer 是 Boost 里的定长序列容器，支持随机访问迭代器，两端插删常数时间，满了覆盖旧元素 <RefLink :id="2" preview="Boost, Boost.CircularBuffer 文档, 2013" />。Linux 内核有一套 kfifo 接口。咱们翻内核 API 文档，kfifo interface 小节里，入队出队、判空判满的接口，一个个都列得清清楚楚 <RefLink :id="4" preview="Linux 内核文档, kfifo interface" />。

## 计时：三种队列做同一件活

复杂度讲完了，咱们把三个选手拉到同一个 workload 上实测：入队 N 个再出队 N 个，N 取十万。头一个选手拿 `std::vector` 当队列，入队 `push_back`，出队 `erase(begin())`。再换 `std::queue<int>` 上场，默认底层 `deque`。压轴的是上面绕圈演示里那个手写环形缓冲区，物理容量开到 N 加 1，装得下 N 个。vector 和环形缓冲区都提前留好容量，免得扩容搅局，各跑五遍取中位数（完整程序在 `code/examples/vol3/primer_07_ring_bench.cpp`）：

```terminal
$ g++ -std=c++23 -O2 primer_07_ring_bench.cpp -o ring_bench && ./ring_bench
enqueue N + dequeue N, N = 100000, 5 runs each (microseconds):
vector erase(begin()): runs = 108701 110320 114746 119098 127165, median = 114746
std::queue<int>      : runs = 72 85 113 144 219, median = 113
ring buffer          : runs = 334 336 344 397 578, median = 344
```

五遍的趋势方向一致，咱们只讲倍数。vector 每次出队把剩余全体左移，十万入队加十万出队要搬大约五十亿个整数，比 `std::queue` 慢了三个数量级，比环形缓冲区慢两个数量级以上。`std::queue` 和手写环形缓冲区在同一个量级，都做到了元素一步不挪。咱们没有往下拆原因，一个看得见的来源是手写版每一步都做一次除法取模，`deque` 两头的操作是打磨过的常数。

## 留给下一篇

新的问题跟着冒出来。环形缓冲区容量定死，可您要是想两头插删都常数、还能随机访问、又能随时长，就得换结构。`std::queue` 默认架在 `std::deque` 上，deque 怎么用一块块定长的数组拼出两头开口还能长的队列，下一篇 [deque 的分块](08-deque-blocks.md) 摊开讲。

<ReferenceCard title="参考文献">
  <ReferenceItem
    :id="1"
    author="cppreference.com"
    title="std::deque"
    publisher="cppreference.com"
    chapter="复杂度列表写明两端插入与删除为常数 O(1)"
    url="https://en.cppreference.com/w/cpp/container/deque"
  />
  <ReferenceItem
    :id="2"
    author="Boost"
    title="Boost.CircularBuffer"
    publisher="boost.org"
    :year="2013"
    chapter="定长序列容器，容量耗尽后新写入覆盖最旧的元素，两端插删常数时间，页面版权年份 2003 到 2013"
    url="https://www.boost.org/doc/libs/latest/doc/html/circular_buffer.html"
  />
  <ReferenceItem
    :id="3"
    author="cppreference.com"
    title="Containers library"
    publisher="cppreference.com"
    chapter="序列、关联、无序关联、适配器、视图五类容器的完整列表里没有环形缓冲区"
    url="https://en.cppreference.com/w/cpp/container"
  />
  <ReferenceItem
    :id="4"
    author="Linux 内核文档"
    title="kfifo interface, The Linux Kernel API"
    publisher="docs.kernel.org"
    chapter="内核 FIFO 接口一节，入队出队、判空判满的接口清单，页面版本 6.8.0"
    url="https://docs.kernel.org/6.8/core-api/kernel-api.html"
  />
</ReferenceCard>
