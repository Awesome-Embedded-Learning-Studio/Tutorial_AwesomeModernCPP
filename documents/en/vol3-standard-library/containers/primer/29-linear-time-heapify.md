---
title: "Why building a heap is linear, and why it still feeds on the cache"
description: "Part 29 of the data structures primer. Sifting down one node at a time from the last non-leaf, there are at most n/2^(h+1) nodes of height h, each sifts down at most h steps, and the sum converges to O(n). A simulation from N = 1,000 to 10,000,000 measures comparisons steady at 1.88N, while log₂N grows from 10 to 23 without pulling the ratio up. The second half looks at how the heap's complete binary tree layout puts a parent and its children in the same cache line, and why the first few levels hardly touch memory bandwidth."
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
  - "Heap: A Complete Binary Tree in an Array"
  - "Cache lines, prefetching, and locality"
related:
  - "How to Choose: One Table to Finish"
  - "Heap: Williams and Floyd's 1964"
cpp_standard: [11]
current_status:
  title: Polishing in progress
  detail: This is an early LLM-written draft, published to gather feedback
  variant: polishing
translation:
  source: documents/vol3-standard-library/containers/primer/29-linear-time-heapify.md
  source_hash: 06026ec48b92e7589764f632eda50705550acbdf380ec6afe0412449fac0539d
  translated_at: '2026-12-29T06:35:06+00:00'
  engine: anthropic
  token_count: 1844
---

# Why building a heap is linear, and why it still feeds on the cache

[Heap: A Complete Binary Tree in an Array](15-heap.md) measured the gap between `std::make_heap` and repeated `push_heap`: on ascending input the former does a tenth of the work, and on descending input the roles reverse. That article said only that `make_heap` is linear, without opening up where the linearity comes from. That one-at-a-time insertion is O(n log n) is easy to grasp: each sift-up climbs at most the height of the tree, so inserting n times naturally multiplies by log n. Building a heap walks once from the back toward the front; the node count looks the same, yet the cost drops to O(n). Let's write out the sum, then check it against a program across several orders of magnitude.

## Sifting down from the last non-leaf

Consider a numeric array, already in the shape of a complete binary tree: the left child of index i is 2i+1 and the right child is 2i+2. Nodes from index n/2 onward have no children and are therefore already valid heaps. Building a heap only works on the first half, walking from node n/2−1 toward 0, sifting each node down once until it no longer violates the constraint that a parent is not smaller than its children. After this one pass, the array we hold is a valid max-heap.

To ask why this saves work compared with repeated insertion, we have to count how much each node does. A node of height h sifts down at most h steps. In a complete binary tree there are at most n/2^(h+1) nodes of height h; multiply and sum over h:

```text
总步数 <= sum(h = 0..log n) h * n / 2^(h+1)
        = n/2 * sum(h = 0..log n) h / 2^h
        <= n/2 * 2
        = n
```

Let's see how the sum converges. h/2^h falls fast as h grows: 0 at h=0, 0.5 at h=1, 0.5 at h=2, 0.375 at h=3, and ever smaller after that, with the infinite series summing to exactly 2. The upper bound hides a constant 2, and each step of sift-down may compare twice, so the constant picks up another factor of a few. In order of magnitude this is n to the first power, not n times log n. Looking at it layer by layer is more intuitive: the bottom layer holds half the nodes and, at height zero, doesn't move at all; the next layer up holds a quarter and moves down at most one level. Most of the total work lands on the few nodes in the upper layers.

<StructureTrace kind="heapify" />

## Even ten million elements only cost a constant factor more

Let's check this derivation against a program. It generates shuffled arrays with a fixed random seed, runs n from one thousand to ten million once each, and counts the comparisons made during sift-down:

```terminal
$ g++ -std=c++23 -O2 code/examples/vol3/primer_29_heapify_linear.cpp -o /tmp/primer_29_heapify_linear && /tmp/primer_29_heapify_linear
N=    1000 比较       1876 次，比较/N = 1.88，log2(N)=10.0
N=   10000 比较      18886 次，比较/N = 1.89，log2(N)=13.3
N=  100000 比较     188261 次，比较/N = 1.88，log2(N)=16.6
N= 1000000 比较    1880911 次，比较/N = 1.88，log2(N)=19.9
N=10000000 比较   18813839 次，比较/N = 1.88，log2(N)=23.3
```

