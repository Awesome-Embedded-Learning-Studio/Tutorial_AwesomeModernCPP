---
title: "AVL 还是红黑树"
description: "数据结构 primer 第二十八篇。把两棵树放到同一组实验里：顺序插入 1 到 1000，AVL 高 10、旋转 990 次，红黑树高 17、旋转 983 次、变色 978 次，插入上的旋转次数几乎持平。高度差、颜色修复与标准库的选择放在一处看，删除阶段的代价两篇程序都没量，文中照实留着空白。"
chapter: 7
order: 28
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
  - "旋转：把歪的树扶正"
  - "红黑树：五条性质"
related:
  - "二叉搜索树与 AVL：三篇论文和两棵树"
  - "红黑树与 B 树：Bayer 的两篇"
cpp_standard: [11]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# AVL 还是红黑树

[旋转：把歪的树扶正](13-rotation-avl.md)搭的 AVL 树把一千个节点压到十层，[红黑树：五条性质](14-red-black-tree.md)搭的红黑树用颜色管平衡，同一千个节点站到十七层。两篇各自收尾时都留了同一个问题，标准库为什么挑红黑树。咱们把两棵树放进同一组实验，用同样的输入顺序量高度、旋转和变色，再看流传最广的那句说法站不站得住。

## 各自的平衡条件

咱们把两条判据摆在一起。AVL 树的判据落在高度上，每个节点左右子树的高度差至多一。高度差的约束把树压得很紧，一千个节点的高度最低能到十，AVL 的实测也正好是十。旋转要在每个节点上维护高度，插入后顺着路径回溯，发现不平衡就单旋或双旋。

红黑树的判据落在颜色与黑高上，节点非红即黑，根是黑的，红节点的孩子必须是黑的，从任一节点到叶子的每条路径上黑节点数目相同。翻回 2-3-4 树看，一棵红黑树对应一棵每个节点装一到三个键的多路树 <RefLink :id="1" preview="Guibas, Sedgewick, A Dichromatic Framework for Balanced Trees, 1978" />，高度自然比 AVL 松。五条性质的推法咱们在红黑树那一篇走过一遍，最长路径不超过最短路径的两倍，一千个节点的高度上限约为 2·log₂(n+1)，算出来接近二十。红黑树实测十七，落在上限以内。

## 同一组输入，两份实测

两个程序都在仓库的 `code/examples/vol3/` 下，编译命令一样，输入都是顺序插入 1 到 1000 再倒序插入 1000 到 1。咱们把两次运行的尾巴截出来：

```terminal
$ g++ -std=c++23 -O2 code/examples/vol3/primer_13_avl.cpp -o /tmp/primer_13_avl && /tmp/primer_13_avl | tail -n 3
== 实验二：AVL 树把一千个节点压平 ==
顺序插入 1..1000   高度=10 旋转=990 其中双旋=0
倒序插入 1000..1   高度=10 旋转=990 其中双旋=0
```

```terminal
$ g++ -std=c++23 -O2 code/examples/vol3/primer_14_rbtree.cpp -o /tmp/primer_14_rbtree && /tmp/primer_14_rbtree | tail -n 6
== 实验二：一千个节点，红黑树自己量 ==
顺序插入 1..1000  高度=17 旋转=983 变色=978 单次插入旋转最大=1
  根是黑的=是 没有红红相邻=是 各路径黑节点一样多=是（黑高 10）
倒序插入 1000..1  高度=17 旋转=983 变色=978 单次插入旋转最大=1
  根是黑的=是 没有红红相邻=是 各路径黑节点一样多=是（黑高 10）
性质的上限 2*log2(n+1)，n=1000 时是 19.9
```

咱们对着两份输出看。插入一千个节点，AVL 旋转 990 次，红黑树旋转 983 次，差七次。两棵树在插入上的旋转代价几乎一样，AVL 多出来的 1.4 个单位是在每个节点存高度、每次插入后回溯改高度的力气，代价没算进旋转计数里。红黑树另外付了 978 次变色，每次改的是颜色位，不碰指针，代价小但也不是零。高度上的差距倒是明确，AVL 十层，红黑树十七层，查一个最深的 key，红黑树多走七步。

