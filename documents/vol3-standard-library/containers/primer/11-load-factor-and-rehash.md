---
title: "装填因子与 rehash"
description: "数据结构 primer 第 11 篇。上一篇留下链越来越长的麻烦，本篇让装填因子（元素个数除以桶数）来盯这件事：libstdc++ 实测默认上限 1.0，装填因子爬到 1.000 的那次插入让桶数从 13 换成 29，十万次插入里超过中位数一百倍的有四十来次，其中好几回正落在换桶边界，最贵一次约为中位数的几万倍，reserve 之后总耗时快约两成。rehash 前后同一元素的地址实测不变，指向元素的指针和引用还有效，迭代器全部作废。"
chapter: 7
order: 11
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
  - "冲突：链地址与开放寻址"
  - "动态数组：一块会搬家的内存"
related:
  - "二叉搜索树：有序为什么要长在树上"
  - "unordered_map 与 unordered_set 深入：哈希表、桶与自定义 hash"
cpp_standard: [11]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 装填因子与 rehash

上一篇 [冲突：链地址与开放寻址](10-hash-collision.md) 讲链地址时留了一个事实，链越长，查找越慢，查一个 key 就得顺着链一个个比，哈希表快在哪这件事就慢慢守不住了。您要是一直往里塞元素又没人管，链迟早长得跟拿个链表没差别。它的结尾把装填因子涨到多少换桶、换一次多贵，交给了本篇。

哈希表自己有办法。它拿一个数盯着链的平均长度，这个数涨过一个上限，表就给自己换一串更多的桶，把所有元素按新桶数重新放一遍，这个动作叫 rehash。这一篇咱们把事情看清楚：这个数怎么定，什么时候触发，一次 rehash 有多贵，贵完之后您手里哪些东西还作数。

## 一个数盯着每条链多长

装填因子是咱们拿两个数一除就有的量。元素个数 `size()` 除以桶数 `bucket_count()`，得到的就是平均每条链上挂几个元素，cppreference 的 `load_factor` 页 <RefLink :id="1" preview="cppreference, std::unordered_map::load_factor 页面" /> 对它的说明是返回每桶平均元素数，您拿十三个桶装十三个元素一除，装填因子就是 1.0。

光有装填因子还不够，得有一条线。cppreference 的 `max_load_factor` 页 <RefLink :id="2" preview="cppreference, std::unordered_map::max_load_factor 页面" /> 写明它管理每桶平均元素数的上限，装填因子要超过这个阈值，容器自动增加桶数。页面没有写默认值是多少，libstdc++（GCC 那边的标准库实现）上实测是 1.0。您要分清楚：标准没有规定这个默认值，1.0 是 libstdc++ 的实现选择，换一家标准库实现得重新实测。

触发时机的准确说法在 `insert` 页 <RefLink :id="3" preview="cppreference, std::unordered_map::insert 页面" />：一次插入之后，元素个数一旦大于上限乘以桶数，rehash 当场发生。上限 1.0 的时候，这句等价于元素个数要超过桶数才换桶，咱们下面的实验会看见 13、29、59 三处边界一次都不差。

## 装填因子爬到顶的那一下

咱们把一张空表从 0 喂到 70 个元素，每插一个记一行，只保留装填因子第一次爬过 0.8 到下一次换桶之间的行，省得整屏都是一样的数。完整程序在 `code/examples/vol3/primer_11_rehash.cpp`：

```terminal
$ g++ -std=c++23 -O2 -o primer_11_rehash code/examples/vol3/primer_11_rehash.cpp
$ ./primer_11_rehash
=== exp1: load factor growth, insert 70 elements ===
  size bucket_count load_factor max_load_factor
    11           13       0.846             1.0
    12           13       0.923             1.0
    13           13       1.000             1.0
    14           29       0.483             1.0  <- rehash
    24           29       0.828             1.0
    25           29       0.862             1.0
    26           29       0.897             1.0
    27           29       0.931             1.0
    28           29       0.966             1.0
    29           29       1.000             1.0
    30           59       0.508             1.0  <- rehash
    48           59       0.814             1.0
    49           59       0.831             1.0
    50           59       0.847             1.0
    51           59       0.864             1.0
    52           59       0.881             1.0
    53           59       0.898             1.0
    54           59       0.915             1.0
    55           59       0.932             1.0
    56           59       0.949             1.0
    57           59       0.966             1.0
    58           59       0.983             1.0
    59           59       1.000             1.0
    60          127       0.472             1.0  <- rehash
```

