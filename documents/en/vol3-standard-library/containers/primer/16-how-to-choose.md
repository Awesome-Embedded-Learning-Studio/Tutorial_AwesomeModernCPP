---
title: "How to Choose: Wrapping Up with One Table"
description: "Part 16 of the data structures primer, and the wrap-up. It merges the trades left by each preceding article into one eight-row summary table, gives a route map that starts from the job in hand, and measures 100,000 ints across five structures on four jobs (g++ 16.2.1 on this machine, five runs each with the median taken) to see which cells differ by orders of magnitude and which cells anyone could win. The standard-library complexity cheat sheet and decision tree live in this volume's container selection guide; this article does not copy them out again."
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
  - "Heaps: A Complete Binary Tree in an Array"
  - "Red-Black Trees: Five Properties"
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
  source_hash: 61b91c52825fdedecc1eb5cca19f60e270be2a7938aa8330051e4f00c7c877f2
  translated_at: '2026-12-18T08:40:00+00:00'
  engine: deepseek-flash
  token_count: 3867
---

# How to Choose: Wrapping Up with One Table

The end of [Heaps: A Complete Binary Tree in an Array](15-heap.md) left the question to this article: we have met arrays, linked lists, stacks and queues, ring buffers, deque, hash tables, search trees, red-black trees, and heaps — each minds its own business, and which one to pick depends on what your queries look like. This article adds no new faces; it wraps up with two things. One is merging the trades left by the preceding articles into one eight-row summary table. The other is a set of measurements that puts into the cells how many times apart each job is, and how many orders of magnitude apart.

## Eight Trades Merged into One Table

After reading the fifteen articles, each structure left one sentence in its own piece about what it gave up for what. We gather them back into one place and get the table below. The complexity numbers for each item all came with sources when the earlier articles cited cppreference; this article does not copy them out again — follow the last column back to check.

| Structure | What it gave up for what | Counterpart in the standard library | Article that covered it |
|---|---|---|---|
| Dynamic array | Random access in one step and a cache that walks straight through, paid for with shifting the back half on middle insert/erase and moving house when full | `std::vector` | [Dynamic Arrays: A Block of Memory That Moves House](01-dynamic-array.md) |
| Linked list | Insert/erase only rewires pointers, and a node lives at the same address from birth to death; the cost is no subscript, a cache penalty, and an extra pointer on every node | `std::list`, `std::forward_list` | [Three Costs: No Subscript, Cache, Pointer Overhead](04-linked-list-three-costs.md) |
| Stack and queue | The stability bought by narrowing the interface; they have no layout of their own, and the stack sits at the tail of an array | `std::stack`, `std::queue` | [Stacks and Queues: Arrays with a Narrowed Interface](06-stack-and-queue.md) |
| Ring buffer | Elements never move a step on enqueue or dequeue; the cost is a fixed capacity, so you have to know in advance how much it holds | No direct counterpart in the standard library | [Ring Buffer: An Array That Goes Round](07-ring-buffer.md) |
| deque | Insert/erase at both ends are constant, subscript access works, and it can grow at any time; the cost is a larger object than vector, and middle insert/erase is still linear | `std::deque` | [deque's Chunked Layout](08-deque-blocks.md) |
| Hash table | Lookup brought down to average constant time; the cost is that it does not remember insertion order at all, and a rehash invalidates every iterator you hold | `std::unordered_map`, `std::unordered_set` | [Load Factor and Rehash](11-load-factor-and-rehash.md) |
| Search tree | Asking the way level by level buys order — lookup is logarithmic — and every node carries an extra color bit or height | `std::map`, `std::set` | [Binary Search Trees: Why Order Grows on a Tree](12-binary-search-tree.md), [Rotations: Straightening a Leaning Tree](13-rotation-avl.md), [Red-Black Trees: Five Properties](14-red-black-tree.md) |
| Heap | Minds only the extreme value, push and pop are logarithmic, and the whole complete binary tree is pressed into an array, saving even the pointers | `std::priority_queue` | [Heaps: A Complete Binary Tree in an Array](15-heap.md) |

Read that stack-and-queue row carefully: they are interfaces, and underneath they still stand on an array or a linked list — that is the judgment established in [Stacks and Queues: Arrays with a Narrowed Interface](06-stack-and-queue.md). This article does not repeat standard-library material; this volume's [Container Selection Guide: Picking the Right One by Operations, Memory, and Invalidation Rules](../01-container-selection-guide.md) has a per-operation complexity cheat sheet, an iterator-invalidation cheat sheet, and a selection decision tree whose leaves are standard-library containers. When you reach the step of choosing a container, go look there. This article handles the layer below that: what each data structure manages and what it costs.

## Start from the Job in Your Hands

The table is used backwards; holding it, you have to think in reverse. We suggest you do not weigh the eight structures one by one but start from the job: is the job in hand lookup by index, searching by value, or just the extreme value? Once you recognize the job correctly, the cells in the table will circle the answer for you.

The two diagrams are used in succession. This article's diagram takes you to the data structure; from there you go into the decision tree in this volume's [Container Selection Guide: Picking the Right One by Operations, Memory, and Invalidation Rules](../01-container-selection-guide.md) to pick the standard-library container. The ring buffer has no counterpart, so if the standard library cannot give it to you, write one by hand — [Ring Buffer: An Array That Goes Round](07-ring-buffer.md) has a worked-out version.

![Six jobs, one path each, with data structures at the leaves](./asset/16-how-to-choose/choose-by-job.drawio)

Where each of the six paths leads, we will take in turn. Lookup by index: dynamic array. Walking through in order: also lands on a dynamic array — the cache travels straight along; what it feels like to walk nodes scattered across dynamic memory (that memory is also called the heap, and it is not the same thing as the heap structure in the summary table) was measured in [Three Costs: No Subscript, Cache, Pointer Overhead](04-linked-list-three-costs.md). Only work that requires node addresses to stay fixed falls to the linked list, and [Address Stability and splice](05-stable-address-and-splice.md) explains the benefit it buys. Search by value: hash table, with [Hash Functions: Turning a Key into an Index](09-hash-function.md) as the entry point; if after the search you still need to walk in order, you have to switch to a search tree. Take the extreme value: heap. In and out at one end: stack. In and out at both ends: deque, and if the capacity can be fixed, fall back to a ring buffer.

If you cannot remember all six paths, remembering one way of asking is enough: how does the data in your hands come in, how is it looked up, and does order have to be kept after the lookup? Three questions and you have mostly found the path.

Let's walk the question through a few scenarios. You write a small tool that reads input of unknown line count and processes the data in order once as it comes in; a dynamic array is enough — middle insert/erase is not something it does at all. You write a word-frequency count; all the program has left is lookup by value and counting, and the hash table catches it; that the traversal comes out in a scrambled order does not matter. If what you are writing is the busiest task in memory and you need to pull out the most urgent one at any moment, the heap is waiting there.

## The Orders of Magnitude Are Measured

The table and the diagram give direction; the numbers have to be run yourself. We wrote the program below: 100,000 ints with values from 0 to 99999, shuffled with `std::mt19937` seed 42 and then filled into five structures — vector, deque, list, map, unordered_map — with each of four jobs done 100,000 times. `std::mt19937` is the standard library's pseudorandom number engine; with the seed fixed it gives the same shuffle every time, so you can rerun it and match. For lookup by index, map and unordered_map have no subscript, and for head insert/erase their corresponding operation does not exist either, so those cells say n/a. Each job was run five times and the median taken, on this machine with g++ 16.2.1, compiled with `-std=c++23 -O2`; the output is pasted verbatim.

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

The lookup-by-value column shows the division of labor best. The hash table cell is more than three orders of magnitude faster than the linearly scanning vector; map is about two orders of magnitude slower than the hash table, and keeping order all the way is the tax it collects. You have read both mechanisms separately: [Load Factor and Rehash](11-load-factor-and-rehash.md) covers the hash table's invalidation, [Binary Search Trees: Why Order Grows on a Tree](12-binary-search-tree.md) covers where the order grows. deque and vector are in the same order of magnitude for linear scans; fetching a value from deque reads the map and then enters the block, so the same cell is a little heavier — [deque's Chunked Layout](08-deque-blocks.md) measured it.

