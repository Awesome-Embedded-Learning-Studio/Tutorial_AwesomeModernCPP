---
title: "冲突：链地址与开放寻址"
description: "数据结构 primer 第 10 篇。上一篇留下两个 key 算进同一个下标的麻烦，本篇把两套路数各跑一遍：7 个格子的链地址表里查 15 要顺着链比 3 次，开放寻址的表里查 15 要按线性探测走过下标 1、2、3 三格，再插一个 9 就得一路探到下标 5。引用和指针不失效的标准要求把 libstdc++ 推向链地址，笔者翻 libstdc++ 的头文件核过节点类型和桶指针类型。"
chapter: 7
order: 10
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
  - "哈希函数：把 key 算成下标"
  - "节点与指针：把连续拿掉"
related:
  - "装填因子与 rehash"
  - "unordered_map 与 unordered_set 深入：哈希表、桶与自定义 hash"
cpp_standard: [11]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 冲突：链地址与开放寻址

上一篇 [哈希函数：把 key 算成下标](09-hash-function.md)的实验里咱们已经看见了麻烦本身：1000 个 100 的倍数对 100 取模，全落进下标 0。7 个格子装 4 个 key 尚且能算着玩，格子只有 100 个、key 有 10 万个的时候，两个 key 算进同一个下标就成了常态。哈希函数只负责散开，散不开的那几位得有人收留，收留的办法分两路，本篇把两路各跑一遍给您看。

NIST 的算法词典把两路各自收了一条目。咱们念给您听。开放寻址（open addressing）条目说，所有元素都存在哈希表内部，发生冲突时按探测序列（probe sequence）算出别的位置，查到空位为止 <RefLink :id="1" preview="NIST 词典 open addressing 条目" />。链地址（separate chaining）条目说，表里每个位置挂一个列表来处理冲突 <RefLink :id="2" preview="NIST 词典 separate chaining 条目" />。一个往表内腾位置，一个往表外挂链子。后面您会看到，标准库和 Python 的字典恰好分站两边。

## 链地址：给每个桶接一条链

链地址把[节点与指针：把连续拿掉](02-node-and-pointer.md)里的零件原样搬过来：格子还是数组，每个格子后面挂一条链，冲突的 key 接在链上。咱们的手写版只有 7 个桶，下标一律用 `key % 7` 算，您拿纸笔就能验算每个 key 落在哪：

![链地址：桶 1 后面拖着 1、8、15 三个节点](./asset/10-hash-collision/chaining.drawio)

插入和查找都是两步。第一步拿哈希值对桶数取模，跳到桶，跟上一篇一样。第二步顺着链逐个比 key，因为链上的 key 全是同一个下标的合法住户，谁真谁假只有比过才知道。咱们把两个实验合在一个程序里跑，完整程序在 `code/examples/vol3/primer_10_hash_collision.cpp`，围栏输出里实验一在前：

```terminal
$ g++ -std=c++23 -O2 primer_10_hash_collision.cpp -o hash_collision && ./hash_collision
== experiment 1: separate chaining, key % 7 ==
insert  1 -> bucket 1 (link)
insert  8 -> bucket 1 (link)
insert 15 -> bucket 1 (link)
insert  2 -> bucket 2 (link)
bucket 0:
bucket 1: -> 1 -> 8 -> 15
bucket 2: -> 2
bucket 3:
bucket 4:
bucket 5:
bucket 6:
find 15: bucket 1 -> 1 -> 8 -> 15  (3 comparisons)
find  2: bucket 2 -> 2  (1 comparison)

== experiment 2: open addressing (linear probing), key % 7 ==
insert  1: probe 1
insert  8: probe 1 -> 2
insert 15: probe 1 -> 2 -> 3
insert  2: probe 2 -> 3 -> 4
slot 0: empty
slot 1: 1
slot 2: 8
slot 3: 15
slot 4: 2
slot 5: empty
slot 6: empty
find 15: probe 1 -> 2 -> 3  found at 3 (3 probes)
-- insert 9 (9 % 7 = 2), walk past the pile --
insert  9: probe 2 -> 3 -> 4 -> 5
slot 0: empty
slot 1: 1
slot 2: 8
slot 3: 15
slot 4: 2
slot 5: 9
slot 6: empty
```

1、8、15 对 7 取模都是 1，三个 key 挂进同一条链。查 15 的输出里您数得出来，程序依次比了 1、8、15，比了 3 次才认下目标。查 2 只比了 1 次，因为它独占桶 2。链长和比较次数的对应关系就在输出里摆着：链越长，查找越慢。libstdc++ 的 `std::hash<int>` 对整数原样返回，咱们实验里的 `key % 7` 也就是 `std::hash<int>{}(key) % 7` 的手写版，您换成别的哈希函数，流程一步不变。

## 开放寻址：全员住格子里的表

