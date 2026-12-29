---
title: "How to Choose: Wrapping Up with One Table"
description: "Part 16 wraps up the data structures primer. We collect the trade-offs from the earlier articles in an eight-row table, then use a decision chart to pick a structure for the job. We measure four tasks on five structures with 100,000 ints, taking the median of five runs each, to see where performance differs by orders of magnitude and where any choice will do. The standard library complexity reference and decision tree are in this volume's container selection guide."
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
  - "Heap: A Complete Binary Tree in an Array"
  - "Red-Black Tree: Five Properties"
related:
  - "Container Selection Guide: Picking the Right One by Operations, Memory, and Invalidation Rules"
  - "Hash Functions: Turning a Key into an Index"
cpp_standard: [11]
current_status:
  title: Polishing in progress
  detail: This is an early LLM-written draft, published to gather feedback
  variant: polishing
translation:
  source: documents/vol3-standard-library/containers/primer/16-how-to-choose.md
  source_hash: 0e761f9a22ac49bc5df3eb2ad838b3a023c5622b55142607b52ffafa6de229b5
  translated_at: '2026-12-29T06:41:17+00:00'
  engine: anthropic
  token_count: 2805
---

# How to Choose: Wrapping Up with One Table

[Heap: A Complete Binary Tree in an Array](15-heap.md) left us with a question. We've seen arrays, linked lists, stacks and queues, ring buffers, deque, hash tables, search trees, red-black trees, and heaps. Each serves a different purpose, so which should we pick for the queries we have in mind? We won't introduce any new structures here. Instead, we'll collect the trade-offs from the previous articles in one eight-row table, then use measurements to see where the differences are a factor of a few and where they're orders of magnitude apart.

## Eight Trades Merged into One Table

After reading the fifteen articles, each structure left one sentence in its own piece about what it gave up for what. We gather them back into one place and get the table below. The complexity numbers for each item all came with sources when the earlier articles cited cppreference; this article does not copy them out again — follow the last column back to check.