Let's read it line by line. n grows from one thousand to ten million, a factor of ten thousand, while comparisons divided by n stays around 1.88, barely moving. The log₂n on the right grows from 10.0 to 23.3; if building a heap were n log n, the ratio should have more than doubled along with it. It didn't, so the linear claim holds up in the program. The 1.88 constant is even lower than the theoretical 2, because the half of the nodes at height zero never enter the loop, and the theoretical bound counted comparisons per step generously.

cppreference's `std::make_heap` page <RefLink :id="1" preview="cppreference, std::make_heap" /> states the complexity as "At most 3N comparisons using operator<", where N is the range length. The standard gives a worst-case upper bound; our handwritten version measures lower, at the same order of magnitude. Of the two 1964 original papers, Floyd's Treesort 3 <RefLink :id="2" preview="Floyd, 1964, CACM 7(12):701" /> gives heap-building code that is exactly the bottom-up sift-down approach; its origin is in [Heap: Williams and Floyd's 1964](23-history-heap.md) and isn't repeated here.

## Where the heap feeds on the cache

The cache windfall mentioned in the second half of the title comes from the array layout. The heap presses a complete binary tree into an array in level order; the two children of node i sit at 2i+1 and 2i+2, next to each other. One step of sift-down compares three values — parent, left child, right child — and the three indices are one layer apart, often landing in the same cache line or a few lines apart. Once the CPU has fetched a line, the bytes the next comparison needs are already at hand.

A pointer tree, by contrast, can't take this shortcut. Nodes are allocated separately on the heap, the left and right children each hold a pointer, and after reading one node you chase two addresses, with every step possibly jumping to a new cache line. As the heap's sift-down path goes down one level, the index roughly doubles; in the first half of the array the distance between levels is small, so the nodes in the upper layers mostly stay in cache. What really has to touch memory is the bottom few layers, where nodes are numerous and each node's height is small; many nodes sift down only one or two steps and stop, and they read few bytes.

Putting it together, the O(n) of heap building comes from the distribution of node heights: most nodes are near the leaves and need very little adjustment, while the lower layers are both numerous and cheap. The array layout bunches those adjustments into neighboring addresses, with the parent and children to inspect at each layer packed close together, so a fetched cache line serves several accesses. Replace it with a pointer tree and the same bottom-up repair has to chase pointers, with nodes scattered about, and the cheap layers get dragged down by memory latency too. The measured matrix in the selection article, [How to Choose: One Table to Finish](16-how-to-choose.md), has a row for exactly what's measured here, which you can read alongside.

## What comes next

A heap keeps all its data in memory, its nodes are small, and a single page can hold several levels of the whole tree; an index on disk faces a different kind of cost. One random read from disk takes milliseconds, a read from memory only tens of nanoseconds, so an index has to be organized by pages: one node fills a page, spreading out to many children and keeping the number of levels down. The next article, [B-trees and disk](30-b-tree-and-disk.md), works out how page size, key size, and pointer size determine the height of a B-tree, then checks how many disk reads a billion keys take.

<OnlineCompilerDemo
  title="Measured comparison counts for heap building across sizes"
  source-path="code/examples/vol3/primer_29_heapify_linear.cpp"
  description="Generates shuffled arrays for N from one thousand to ten million, builds a max-heap by bottom-up sift-down, counts comparisons, and prints the ratio of comparisons to N."
  allow-run
/>

<ReferenceCard title="References">
  <ReferenceItem
    :id="1"
    author="cppreference.com"
    title="std::make_heap"
    publisher="cppreference.com"
    chapter="Complexity bound: “At most 3N comparisons using operator<”"
    url="https://en.cppreference.com/w/cpp/algorithm/make_heap"
  />
  <ReferenceItem
    :id="2"
    author="Robert W. Floyd"
    title="Algorithm 245: Treesort 3"
    publisher="Communications of the ACM"
    :year="1964"
    chapter="7(12):701, December 1964"
    url="https://doi.org/10.1145/355588.365103"
  />
</ReferenceCard>