开放寻址把链去掉，数组就是全部。冲突的 key 不再往表外挂，而是按探测序列找下一格。最常见的探测序列是线性探测：占着就往下一格挪，挪到空位为止。NIST 的 linear probing 条目给的定义，是把元素放进被占位置后面最近的空位 <RefLink :id="3" preview="NIST 词典 linear probing 条目" />。二次探测的条目写明位置间隔按平方拉大 <RefLink :id="4" preview="NIST 词典 quadratic probing 条目" />，双重哈希的条目写明间隔由另一个哈希函数给出 <RefLink :id="5" preview="NIST 词典 double hashing 条目" />，咱们可以把它们当成同一思路的变体，步长换了，走法没换。

上面围栏的后半段是实验二，出自同一次运行。咱们逐行看插入路径：1 落在下标 1，8 该落 1 却被占了，挪到 2，15 一路挪到 3，2 该落 2，得走过 3 才住进 4。查 15 也是同样的走法，从下标 1 出发，格子里的 key 不是 15 就往下一格，走过下标 1、2、3 三格才找到。碰上空格还没有找到，说明表里没有它，空格是查找的终止信号。

![开放寻址：1、8、15、2 挤在下标 1 到 4，查 15 走过三格](./asset/10-hash-collision/open-addressing.drawio)

<StructureTrace kind="hash">

![查找 15 时两种方法都比较三次，插入 9 时依次探测下标 2、3、4、5](./asset/10-hash-collision/trace.png)

</StructureTrace>

扎堆就摆在开放寻址的示意图里。下标 1 到 4 连着被占，后来插的 9 明明该落 2，却得从 2 走到 5 才碰上空格。连着的格子越长，后来的 key 越容易走进连着被占的段，走过去还得走得更远。NIST 的 linear probing 条目给扎堆起了名字叫主聚集（primary clustering），并写明即便装填因子不高，主聚集也会拖慢查找 <RefLink :id="3" preview="NIST 词典 linear probing 条目" />。两条路都有查找代价，链地址付给链长，线性探测付给扎堆，代价的形式不同，谁也不比谁天然便宜。要不要比速度得拿实测说话，本篇没做计时，咱们不替它们下判断。

两个实验的程序是确定性的，输出每次一样，您也可以在线亲手跑：

<OnlineCompilerDemo
  title="链地址与线性探测：同一批 key 的两种收留法"
  source-path="code/examples/vol3/primer_10_hash_collision.cpp"
  description="您在线跑一遍：实验一的桶 1 链上挂着 1、8、15，查 15 比 3 次。实验二里同样的四个 key 挤在下标 1 到 4，插 9 要从下标 2 探到 5。两个实验共用 key % 7，每一步您都能拿纸笔验算。"
  allow-run
/>

## 标准库为什么站在链地址一边

`unordered_map` 是 C++11 进标准的容器，cppreference 的 std::unordered_map 页 <RefLink :id="6" preview="cppreference, std::unordered_map 页面" /> 在迭代器失效（iterator invalidation）一栏列了规则：`clear`、`rehash`、`reserve`、`operator=` 让全部迭代器失效，`erase` 只让指向被删元素的迭代器失效。页面 Notes 还有一条咱们要看仔细的话：指向容器内 key 或 value 的引用和指针，只在删除该元素时失效，哪怕对应的迭代器已经失效。

咱们把 cppreference 的规则 <RefLink :id="6" preview="cppreference, std::unordered_map 页面" /> 和两种结构对一对。链地址的元素各自住在堆上的节点里，桶里存的只是通往节点的指针，rehash 重排的是桶数组，节点原地不动，指向元素的引用和指针自然还有效。开放寻址的元素直接住在格子数组里，扩容或重排必须把元素搬进新的格子数组，搬家之后元素的地址全变了，指向元素的引用和指针无处可指。cppreference 的规则等于要求元素在重排中留在原地，开放寻址给不出这样的保证，标准库走链地址是被规则推过去的。

链地址的实现形状，咱们到 libstdc++ 的头文件里去看 <RefLink :id="7" preview="GNU libstdc++, bits/hashtable_policy.h" />。`bits/hashtable_policy.h` 第 293 到 300 行的 `_Hash_node_base` 只有一个成员 `_M_nxt`，类型是 `_Hash_node_base*`，同文件第 361 到 370 行的 `_Hash_node` 在 `_Hash_node_base` 上挂 value，形状就是链表节点。桶那一侧，第 1512 到 1517 行把桶的元素类型定为 `__node_base_ptr`，展开就是指向节点链的指针，桶里存的只是节点指针，元素住在节点里。格子里住着元素的痕迹，笔者翻遍了没找到，找到的满是指向节点的指针。