The remaining two columns teach us to recognize the other kind of cell. In sequential summation, vector, deque, and list crowd within a small factor of each other — any of them will do — while the map cell is two orders of magnitude off: walking a chain of nodes pays the cache penalty, which [Three Costs: No Subscript, Cache, Pointer Overhead](04-linked-list-three-costs.md) worked out. In head insert/erase, deque and list are in the same order of magnitude; what separates them is whether you need subscripts and whether you need to grow at any time. The vector cell is about three orders of magnitude off — the problem of shifting everything was laid out right at the start of [Dynamic Arrays: A Block of Memory That Moves House](01-dynamic-array.md), and the trade-off between the two was each spread out in [deque's Chunked Layout](08-deque-blocks.md) and [Ring Buffer: An Array That Goes Round](07-ring-buffer.md). We will not pick for you here.

The use of the two kinds of cells separates accordingly. Cells that differ by orders of magnitude are your reason for choosing a structure; cells where anyone will do, pick whatever feels comfortable.

The matrix measured only four jobs; for items outside those jobs we do not let it speak for them. Inserting in the middle, whether nodes move house, who carries the memory overhead — each article has its own experiment; follow the last column of the summary table back. The table holds the trunk; the branches and leaves are in the fifteen articles.

## Origins Have Their Own Set of Articles

We have read the fifteen articles to the end; what each structure looks like now, and why it is fast or slow, has been spread out. Which year it was invented, by whom, and for what trouble — later articles in this series cover the origins; start with [Resizable Arrays and the Origin of Amortization](17-history-dynamic-array.md).

## Reference Resources

- [cppreference: std::vector](https://en.cppreference.com/w/cpp/container/vector) and [std::deque](https://en.cppreference.com/w/cpp/container/deque): the rows for random access and insert/erase at both ends
- [cppreference: std::list](https://en.cppreference.com/w/cpp/container/list) and [std::forward_list](https://en.cppreference.com/w/cpp/container/forward_list): the row for insert/erase at a given position
- [cppreference: std::map](https://en.cppreference.com/w/cpp/container/map) and [std::unordered_map](https://en.cppreference.com/w/cpp/container/unordered_map): the row for logarithmic lookup versus average constant time
- [cppreference: std::make_heap](https://en.cppreference.com/w/cpp/algorithm/make_heap), [std::push_heap](https://en.cppreference.com/w/cpp/algorithm/push_heap), [std::pop_heap](https://en.cppreference.com/w/cpp/algorithm/pop_heap): the complexity rows for the three heap operations
- This article's online example: `code/examples/vol3/primer_16_choose.cpp` — the whole measurement matrix runs in one program, and its output matches the block above verbatim
- The previous article in this series, [Heaps: A Complete Binary Tree in an Array](15-heap.md): the three heap algorithms and where `std::priority_queue` comes from are there
