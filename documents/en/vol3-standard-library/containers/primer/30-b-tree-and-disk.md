---
title: "B-Trees and Disks"
description: "Part 30 of the data structures primer. The smallest unit a disk reads or writes is a page, one random read takes a few milliseconds, and an index has to be organized by page. A B-tree node holds one page, with m child pointers and m-1 keys inside; the maximum number of children is worked out from the page size, key size, and pointer size. The program computes node capacity for 4 KiB and 16 KiB pages with 4- to 16-byte keys, and the height of a billion-key tree lands between 3 and 5 levels."
chapter: 7
order: 30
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
  - "Binary Search Trees: Why Order Has to Live on a Tree"
  - "Red-Black Trees and B-Trees: Bayer's Two Papers"
related:
  - "AVL or Red-Black?"
  - "Why Heapify Is Linear, and Why It Still Eats Cache"
cpp_standard: [11]
current_status:
  title: Polishing in progress
  detail: This is an early LLM-written draft, published to gather feedback
  variant: polishing
translation:
  source: documents/vol3-standard-library/containers/primer/30-b-tree-and-disk.md
  source_hash: b2b754712d3e3092ac9041b132e9c6bcbc30de790b429f8ccd6a8e5c97e02297
  translated_at: '2026-12-29T06:35:06+00:00'
  engine: anthropic
  token_count: 1744
---

# B-Trees and Disks

[Binary Search Trees: Why Order Has to Live on a Tree](12-binary-search-tree.md) grows a tree in memory: each node is a small struct, you follow pointers along, and one lookup takes a few steps to a few dozen. On disk, following one pointer is a random read, and a few milliseconds is enough time to run millions of comparisons in memory. The height of the tree turns straight into the number of disk reads; a binary tree of thirty levels means thirty disk reads. The B-tree Bayer and McCreight gave us between 1970 and 1972 <RefLink :id="1" preview="Bayer, McCreight, Organization and Maintenance of Large Ordered Indexes, 1972" /> stuffs a page into one node and brings the tree down to three or five levels. Let's start from how a disk behaves and see how many children fit in one page.

## How long does one disk read take?

Look at how a disk behaves: unlike memory, it can't fetch by the byte. A mechanical hard drive reads by sector, the operating system groups those sectors into pages, and the usual page is 4 KiB. One random read has to move the head to the target and then wait for the platter to come around; a few milliseconds is normal. One memory access is tens of nanoseconds, and the two differ by a factor of a hundred thousand. An index on disk has to save random reads; the number of CPU comparisons is not the big item. One node costs one read, so however many levels the tree has is how many disk reads one key lookup takes.

We fix the B-tree structure according to that constraint. Each node in the tree corresponds to one page, holding a batch of sorted keys and the child pointers between those keys. m child pointers paired with m-1 keys is the largest amount that fits; the upper bound on children comes from dividing the page size by the bytes of a single entry. To keep nodes from being too empty, a non-root node must hold at least half its maximum number of children. Each level of the tree hands the key ranges it separates down to the next level, and a lookup walks down from the root, doing a binary search or a linear comparison inside each node.

## How many children fit in one page?

Let's get the byte math straight. A node has a fixed header, and our program reserves 16 bytes for it, followed by m pointers and m-1 keys. Write the page size as P, the pointer size as Q, and the key size as K; the maximum number of children m satisfies:

```text
P >= 16 + m * Q + (m - 1) * K
m <= (P - 16 + K) / (Q + K)
```

Let's plug both 4 KiB and 16 KiB pages and keys from 4 to 16 bytes into the formula, counting pointers as 8 bytes. height counts levels, with the root as level 1. The shortest height assumes every node is full and each level uses the maximum number of children; the most crowded height assumes every node is full and each level below uses the minimum number of children. Let's see how many levels apart the two bounds are:

```terminal
$ g++ -std=c++23 -O2 code/examples/vol3/primer_30_btree_disk.cpp -o /tmp/primer_30_btree_disk && /tmp/primer_30_btree_disk
页大小  key 大小  指针大小  最多键数  最多孩子  最挤孩子  装 10 亿键的最矮高度  最挤高度
  4096        4        8        339        340        170                  4                4
  4096        8        8        254        255        128                  4                5
  4096       16        8        169        170         85                  5                5
 16384        4        8       1363       1364        682                  3                4
 16384        8        8       1022       1023        512                  3                4
 16384       16        8        681        682        341                  4                4
```