<StructureTrace kind="comparison" />

## 流传的那句说法

“红黑树旋转比 AVL 少”这句话在面试和文章里太常见了，咱们量出来的数据对它不客气。插入一千个节点，两边的总旋转次数是 990 比 983，差距在一个百分点以内。原因也不难想，两种树插入后都只做局部修复，AVL 至多一次双层调整，红黑树至多两次旋转，输入顺序相同，能触发旋转的位置也高度重合。

红黑树比 AVL 多出来的功夫在插入之后要不要往上继续看颜色。咱们看它的修复，变色与旋转分两类，变色发生后红红相邻要往爷爷那层看，一路转移最多到根。AVL 的高度差只在自己所在的路径上影响一次，修完那一层就停。两边把腾挪的力气花在了不同的位置，换来的是 AVL 更矮、红黑树更高的最坏高度上限。

## 标准库为什么挑红黑树的说法

咱们看看标准库的选择。C++ 标准库的 `std::map`、`std::set` 在 libstdc++ 里走 `_Rb_tree`，Linux 内核另有一套 `rbtree`，这些都是红黑树。工程上偏它的常见理由有三条。一条是红黑树节点多存一位颜色，比 AVL 存高度省一点空间，一条是红黑树在删除时旋转次数有常数上界，AVL 的删除可能沿着路径连锁调整，还有一条是红黑树的实现删掉 AVL 那套高度更新后状态机更短，交接给维护者更容易。

三条里只有第一条和第三条咱们的程序能沾边，删除阶段两条树都没量。高度那一组数摆出来，红黑树的查找最坏情形比 AVL 多走几步，换来的是插入时少做一部分高度维护。您对查找延迟极敏感，比如只读的词典或频繁搜索的索引，AVL 的矮树更合算。读多写也多、还需要频繁删除的通用容器，红黑树的旋转上界与实现复杂度更容易把控。

## 没量的地方留给下一篇

删除阶段谁更省，这两篇程序都没量，咱们不替它下判断。两棵树的历史分别收在[二叉搜索树与 AVL：三篇论文和两棵树](21-history-bst-avl.md)与[红黑树与 B 树：Bayer 的两篇](22-history-red-black-b-tree.md)里，AVL 论文自己给出的树高界 <RefLink :id="2" preview="Adelson-Velskii, Landis, Один алгоритм организации информации, 1962" />，咱们在 [旋转：把歪的树扶正](13-rotation-avl.md)收尾时核过。下一篇 [建堆为什么是线性的，为什么还吃缓存](29-linear-time-heapify.md)换个话题，回到完全二叉树，看建堆的线性界怎样推出来。

<OnlineCompilerDemo
  title="AVL 与红黑树：同一千个节点的高度与旋转"
  source-path="code/examples/vol3/primer_13_avl.cpp"
  description="AVL 树按顺序与倒序插入 1 到 1000，打印树高、旋转总数和双旋次数。红黑树那一组在 code/examples/vol3/primer_14_rbtree.cpp 里，同一份文件可直接编译对照。"
  allow-run
/>

<ReferenceCard title="参考文献">
  <ReferenceItem
    :id="1"
    author="Leo J. Guibas, Robert Sedgewick"
    title="A Dichromatic Framework for Balanced Trees"
    publisher="FOCS"
    :year="1978"
    chapter="8–21 页"
    url="https://doi.org/10.1109/SFCS.1978.3"
  />
  <ReferenceItem
    :id="2"
    author="G. M. Adel'son-Vel'skii, E. M. Landis"
    title="Один алгоритм организации информации"
    publisher="Доклады Академии наук СССР"
    :year="1962"
    chapter="146(2):263–266"
    url="https://www.mathnet.ru/eng/dan26964"
  />
</ReferenceCard>
