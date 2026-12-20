---
title: "Python 字典为什么变小了"
description: "数据结构 primer 第二十七篇。CPython 3.6 把字典拆成索引表与条目表，索引表只存小整数，条目表按插入顺序追加，内存占用比 3.5 少 20% 到 25%，3.7 起插入顺序成为语言保证。冲突探测用 perturb 序列，PERTURB_SHIFT 为 5，装载上限是三分之二。实验里低位全同的 2730 个 key 放进 4096 格，perturb 探测 14695 次，线性探测要 3727815 次。"
chapter: 7
order: 27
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
  - "冲突：链地址与开放寻址"
  - "装填因子与 rehash"
related:
  - "通用哈希与哈希 DoS"
  - "Cuckoo 哈希"
cpp_standard: [11]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# Python 字典为什么变小了

咱们在[冲突：链地址与开放寻址](10-hash-collision.md)里搭过开放寻址表的骨架，又在[装填因子与 rehash](11-load-factor-and-rehash.md)里量过装填上限。Python 的 `dict` 用的也是开放寻址，可它把一张表拆成了两张，冲突时的探测序列也不是线性加一。这一篇拿 CPython 的源码和一段模拟实验，看它怎么在装填上限三分之二的前提下省出内存，又为什么从 3.7 起敢把插入顺序写进语言规范。

## 一张哈希表拆成两张

咱们翻旧版 CPython 的 `dict`，它用一张大表，每个槽位里存三样东西，哈希值、key 指针、value 指针，一个槽位 24 字节。表的大小跟着 key 数走，按三分之二的装载率留空位，1500 个 key 要配 2048 个槽，咱们光数空槽就能看到四成全空着。查找时在整张大表里探测，删除还要在槽里留一个假条目，空槽既不存数据又占内存。

咱们看 3.6 的改动，它把布局换了个思路。索引表只管探测路径，格子小，只存一个指向条目下标的小整数，按表大小选 1、2、4、8 字节。条目表只追加，每个条目仍是 24 字节，装哈希值、key 指针、value 指针。查找时拿哈希值在索引表里探测，拿到条目下标，再去条目表比对 key。Python 3.6 的 What's New <RefLink :id="1" preview="Python Software Foundation, Python 3.6 What's New" /> 写明了这次改动，字典的内存占用比 3.5 少了 20% 到 25%，并且采用了 PyPy 验证过的紧凑表示。

咱们算一下省在哪。1500 个 key 的索引表 2048 格，每格 2 字节，约 4 KiB。条目表只按实际条目数分配，1500 乘 24 字节，约 35 KiB。旧布局的 2048 格乘 24 字节约 48 KiB。新布局多出一张索引表，条目表却砍掉了空槽，两边一加就低了。key 越多，空槽的比例不变，条目表省下的部分越明显。插入顺序不必额外记，条目按写入顺序往末尾追加，遍历时顺着条目表走一遍就是插入顺序。

<StructureTrace kind="compact" />

## 冲突时怎么挪

咱们把两张表都按 2 的幂开，掩码 `mask` 是表长减一。哈希值落在哪个索引格由 `hash & mask` 定下。格子被占了以后，CPython 不用线性加一，改用一段递推：

```text
perturb = hash
loop:
    i = hash & mask
    ...
    perturb >>= 5
    i = (5 * i + perturb + 1) & mask
```

咱们读源码 `Objects/dictobject.c` <RefLink :id="2" preview="Python Software Foundation, Objects/dictobject.c, 2026" />，`PERTURB_SHIFT` 定义成 5，注释把意图写得很清楚：`perturb` 每次右移 5 位，把哈希值的高位一段段送进探测序列，`5*i + 1` 的伪随机特性又把低位的小差别放大。注释还提到 Tim Peters 在正常与病态两类数据上做过实验，5 是让总冲突最少的值，4 与 6 也没差多少。

咱们写了一段模拟，把 2 的幂大小从 64 加到 4096，插入到 CPython 的三分之二上限，key 的哈希值取成低位全为零的倍数。线性探测遇到低位全同的分布只会从初始位置往后一格一格排，perturb 序列把高位搅进来，探测点跳着走：

```terminal
$ g++ -std=c++23 -O2 code/examples/vol3/primer_27_pydict_probe.cpp -o /tmp/primer_27_pydict_probe && /tmp/primer_27_pydict_probe
表长   64，插入   42 个低位全同的 key：perturb     92 次探测，线性    903 次
表长  256，插入  170 个低位全同的 key：perturb    517 次探测，线性  14535 次
表长 1024，插入  682 个低位全同的 key：perturb   2112 次探测，线性 232903 次
表长 4096，插入 2730 个低位全同的 key：perturb  14695 次探测，线性 3727815 次
```