咱们逐段读。装填因子一路爬，size 到 13 时正好 1.000，上限没被超过，size 到 14 的那一插，桶数就从 13 换成 29，装填因子掉回 0.483，链的平均长度砍掉一半。您顺着往下看，二十九个桶撑到 size 29，三十换五十九，五十九换一百二十七，节奏一模一样。桶数挑的质数、相邻两档大约翻倍，[哈希函数：把 key 算成下标](09-hash-function.md) 里咱们实测过，本篇的输出跟它对得上，这里不重证一遍。翻倍这个节奏在后面的摊还分析里咱们还要用到。

下面这个围栏里有三段输出，出自同一回运行，咱们按顺序贴好，依次是逐次插入的计时、reserve 的对照、rehash 前后的地址：

```terminal
=== exp2: per-insert timing, insert 100000 elements ===
clock pair overhead median: 21 ns
median insert  : 22 ns
max insert     : 548497 ns
total          : 6280067 ns
inserts > 100x median: 42
sizes at those inserts: 542 1110 2358 4005 5088 9364 10274 13656 16856 16983 16984 19928 20754 28429 31373 31629 34316 35341 37901 41101 42044 56672 57824 60896 61024 64224 65120 66747 66784 67424 69344 73568 73696 76896 77792 80096 83296 84064 84192 85230 85251 97002
final bucket_count: 172933

=== exp3: reserve vs no reserve, 5 runs each ===
with reserve    median: 4270488 ns
without reserve median: 5322303 ns

=== exp3b: address of one element across a rehash ===
before rehash: key=7 value=70 buckets=13 address=0x641386e37cfc
after  rehash: key=7 value=70 buckets=4349 address=0x641386e37cfc
same address: yes
```

## 桶换了，元素没搬家

rehash 前后的地址那两行是本篇咱们最想留给您的实测：rehash 前后，同一个元素取出来的地址一模一样。链地址的结构里元素各自住在堆上的节点里，桶里存的只是通往节点的指针（上一篇 [冲突：链地址与开放寻址](10-hash-collision.md) 在 libstdc++ 头文件里翻过），rehash 重排的是桶数组，节点原地不动，挂在哪条链上才要改。

![rehash 前后：桶数组从 13 换成 29，同一个节点地址不变，只是换挂到新桶的链上](./asset/11-load-factor-and-rehash/rehash-relink.drawio)

节点不搬家，标准的失效规则直接把结果写好了。cppreference 的 `std::unordered_map` 页 <RefLink :id="4" preview="cppreference, std::unordered_map 页面" /> Notes 写明：指向容器内 key 或数据的引用和指针，只在删除那个元素时失效，哪怕对应的迭代器已经失效。迭代器就没这么好运，同一页的失效规则表里 `rehash`、`reserve`、`clear`、`operator=` 让全部迭代器失效，`insert` 只在引发 rehash 时失效。咱们在程序里没有试着去用 rehash 之后的老迭代器，那是未定义行为，引规则就够了。

开放寻址的元素就换了个住法，咱们一句话点到差别就够：格子里住的是元素本身，扩容必须真搬，搬完地址全换，指向元素的指针无处可指，[冲突：链地址与开放寻址](10-hash-collision.md) 讲开放寻址时提过这层。

<StructureTrace kind="rehash" />

## 贵的那一次插入，摊完还是常数

贵的一次藏在十万个数据点中间，咱们给每一次单独计时。插十万个元素，记录每次插入花的时间，打印中位数的那次、最大的一次、超过中位数一百倍的有几次，以及它们发生在表里有多少元素的时候（计时那一段）。

计时那一段开头是咱们给计时器自己称重的结果：背靠背读两次时钟十万次，它的中位数和插入计时里便宜那一档基本重合。逐次插入计时每次都要读两次时钟，所以便宜那一档量到的主要是计时器的开销，真实插入耗时比它还小。超过中位数一百倍的门槛是相对计时器的底说的，拿它把贵插入挑出来够用。挑出来的四十来次里，542、1110、2358、5088、10274、20754、42044、85230 正落在换桶边界上，剩下的不在边界上，咱们把它们归到计时噪声里。最贵的一次是中位数的几万倍。形态咱们画出来，跟 [动态数组：一块会搬家的内存](01-dynamic-array.md) 的摊还图是一个模子：

![rehash 的摊还：绝大多数插入便宜，换桶边界上偶尔一根高柱，间隔一次比一次远](./asset/11-load-factor-and-rehash/rehash-cost.drawio)

标准怎么承诺这件事，咱们去 cppreference 的 `insert` 页 <RefLink :id="3" preview="cppreference, std::unordered_map::insert 页面" /> 找，那里写了平均 O(1)，最坏 O(size())，C++11 起是这个写法。平均两个字敢写出来，靠的就是 [动态数组：一块会搬家的内存](01-dynamic-array.md) 里算过的同一种道理：翻倍策略下，把每次搬家的量加起来 1+2+4+…+N/2 小于 N。哈希表同理，桶数每档大约翻倍，全部 rehash 重新挂元素的总量加起来小于元素个数的两倍，偶尔一次 O(n) 的贵插入摊到一长串便宜的插入头上，平均还是常数。