`load_factor` 和 `max_load_factor` 在 cppreference 页面上 <RefLink :id="6" preview="cppreference, std::unordered_map 页面" /> 分别写着返回每桶平均元素数和管理每桶平均元素数上限，两个名字都把元素除以桶数当基本量。装填因子到多少该扩容、扩一次多贵，是链长和扎堆共同的解药，全在下一篇展开，咱们在 [装填因子与 rehash](11-load-factor-and-rehash.md) 见。`unordered_map` 的日常用法、自定义 hash、哈希拒绝服务攻击，您要深入的话，本卷另有一篇 [unordered_map 与 unordered_set 深入：哈希表、桶与自定义 hash](../07-unordered-map-set-deep-dive.md) 收着，咱们这里只递个门牌。

Python 的字典站在另一边。CPython 源码 `Objects/dictobject.c` 第 1347 行起的注释写明，字典的查找基于 Knuth 卷三的 Algorithm D，选开放寻址而不用链地址，理由是链式链接的指针开销在典型的 malloc 开销下会相当可观。dictobject.c 头部的注释还给出了探测序列的递推式，初始下标之后每步按 `5*j + 1` 加扰动值走，为的就是别让连续的 key 像线性探测那样连成一片 <RefLink :id="8" preview="Python Software Foundation, cpython 的 Objects/dictobject.c" />。Python 之外的哈希表实现咱们没逐家翻过源码，谁走哪条路就不替它们代言了。

<ReferenceCard title="参考文献">
  <ReferenceItem
    :id="1"
    author="Paul E. Black (ed.)"
    title="open addressing, Dictionary of Algorithms and Data Structures"
    publisher="NIST"
    :year="2026"
    chapter="2026 为访问年份，开放寻址的定义，所有元素存于表内，冲突按探测序列找空位，注明聚集（clustering）为其代价"
    url="https://xlinux.nist.gov/dads/HTML/openAddressing.html"
  />
  <ReferenceItem
    :id="2"
    author="Paul E. Black (ed.)"
    title="separate chaining, Dictionary of Algorithms and Data Structures"
    publisher="NIST"
    :year="2026"
    chapter="2026 为访问年份，链地址的定义，表内每个位置挂一个列表处理冲突"
    url="https://xlinux.nist.gov/dads/HTML/separateChaining.html"
  />
  <ReferenceItem
    :id="3"
    author="Paul E. Black (ed.)"
    title="linear probing, Dictionary of Algorithms and Data Structures"
    publisher="NIST"
    :year="2026"
    chapter="2026 为访问年份，线性探测的定义与主聚集（primary clustering）拖慢查找的说明"
    url="https://xlinux.nist.gov/dads/HTML/linearprobng.html"
  />
  <ReferenceItem
    :id="4"
    author="Paul E. Black (ed.)"
    title="quadratic probing, Dictionary of Algorithms and Data Structures"
    publisher="NIST"
    :year="2026"
    chapter="2026 为访问年份，二次探测的定义，探测序列的位置间隔按平方拉大"
    url="https://xlinux.nist.gov/dads/HTML/quadraticprb.html"
  />
  <ReferenceItem
    :id="5"
    author="Paul E. Black (ed.)"
    title="double hashing, Dictionary of Algorithms and Data Structures"
    publisher="NIST"
    :year="2026"
    chapter="2026 为访问年份，双重哈希的定义，间隔由另一个哈希函数给出，并说明它使聚集最小化"
    url="https://xlinux.nist.gov/dads/HTML/doublehashng.html"
  />
  <ReferenceItem
    :id="6"
    author="cppreference.com"
    title="std::unordered_map"
    publisher="cppreference.com"
    chapter="迭代器失效规则表（clear、rehash、reserve、operator= 全部失效，erase 只失效被删元素），Notes 里指向 key 或 value 的引用与指针只在删除该元素时失效，load_factor 与 max_load_factor 的定义，C++11 起入标准"
    url="https://en.cppreference.com/w/cpp/container/unordered_map"
  />
  <ReferenceItem
    :id="7"
    author="GNU libstdc++"
    title="bits/hashtable_policy.h"
    publisher="GNU GCC"
    :year="2026"
    chapter="第 293 到 300 行 _Hash_node_base，第 361 到 370 行 _Hash_node，第 1512 到 1517 行桶元素类型 __node_base_ptr，行号按 GCC 16 的头文件数"
    url="https://github.com/gcc-mirror/gcc/blob/master/libstdc++-v3/include/bits/hashtable_policy.h"
  />
  <ReferenceItem
    :id="8"
    author="Python Software Foundation"
    title="dictobject.c 的注释"
    publisher="python/cpython 仓库"
    :year="2026"
    chapter="第 1347 到 1361 行的注释写明字典基于 Knuth Algorithm D，选开放寻址因链式链接指针开销大，头部注释给出探测序列递推式"
    url="https://github.com/python/cpython/blob/main/Objects/dictobject.c"
  />
</ReferenceCard>
