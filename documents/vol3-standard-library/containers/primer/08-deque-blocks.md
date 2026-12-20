---
title: "deque 的分块"
description: "数据结构 primer 第八篇。前两篇留下的三样要求（两头常数、随机访问、随时能长）由 std::deque 一次满足：元素切成一串定长小块，另用一个小数组按顺序记每块首地址。libstdc++ 头文件的 _GLIBCXX_DEQUE_BUF_SIZE 定义为 512，int 每块放 128 个，d[0] 到 d[127] 连续、d[128] 换块。头尾各 push 十万次后元素地址一个没变，vector 对照组旧地址全换。十万次洗乱下标的随机访问 deque 仍在几十微秒、约为 vector 的两倍，慢在每次取值要相依地访存两次，读地图再进块。"
chapter: 7
order: 8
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
  - "环形缓冲区：绕一圈的数组"
  - "栈与队列：收窄接口的数组"
related:
  - "deque、list 与 forward_list：vector 之外的三个选择"
  - "哈希函数：把 key 算成下标"
cpp_standard: [11]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# deque 的分块

上一篇结尾咱们留过一个麻烦：环形缓冲区把两头插删做到了常数时间，代价是容量定死，装多少得提前知道。您要是想把三样要求凑齐，两头都快、能按下标直接取、还能随时往大了长，`std::deque` 就是标准库给出的答案。它凭什么三样全占，咱们本篇把它的内存摊开看。

## 结构：一张地图，加一串定长的小块

咱们把标准的规定和实现的自由选择分清楚：标准没规定 deque 内部怎么存，它只规定了复杂度。cppreference 的 `std::deque` 页 <RefLink :id="1" preview="cppreference, std::deque 页面" /> 写明，随机访问是常数 O(1)，两端插删是常数 O(1)，中间插删是线性 O(n)。同一页还有一句描述：典型实现用一串各自分配的定长数组。所以下面咱们讲的分块，准确说是某一家实现的样子。

咱们用的是 libstdc++，GCC 那边的标准库，翻开 `bits/stl_deque.h`，头文件里写着：

```cpp
#ifndef _GLIBCXX_DEQUE_BUF_SIZE
#define _GLIBCXX_DEQUE_BUF_SIZE 512
#endif

_GLIBCXX_CONSTEXPR inline size_t
__deque_buf_size(size_t __size)
{ return (__size < _GLIBCXX_DEQUE_BUF_SIZE
	  ? size_t(_GLIBCXX_DEQUE_BUF_SIZE / __size) : size_t(1)); }
```

读出来就是：元素小于 512 字节时，每块放 `512 / sizeof(T)` 个，否则一块就放 1 个。`int` 是 4 字节，每块 128 个。数据不放在一整条连续内存里，切成许多段 128 个 `int` 的小数组，另外拿一个小数组按顺序记每一块的首地址，咱们下面管它叫地图。

咱们在 `std::deque<int>` 里放 300 个元素，每隔 16 个下标打一行地址，末尾补上 d[127] 与 d[128] 两行，顺带把后面两个实验也一并跑了。整个程序一次运行做完三件事（完整程序在 `code/examples/vol3/primer_08_deque_blocks.cpp`），输出从上到下对应三个小节：

```terminal
$ g++ -std=c++23 -O2 primer_08_deque_blocks.cpp -o deque_blocks && ./deque_blocks 16
== experiment 1: block layout of std::deque<int> ==
element addresses, stride 16, plus d[127] and d[128]:
d[0] = 0x56cb84d87080
d[16] = 0x56cb84d870c0
d[32] = 0x56cb84d87100
d[48] = 0x56cb84d87140
d[64] = 0x56cb84d87180
d[80] = 0x56cb84d871c0
d[96] = 0x56cb84d87200
d[112] = 0x56cb84d87240
d[128] = 0x56cb84d87290
d[127] = 0x56cb84d8727c
d[128] = 0x56cb84d87290
sizeof(std::deque<int>) = 80
sizeof(std::vector<int>) = 24
```

咱们带您数一遍。从 d[0] 到 d[112]，相邻两行地址差固定 64 字节，16 个 `int`，一路连着数下去，d[127] 正好是 d[0] 加 508 字节，还在同一块里。轮到 d[128]，假如内存还连着，地址应该是 d[127] 再加 4 字节，实际却多跳了一段：128 号元素住进了另一块新分配的内存。每块 128 个、块与块之间地址断开，和咱们从头文件算出来的公式对上了。顺带看末尾两行，deque 对象本身 80 字节，vector 是 24 字节，多出来的就是地图和记着头尾位置的两个指针。

![地图记每块首地址，块内连续，块间断开，头尾各占一头](./asset/08-deque-blocks/deque-blocks.drawio)

## 两头为什么快

想通分块，两头的秘密在咱们眼里自己就露出来了。尾部追加时，最后一块没满就写一格，满了就新要一块，把新地址记到地图末尾。头部对称，往地图开头记。已有的元素一个都不搬，搬家的是地图，偶尔地图自己也要挪到更大的位置，元素照样不动。

各家的块大小差别不小，咱们再看两家。微软 MSVC STL 的 `stl/inc/deque` 现在用 `_Block_size` 定义：元素不超过 1 字节每块 16 个，不超过 2 字节 8 个，不超过 4 字节 4 个，不超过 8 字节 2 个，再大就 1 个，`int` 每块 4 个 <RefLink :id="2" preview="Microsoft STL Team, microsoft/STL 的 stl/inc/deque" />。LLVM 和 Clang 那边的 libc++ 默认配置下在 `include/deque` 里写 `__deque_block_size`：元素小于 256 字节时每块放 `4096 / sizeof(T)` 个，`int` 每块 1024 个 <RefLink :id="3" preview="LLVM libc++, llvm/llvm-project 的 libcxx/include/deque" />。三家的数字凑不到一起，思路却相同：小块加地图。