咱们看最后一行，4096 格的表塞进 2730 个 key，正好是三分之二。线性探测走了三百七十多万次，perturb 只要一万四千多次，少了两个数量级。真实 Python 里 `hash(整数)` 就是整数本身，连续的整数在 `hash & mask` 下初始位置各不相同，不会出现实验里的极端分布。实验把最坏情况摆出来，说明为什么 CPython 要选一个能把高位搅进来的探测序列，而不满足于让每个 key 的初始位置算得均匀。

## 版本、上限与插入顺序

咱们看装载上限，源码里 <RefLink :id="2" preview="Python Software Foundation, Objects/dictobject.c, 2026" /> `USABLE_FRACTION(n)` 定义成 `((n) << 1) / 3`，即三分之二。到达上限就扩容，表长翻倍，所有索引格重新按新掩码摆放。条目表不必从头排，它的相对顺序在扩容里保持不变，插入顺序能跨扩容存下来，原因就在这里。

咱们把版本这件事记清楚。3.6 的改动由 INADA Naoki 在 issue 27350 里提交，发布说明 <RefLink :id="1" preview="Python Software Foundation, Python 3.6 What's New" /> 写的是实现细节，文档并不保证顺序。Python 3.7 的 What's New <RefLink :id="3" preview="Python Software Foundation, Python 3.7 What's New" /> 明确写了一句，`dict` 保持插入顺序这件事已经被宣布为 Python 语言规范的一部分。您往上查更新，改已有 key 的值不会改变它的顺序，删除以后再插入同一个 key，它会排到末尾 <RefLink :id="4" preview="Python Software Foundation, dict, Python 标准库文档" />。

PEP 412 里还有另一种省内存的办法，实例的 `__dict__` 共用一份 key 表，各实例只存 value。咱们平时读到的 key-sharing dict 说的是它，跟本篇讲的紧凑布局不是同一件事。两者可以一起用，属于实例对象的优化，这次只点一个位置，不展开。

## 下一篇接什么

字典的冲突策略告一段落，咱们回到树。前面 [红黑树：五条性质](14-red-black-tree.md)与 [旋转：把歪的树扶正](13-rotation-avl.md)各搭了一棵树，一棵压得紧，一棵颜色管得松。标准库偏爱后一种，Linux 内核也选了它，可“红黑树旋转比 AVL 少”这个流传很广的说法在实测里站不住。下一篇 [AVL 还是红黑树](28-avl-vs-red-black.md)把两边放到同一张桌上，看高度、旋转与变色各付多少代价。

<OnlineCompilerDemo
  title="CPython 字典探测序列与线性探测的对比"
  source-path="code/examples/vol3/primer_27_pydict_probe.cpp"
  description="在 64 到 4096 格的表上，用初始位置完全相同的 key 比较 perturb 探测与线性探测的累计探测次数。表大小和 key 数可通读源码核对。"
  allow-run
/>

<ReferenceCard title="参考文献">
  <ReferenceItem
    :id="1"
    author="Python Software Foundation"
    title="Python 3.6 What's New"
    publisher="Python Software Foundation"
    chapter="compact dict 的引入与内存占用对比"
    url="https://docs.python.org/3/whatsnew/3.6.html"
  />
  <ReferenceItem
    :id="2"
    author="Python Software Foundation"
    title="Objects/dictobject.c"
    publisher="python/cpython 仓库"
    :year="2026"
    chapter="PERTURB_SHIFT、USABLE_FRACTION 与探测序列的实现"
    url="https://github.com/python/cpython/blob/main/Objects/dictobject.c"
  />
  <ReferenceItem
    :id="3"
    author="Python Software Foundation"
    title="Python 3.7 What's New"
    publisher="Python Software Foundation"
    chapter="插入顺序被列为语言规范的一部分"
    url="https://docs.python.org/3/whatsnew/3.7.html"
  />
  <ReferenceItem
    :id="4"
    author="Python Software Foundation"
    title="dict, Python 标准库文档"
    publisher="Python Software Foundation"
    chapter="保持插入顺序的说明"
    url="https://docs.python.org/3/library/stdtypes.html#dict"
  />
</ReferenceCard>