| Structure | Trade-off | Counterpart in the standard library | Article that covered it |
|---|---|---|---|
| Dynamic array | One-step random access and cache-friendly traversal. Inserting or erasing in the middle shifts the elements that follow, and a full array has to move when it grows. | `std::vector` | [Dynamic Arrays: A Block of Memory That Moves House](01-dynamic-array.md) |
| Linked list | Insertions and deletions just rewire pointers, and each node keeps its address throughout its lifetime. We give up indexing, pay a cache penalty, and store extra pointers per node. | `std::list`, `std::forward_list` | [Three Costs: No Subscript, Cache, Pointer Overhead](04-linked-list-three-costs.md) |
| Stack and queue | A narrower interface makes their behavior predictable. Neither has its own memory layout, and a stack can use the end of an array. | `std::stack`, `std::queue` | [Stacks and Queues: Arrays with a Narrowed Interface](06-stack-and-queue.md) |
| Ring buffer | Enqueuing and dequeuing never shift elements. Capacity is fixed, so we need to know how much space we'll need in advance. | No direct counterpart in the standard library | [Ring Buffer: An Array That Wraps Around](07-ring-buffer.md) |
| deque | Constant-time insertion and deletion at either end, indexed access, and room to grow as needed. The object is larger than a vector, and insertion and deletion in the middle still take linear time. | `std::deque` | [deque's Chunked Layout](08-deque-blocks.md) |
| Hash table | Lookup takes constant time on average, but insertion order is lost and a rehash invalidates every iterator. | `std::unordered_map`, `std::unordered_set` | [Load Factor and Rehash](11-load-factor-and-rehash.md) |
| Search tree | Searching one level at a time lets us keep the keys in order. Lookup takes logarithmic time, and each node stores an extra color bit or height. | `std::map`, `std::set` | [Binary Search Trees: Why Order Has to Live on a Tree](12-binary-search-tree.md), [Rotation: Straightening a Leaning Tree](13-rotation-avl.md), [Red-Black Tree: Five Properties](14-red-black-tree.md) |
| Heap | Tracks only the minimum or maximum. Push and pop take logarithmic time. The entire complete binary tree fits in an array without pointers. | `std::priority_queue` | [Heap: A Complete Binary Tree in an Array](15-heap.md) |

Read that stack-and-queue row carefully: they are interfaces, and underneath they still stand on an array or a linked list — that is the judgment established in [Stacks and Queues: Arrays with a Narrowed Interface](06-stack-and-queue.md). This article does not repeat standard-library material; this volume's [Container Selection Guide: Picking the Right One by Operations, Memory, and Invalidation Rules](../01-container-selection-guide.md) has a per-operation complexity cheat sheet, an iterator-invalidation cheat sheet, and a selection decision tree whose leaves are standard-library containers. When you reach the step of choosing a container, go look there. This article handles the layer below that: what each data structure manages and what it costs.

## Start from the Job in Your Hands

The table is used backwards; holding it, you have to think in reverse. We suggest you do not weigh the eight structures one by one but start from the job: is the job in hand lookup by index, searching by value, or just the extreme value? Once you recognize the job correctly, the cells in the table will circle the answer for you.

The two diagrams are used in succession. This article's diagram takes you to the data structure; from there you go into the decision tree in this volume's [Container Selection Guide: Picking the Right One by Operations, Memory, and Invalidation Rules](../01-container-selection-guide.md) to pick the standard-library container. The ring buffer has no counterpart, so if the standard library cannot give it to you, write one by hand — [Ring Buffer: An Array That Wraps Around](07-ring-buffer.md) has a worked-out version.

![Six jobs, one path each, with data structures at the leaves](./asset/16-how-to-choose/choose-by-job.drawio)

Where each of the six paths leads, we will take in turn. Lookup by index: dynamic array. Walking through in order: also lands on a dynamic array — the cache travels straight along; what it feels like to walk nodes scattered across dynamic memory (that memory is also called the heap, and it is not the same thing as the heap structure in the summary table) was measured in [Three Costs: No Subscript, Cache, Pointer Overhead](04-linked-list-three-costs.md). Only work that requires node addresses to stay fixed falls to the linked list, and [Address Stability and splice](05-stable-address-and-splice.md) explains the benefit it buys. Search by value: hash table, with [Hash Functions: Turning a Key into an Index](09-hash-function.md) as the entry point; if after the search you still need to walk in order, you have to switch to a search tree. Take the extreme value: heap. In and out at one end: stack. In and out at both ends: deque, and if the capacity can be fixed, fall back to a ring buffer.

If you cannot remember all six paths, remembering one way of asking is enough: how does the data in your hands come in, how is it looked up, and does order have to be kept after the lookup? Three questions and you have mostly found the path.

Let's try those questions on a few examples. Say you're writing a small tool that reads an unknown number of lines and processes them once in order. A dynamic array will do, since you never insert or erase in the middle. For a word-frequency counter, all you need is lookup by value and counting. A hash table works well because iteration order doesn't matter. If you're managing a busy set of tasks in memory and always need to pull out the most urgent one, use a heap.

<StructureTrace kind="choose" />

## The Orders of Magnitude Are Measured

The table and diagram point us in the right direction. For actual numbers, we need to run the experiment. Our program takes 100,000 ints from 0 to 99999, shuffles them with `std::mt19937` seeded with 42, and loads them into five structures: vector, deque, list, map, and unordered_map. We run each of four tasks 100,000 times. `std::mt19937` is a pseudorandom number engine from the standard library. Fixing the seed gives us the same shuffle each time so you can reproduce it. Neither map nor unordered_map supports lookup by positional index or insertion and deletion at the front, so those cells read n/a. For each task, we take the median of five consecutive runs.

When you write a timing program there is an opponent you too will meet: the compiler. It sees that the result of the sum is never used, deletes the whole loop, and half the cells in the table from our first run were zero. So every timed return value is accumulated into a checksum and printed at the end; that checksum line in the block is the anti-optimization line. The first two lines of the block are the program checking itself — one checks whether the data it loaded is right, one checks whether lookup by value found every one — and only once both match do the timings after them count. Keep that when you modify the program; the numbers only mean something with it.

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
  title="Four jobs across five structures"
  source-path="code/examples/vol3/primer_16_choose.cpp"
  description="Four jobs over 100,000 ints across five structures, five runs each with the median taken. Run it online and the absolute numbers will not match the block in the text; the ratios will show."
  allow-run
/>

In the lookup-by-index column you can see at a glance how far the list is left behind: array and deque crowd into the same order of magnitude, while the list cell is about five orders of magnitude off. Asking the way takes i steps for step i, so the total distance averaged over indices lands at the halfway point; you have seen what that measures like in [Three Costs: No Subscript, Cache, Pointer Overhead](04-linked-list-three-costs.md), and the measurement matrix confirms it again.

The lookup-by-value column shows the differences most clearly. The hash table is more than three orders of magnitude faster than a linear scan of a vector. A map is about two orders of magnitude slower than the hash table, the price of keeping keys in order. We've seen both mechanisms: [Load Factor and Rehash](11-load-factor-and-rehash.md) covers invalidation in hash tables, and [Binary Search Trees: Why Order Has to Live on a Tree](12-binary-search-tree.md) explains how trees maintain order. Linear scans of deque and vector are in the same order of magnitude. Accessing an element in a deque requires reading the block map before reaching the block, which makes it a little slower, as we measured in [deque's Chunked Layout](08-deque-blocks.md).

The remaining two columns teach us to recognize the other kind of cell. In sequential summation, vector, deque, and list crowd within a small factor of each other — any of them will do — while the map cell is two orders of magnitude off: walking a chain of nodes pays the cache penalty, which [Three Costs: No Subscript, Cache, Pointer Overhead](04-linked-list-three-costs.md) worked out. In head insert/erase, deque and list are in the same order of magnitude; what separates them is whether you need subscripts and whether you need to grow at any time. The vector cell is about three orders of magnitude off — the problem of shifting everything was laid out right at the start of [Dynamic Arrays: A Block of Memory That Moves House](01-dynamic-array.md), and the trade-off between the two was each spread out in [deque's Chunked Layout](08-deque-blocks.md) and [Ring Buffer: An Array That Wraps Around](07-ring-buffer.md). We will not pick for you here.

The use of the two kinds of cells separates accordingly. Cells that differ by orders of magnitude are your reason for choosing a structure; cells where anyone will do, pick whatever feels comfortable.

The matrix measured only four jobs; for items outside those jobs we do not let it speak for them. Inserting in the middle, whether nodes move house, who carries the memory overhead — each article has its own experiment; follow the last column of the summary table back. The table holds the trunk; the branches and leaves are in the fifteen articles.

## Origins Have Their Own Set of Articles

We have read the fifteen articles to the end; what each structure looks like now, and why it is fast or slow, has been spread out. Which year it was invented, by whom, and for what trouble — later articles in this series cover the origins; start with [Resizable Arrays and the Origin of Amortization](17-history-dynamic-array.md).