## 知道要装多少，一次把桶要够

要是您一开始就知道表要装十万条，办法就是 `reserve(100000)`。cppreference 的 `reserve` 页 <RefLink :id="5" preview="cppreference, std::unordered_map::reserve 页面" /> 写明它把桶数设到能装下至少 count 个元素而不超过装填因子上限，等价于调 `rehash(ceil(count / max_load_factor()))`，跟 vector 的 `reserve` 是同一个用法，[动态数组：一块会搬家的内存](01-dynamic-array.md) 用它免掉过扩容。

reserve 那一段是两种装法各跑五遍取的中位数，reserve 过的快两成上下。快得没有 [动态数组：一块会搬家的内存](01-dynamic-array.md) 里 vector 免掉扩容那么夸张，咱们没有把省出来的部分分开量过，一个说得通的来源是：链地址的 rehash 只是把节点重新挂链，不搬元素，单次本来就比 vector 整块拷贝便宜，reserve 能省下的份额也就小。中途不再有换桶的那几次贵插入，这是 reserve 能保证的。`rehash` 和 `reserve` 本身的复杂度，cppreference 各自的页面 <RefLink :id="6" preview="cppreference, std::unordered_map::rehash 页面" /> 写的是平均对元素个数线性，最坏平方。

您要是想改上限本身，`max_load_factor(0.5)` 这样的写法也能调，桶会换得更勤、链会更短，代价是内存。深入用法本卷 [unordered_map 与 unordered_set 深入：哈希表、桶与自定义 hash](../07-unordered-map-set-deep-dive.md) 收着，本篇只到这里。

这一篇您带走的东西在线上可以亲手重跑：

<OnlineCompilerDemo
  title="装填因子爬坡、贵插入、reserve 对照"
  source-path="code/examples/vol3/primer_11_rehash.cpp"
  description="您在线跑一遍：装填因子爬到 1.000 的下一插桶数就换。贵的那几十次插入对得上一串换桶边界。rehash 前后同一个元素的地址两行一样。计时数字您机器上会变，形态不会。"
  allow-run
/>

## 下一篇接什么

哈希表把查找做到了平均常数，代价是它完全不记得插入的顺序，遍历出来的次序您说了不算。想从小到大走一遍，得把元素拷出来排序，这买卖每次都做就亏了。想要按顺序又想要查找快，得换一种结构，让顺序长在结构自己身上，咱们在 [二叉搜索树：有序为什么要长在树上](12-binary-search-tree.md) 见。

<ReferenceCard title="参考文献">
  <ReferenceItem
    :id="1"
    author="cppreference.com"
    title="std::unordered_map::load_factor"
    publisher="cppreference.com"
    chapter="返回每桶平均元素数"
    url="https://en.cppreference.com/w/cpp/container/unordered_map/load_factor"
  />
  <ReferenceItem
    :id="2"
    author="cppreference.com"
    title="std::unordered_map::max_load_factor"
    publisher="cppreference.com"
    chapter="管理每桶平均元素数上限，装填因子超过阈值时容器自动加桶，页面未写默认值"
    url="https://en.cppreference.com/w/cpp/container/unordered_map/max_load_factor"
  />
  <ReferenceItem
    :id="3"
    author="cppreference.com"
    title="std::unordered_map::insert"
    publisher="cppreference.com"
    chapter="插入后元素个数大于上限乘桶数即触发 rehash，复杂度平均 O(1)、最坏 O(size())"
    url="https://en.cppreference.com/w/cpp/container/unordered_map/insert"
  />
  <ReferenceItem
    :id="4"
    author="cppreference.com"
    title="std::unordered_map"
    publisher="cppreference.com"
    chapter="迭代器失效规则表（rehash、reserve、clear、operator= 全部失效，insert 仅在引发 rehash 时失效），Notes 里指向 key 或数据的引用与指针只在删除那个元素时失效，C++11 起入标准"
    url="https://en.cppreference.com/w/cpp/container/unordered_map"
  />
  <ReferenceItem
    :id="5"
    author="cppreference.com"
    title="std::unordered_map::reserve"
    publisher="cppreference.com"
    chapter="等价于 rehash(ceil(count / max_load_factor()))，复杂度平均线性、最坏平方"
    url="https://en.cppreference.com/w/cpp/container/unordered_map/reserve"
  />
  <ReferenceItem
    :id="6"
    author="cppreference.com"
    title="std::unordered_map::rehash"
    publisher="cppreference.com"
    chapter="桶数下限与重排语义，复杂度平均线性、最坏平方"
    url="https://en.cppreference.com/w/cpp/container/unordered_map/rehash"
  />
</ReferenceCard>