Let's read the first row. With a 4 KiB page and 4-byte keys, one node holds 339 keys and 340 children, and half the children is 170. For a billion keys, the root can fan out 340 ways, the second level multiplies by 170, the third by 170 again, and the fourth level is enough. In the second row the key becomes 8 bytes, the child limit drops to 255, and the most crowded case needs five levels. In the third row the key becomes 16 bytes, a page only holds 169 keys, and both the shortest and the most crowded case land on five levels. Change the page from 4 KiB to 16 KiB and the child count quadruples; the billion-key tree gets one level shorter.

Look at these numbers and the advantage of B-trees on disk becomes clear. A binary tree over a billion keys is about 30 levels tall, so one key lookup follows 30 random reads. A B-tree over the same billion keys is around five levels, and five disk reads get you to the leaf. The price of a shorter tree is more keys to compare inside each node: a 4 KiB page holds over three hundred keys, so a binary search takes eight or nine steps. Eight or nine memory comparisons are only tens of nanoseconds, compared with the few milliseconds of one more disk read, and the trade is worth it. Insertion and deletion in a B-tree are no small matter either: a full node splits, and a node left too empty after deletion merges. These maintenance operations fill a whole chapter in the classic textbooks.

<StructureTrace kind="page" />

## B-trees and B+ trees

In the implementations we run into, many structures are called B+ trees; the difference is where the data sits. A B-tree's records can sit at any level, so a lookup may hit at an intermediate level. A B+ tree puts all records in the leaves, internal nodes keep only the routing keys and child pointers, and all leaves are chained in order by pointers. Internal nodes save the value field, so the same page fits more children and the tree is shorter. With the leaves chained in a linked list, a range query can walk forward from one leaf without going back to the root to look up again. Clustered indexes in databases and directory trees in filesystems commonly take the shape of B+ trees.

We wrote about the years, the conferences, and the paper titles in the origin of B-trees, [Red-Black Trees and B-Trees: Bayer's Two Papers](22-history-red-black-b-tree.md). It mentions that Bayer and McCreight's paper said the index sits on disk or drum because memory can't hold it <RefLink :id="1" preview="Bayer, McCreight, Organization and Maintenance of Large Ordered Indexes, 1972" />; this article turns that into a byte count. The red-black tree is the binary version of a B-tree: the coloring rules compress a multiway tree into a binary tree, and the multiple keys in a node become multiple levels on the tree, at the cost of the height climbing back to logarithmic. A B-tree skips that conversion and lets a node fill a whole page.

## Wrapping up and what's next

At article thirty, the three blocks — data structures, origins, and principles — are all complete. The in-memory shape of arrays, linked lists, stacks and queues, deque, hash tables, search trees, red-black trees, and heaps; the origin articles wrote down their years and authors; the principles articles filled in, with measurements and formulas, the places that had only described the phenomenon. This series links back to [the vol3 container guide](../index.md), which also has deep dives on containers and a quick reference table for choosing; we left a table summarizing the mechanisms in [How to Choose: Wrapping Up with One Table](16-how-to-choose.md).

<OnlineCompilerDemo
  title="B-tree node capacity and billion-key tree height"
  source-path="code/examples/vol3/primer_30_btree_disk.cpp"
  description="For 4 KiB and 16 KiB pages with 4- to 16-byte keys, computes the maximum keys per node, the maximum children, and the shortest and most crowded tree heights for a billion keys. The table header, header bytes, and pointer size can be changed in the source."
  allow-run
/>

For a look at how array layout affects cache use in memory, read [Why building a heap is linear, and why it still feeds on the cache](29-linear-time-heapify.md) alongside this article.

<ReferenceCard title="References">
  <ReferenceItem
    :id="1"
    author="R. Bayer, E. M. McCreight"
    title="Organization and Maintenance of Large Ordered Indexes"
    publisher="Acta Informatica"
    :year="1972"
    chapter="1(3):173–189"
    url="https://doi.org/10.1007/BF00288683"
  />
</ReferenceCard>