程序接着刚才那次运行往下打。咱们让 `std::deque` 跟 `std::vector` 各放 10 个元素记下地址。deque 两头各推十万次，vector 只能尾部推十万次，然后把旧地址打一遍，顺手把第三段输出的计时也做了（完整程序同上）：

```terminal
== experiment 2: push at both ends, old addresses intact ==
deque before: [0]=0x56cb84d87700 [5]=0x56cb84d87714 [9]=0x56cb84d87724
deque after : [0]=0x56cb84d87700 [5]=0x56cb84d87714 [9]=0x56cb84d87724
vector before: [0]=0x56cb84d876b0
vector after : [0]=0x787444d3e010 (was 0x56cb84d876b0)

== experiment 3: random access (shuffled indices), 100000 lookups, 5 runs (microseconds) ==
deque : runs = 114.458 72.523 64.347 63.472 63.967, median = 64.347
vector: runs = 83.986 31.979 30.883 30.662 30.935, median = 30.935
```

咱们看到 deque 的三个地址一字不差，vector 的旧地址已经指向完全无关的内存。cppreference 的迭代器失效表 <RefLink :id="4" preview="cppreference, Containers library 页面" /> 与此对得上：deque 两头插删会让全部迭代器失效，指向元素的引用和指针却不失效，因为元素本身没挪窝。

## 下标还是常数

随机访问靠两次算术。想知道 d[421]，咱们拿 421 除以每块个数 128，得 3，去地图第 3 格取出块地址。再拿 421 对 128 求余，得 37，块内第 37 格。一次除法、一次求余、两次解引用，次数不随元素多少变化，实现靠这两步算术，做到了标准承诺的常数。

![421 除以 128 定块，对 128 求余定格](./asset/08-deque-blocks/index-two-steps.drawio)

代价也在这里。块内地址连着数，硬件预取器帮得上忙。走到块的尽头要跳一次地图，新块在哪，预取器猜不到。vector 一次解引用一路到底。上面第三段输出那两行，是咱们把零到十万减一的下标洗乱之后随机取值的结果，deque 与 vector 各计时五遍，五遍取中位数。

五遍趋势一致，咱们只讲倍数：deque 大约是 vector 的两倍，两家都还在几十微秒的同一量级里，单次取值都是纳秒级，常数档没变。差距来自相依的加载，deque 一次取值要两次访存，读地图、再进块，vector 只访存一次。下标洗乱之后，硬件预取器对两家的取值流都帮不上忙，这两次相依访存的代价就露了出来。把前面的观察合起来，deque 的完整代价就摆在眼前。对象比 vector 大，要装地图和记着头尾位置的两个指针。顺序遍历跨块要跳。中间插删还是要把一半元素整体挪动，标准给它的承诺也就是线性 O(n)。

<StructureTrace kind="blocks" />

## 留给下一篇

deque 的下标是“算一下位置，直接跳过去”。和 vector 与 list 怎么取舍，本卷 [deque、list 与 forward_list：vector 之外的三个选择](../05-deque-list-forward-list.md) 有一张完整的对照表，您去那里查就够。不拿 i 去算位置，咱们把这个思路再用一次，用到 key 上，让 key 自己算出自己的下标，查询连两步都省成一步。那得上一个新角色，哈希函数。它怎么把任意 key 揉成一个数组下标，下一篇 [哈希函数：把 key 算成下标](09-hash-function.md) 摊开讲。

上一篇 [环形缓冲区：绕一圈的数组](07-ring-buffer.md) 用容量定死换来了常数进出，上上篇 [栈与队列：收窄接口的数组](06-stack-and-queue.md) 讲过两个适配器的默认底层都是 deque，您可以回头对着看。

<ReferenceCard title="参考文献">
  <ReferenceItem
    :id="1"
    author="cppreference.com"
    title="std::deque"
    publisher="cppreference.com"
    chapter="复杂度列表（随机访问 O(1)、两端插删 O(1)、中间插删 O(n)）、典型实现用一串各自分配的定长数组、迭代器失效规则"
    url="https://en.cppreference.com/w/cpp/container/deque"
  />
  <ReferenceItem
    :id="2"
    author="Microsoft STL Team"
    title="stl/inc/deque 头文件的 _Block_size"
    publisher="microsoft/STL 仓库"
    :year="2026"
    chapter="_Block_size 的定义（1 字节 16 个、2 字节 8 个、4 字节 4 个、8 字节 2 个、更大 1 个），main 分支"
    url="https://github.com/microsoft/STL/blob/main/stl/inc/deque"
  />
  <ReferenceItem
    :id="3"
    author="LLVM libc++"
    title="include/deque 头文件的 __deque_block_size"
    publisher="llvm/llvm-project 仓库"
    :year="2026"
    chapter="__deque_block_size 的定义（默认配置下小于 256 字节按 4096 字节切块），main 分支"
    url="https://github.com/llvm/llvm-project/blob/main/libcxx/include/deque"
  />
  <ReferenceItem
    :id="4"
    author="cppreference.com"
    title="Containers library"
    publisher="cppreference.com"
    chapter="迭代器失效总表入口"
    url="https://en.cppreference.com/w/cpp/container"
  />
</ReferenceCard>
