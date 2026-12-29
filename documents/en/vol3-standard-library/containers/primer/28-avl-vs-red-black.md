---
title: "AVL or Red-Black Tree"
description: "Part 28 of the data structures primer. Both trees go into the same experiment: insert 1 to 1000 in order, and AVL is 10 high with 990 rotations while the red-black tree is 17 high with 983 rotations and 978 color flips — the rotation counts on insertion are nearly equal. The height gap, the color repair, and the standard library's choice in one place; neither program measured the cost of deletion, and the article leaves that blank as it stands."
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
  - "Rotation: Straightening a Leaning Tree"
  - "Red-Black Tree: Five Properties"
related:
  - "Binary Search Tree and AVL: Three Papers and Two Trees"
  - "Red-Black Trees and B-Trees: Bayer's Two Papers"
cpp_standard: [11]
current_status:
  title: Polishing in progress
  detail: This is an early LLM-written draft, published to gather feedback
  variant: polishing
translation:
  source: documents/vol3-standard-library/containers/primer/28-avl-vs-red-black.md
  source_hash: a6b0f0ea187a529468ccd895967ef87e4a218d407cda9c59008ccf6263dca75a
  translated_at: '2026-12-29T06:35:06+00:00'
  engine: anthropic
  token_count: 1795
---

# AVL or Red-Black Tree

The AVL tree built in [Rotation: Straightening a Leaning Tree](13-rotation-avl.md) packs a thousand nodes into ten levels; the red-black tree built in [Red-Black Tree: Five Properties](14-red-black-tree.md) manages balance with color and stands the same thousand nodes at seventeen levels. Both articles closed with the same question: why does the standard library pick the red-black tree? Let's put both trees through one experiment, measure height, rotations, and color flips under the same insertion order, then see whether the most widely repeated claim holds up.

## Their balance conditions

Let's put the two criteria side by side. AVL's criterion is height: at each node the left and right subtrees differ in height by at most one. That constraint presses the tree tight; the lowest a thousand nodes can go is ten, and AVL's measurement is exactly ten. Rotations have to maintain a height on every node; after insertion you walk back up the path and, where you find an imbalance, do a single or double rotation.

The red-black criterion is color and black height: nodes are red or black, the root is black, the children of a red node must be black, and every path from any node to a leaf has the same number of black nodes. Turn back to 2-3-4 trees: a red-black tree corresponds to a multiway tree where each node holds one to three keys <RefLink :id="1" preview="Guibas, Sedgewick, A Dichromatic Framework for Balanced Trees, 1978" />, so the height is naturally looser than AVL's. We went through the derivation of the five properties in the red-black article; the longest path is at most twice the shortest, the height bound for a thousand nodes is about 2·log₂(n+1), which comes out near twenty. The red-black tree measured seventeen, inside the bound.

## The same input, two measurements

Both programs live under `code/examples/vol3/` in the repository, compile with the same command, and take the same input: insert 1 to 1000 in order, then 1000 to 1 in reverse. Let's cut out the tails of the two runs:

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

Let's read the two outputs together. Insert a thousand nodes and AVL rotates 990 times while the red-black tree rotates 983 times, a difference of seven. The two trees pay almost the same in rotations during insertion. AVL's extra 1.4 units are the work of storing a height on every node and updating heights while walking back after each insertion — work that never entered the rotation count. The red-black tree additionally pays 978 color flips; each changes a color bit without touching a pointer, so the cost is small but not zero. The height gap, though, is plain: AVL is ten levels and the red-black tree seventeen, so looking up the deepest key means seven more steps in the red-black tree.

<StructureTrace kind="comparison" />

## The claim that gets passed around

"The red-black tree rotates less than AVL" is a sentence you see in interviews and articles all the time, and the numbers we measured are unkind to it. Insert a thousand nodes and the total rotation counts are 990 against 983, a gap under one percent. The reason isn't hard to see: both trees do only local repair after insertion, AVL at most one double rotation and the red-black tree at most two rotations, and with the same input order the spots that trigger rotations coincide closely.

What the red-black tree does beyond AVL is decide, after insertion, whether to keep walking up and checking colors. Look at its repair: recoloring and rotation are two kinds, and once a recoloring happens, a red-red conflict has to be checked at the grandparent level, the problem moving up until at most the root. AVL's height difference affects only its own path once; fix that level and stop. The two spend their shuffling effort in different places, and what that buys is a shorter worst-case height bound for AVL and a taller one for the red-black tree.

## Why the standard library picks the red-black tree

Let's look at the standard library's choice. `std::map` and `std::set` in the C++ standard library go through `_Rb_tree` in libstdc++, the Linux kernel has its own `rbtree`, and these are all red-black trees. There are three common engineering reasons to prefer it. One is that a red-black node stores one extra color bit, a little less space than AVL's height. Another is that the red-black tree has a constant upper bound on rotations during deletion, while AVL deletion can adjust in a chain along the path. The third is that deleting AVL's height-update machinery leaves the red-black implementation with a shorter state machine, easier to hand over to a maintainer.

Of the three, only the first and the third touch what these programs can measure, and neither tree measured the deletion stage. With the height numbers on the table, the red-black tree's worst-case lookup takes a few more steps, in exchange for some height maintenance saved on insertion. If you're extremely sensitive to lookup latency — a read-only dictionary, an index that's searched constantly — AVL's shorter tree pays off. For a general-purpose container that's read a lot and written a lot and needs frequent deletion, the red-black tree's rotation bound and implementation complexity are easier to keep under control.

## What wasn't measured goes to the next article

Which tree saves more during deletion, neither program measured, and we won't decide for them. The history of the two trees is in [Binary Search Tree and AVL: Three Papers and Two Trees](21-history-bst-avl.md) and [Red-Black Trees and B-Trees: Bayer's Two Papers](22-history-red-black-b-tree.md) respectively; the height bound the AVL paper itself gives <RefLink :id="2" preview="Adelson-Velskii, Landis, Один алгоритм организации информации, 1962" />, we checked at the end of [Rotation: Straightening a Leaning Tree](13-rotation-avl.md). The next article, [Why building a heap is linear, and why it still feeds on the cache](29-linear-time-heapify.md), changes topic and goes back to the complete binary tree to see how the linear heapify bound is derived.

<OnlineCompilerDemo
  title="AVL and red-black tree: height and rotations for the same thousand nodes"
  source-path="code/examples/vol3/primer_13_avl.cpp"
  description="The AVL tree inserts 1 to 1000 in order and in reverse, printing the tree height, the total rotations, and the number of double rotations. The red-black tree group is in code/examples/vol3/primer_14_rbtree.cpp; the same file compiles directly for comparison."
  allow-run
/>

<ReferenceCard title="References">
  <ReferenceItem
    :id="1"
    author="Leo J. Guibas, Robert Sedgewick"
    title="A Dichromatic Framework for Balanced Trees"
    publisher="FOCS"
    :year="1978"
    chapter="pp. 8–21"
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
