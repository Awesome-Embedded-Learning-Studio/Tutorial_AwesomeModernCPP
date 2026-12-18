---
title: "Cache Lines, Prefetch, and Locality"
description: "Part 24 of the data structures primer. Why arrays beat linked lists — start from how the CPU moves memory a line at a time: a cache line is usually 64 bytes, spatial locality lets sequential access use the whole line, the hardware prefetcher can guess the next step, and pointer chasing and random indexing break both. A dependent-chain experiment measures a latency staircase from 1.2 ns to 115 ns, and a three-way comparison on two million ints gives the times for sequential reads, sequential list reads, and random reads."
chapter: 7
order: 24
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
  - "Dynamic Arrays: A Block of Memory That Moves House"
  - "Three Costs: No Subscript, Cache, Pointer Overhead"
related:
  - "Cuckoo Hashing"
  - "Why Heapify Is Linear, and Why It Still Eats Cache"
cpp_standard: [11]
current_status:
  title: Polishing in progress
  detail: This is an early LLM-written draft, published to gather feedback
  variant: polishing
translation:
  source: documents/vol3-standard-library/containers/primer/24-cache-line-prefetch-locality.md
  source_hash: d457ce44dce7534be39f9c3b251563c9174edfbe998dde86f3e1a55747e55d52
  translated_at: '2026-12-18T08:40:00+00:00'
  engine: deepseek-flash
  token_count: 2196
---

# Cache Lines, Prefetch, and Locality

[Three Costs: No Subscript, Cache, Pointer Overhead](04-linked-list-three-costs.md) measured the times for linked lists and arrays; back then we lumped the difference under the word "cache" and didn't ask further. Why is reading an array fast, why is walking linked-list nodes one by one slow, and why does the same array slow down once you shuffle its access order? The answers all lie in how the CPU talks to memory. This article lays out three things: cache lines, prefetch, and locality.

## The CPU moves memory a line at a time

Let's look at how much the CPU actually fetches when it reads one byte. Memory is cut into equal-size blocks, and one block is called a cache line; on common x86-64 processors a line is 64 bytes. When the CPU reads a variable, the machine pulls the whole line containing it into cache: read one 4-byte int and the other 60 bytes come along. Writes are the same; change one byte and the whole line has to be in cache. On this machine, `getconf LEVEL1_DCACHE_LINESIZE` gives 64, and the C++17 standard constant `std::hardware_destructive_interference_size` also gives 64; we didn't hard-code a number, we only report what the machine says.

The cache hierarchy is built at that same granularity. L1 near the core is small and fast; moving outward, L2 and L3 get bigger and slower layer by layer, with main memory at the outside. We measure latency with a dependent chain, growing the working set from small to large and watching how long each access waits:

```terminal
$ g++ -std=c++23 -O2 code/examples/vol3/primer_24_cache_locality.cpp -o /tmp/primer_24_cache_locality && /tmp/primer_24_cache_locality
== 实验一：工作集与一次依赖访问的延迟 ==
  N=    1024     1.21 ns/次访问
  N=    8192     1.22 ns/次访问
  N=   65536     2.87 ns/次访问
  N= 1048576     9.72 ns/次访问
  N=16777216   115.00 ns/次访问

== 实验二：两百万个 int，三种走法 ==
  vector 顺序读                0.41 ms
  list 顺序读                  1.81 ms
  vector 随机读                1.08 ms

sink=2000001000000
```

Let's read the output above a section at a time. A thousand ints is 4 KiB, fits entirely in L1, and one access takes 1.21 ns. By eight megabytes the working set spills out of L3, and latency jumps by more than eighty times. In the experiment, each node in the dependent chain points to a random next index; the accesses depend on each other, so the CPU can't compute ahead and can only wait. The numbers vary by machine; the order of magnitude and the trend of the jump are visible on every platform.

## Spatial locality: using the whole line

Reading an array in order is the cache's favorite way to work. When you read `v[0]`, the cache line brings `v[0]` through `v[15]` in with it, and the next fifteen accesses all land in L1. We mentally count during the experiment: in one pass of `sum += v[i]`, only one memory access is triggered per sixteen elements. A linked list gets no such bargain: every node has its own address, nodes are strung together by pointers, and after reading one node you have to wait for the next address to be computed. Every hop lands on a different line, so most of the space in the line goes to waste.

A linked list has another hidden cost: the node itself is bigger than the element. Compare the footprint of two million ints: the array takes 8 MB, while each `std::list<int>` node carries two extra pointers, so the whole list takes tens of MB, and for the same number of accesses it moves several times as many bytes. The `list 顺序读` line at 1.81 ms versus `vector 顺序读` at 0.41 ms loses on both counts: one is a line change per node, and the other is the larger total byte count.

## Prefetch: the hardware guesses what you'll read next

Sequential access has one more source of speed: the hardware prefetcher. When the CPU sees you touch adjacent addresses in a run, it actively pulls the following lines into cache ahead of time, so by the time you read them the data has arrived and the wait is hidden inside computation. Pointer chasing and random indexing fail that condition: the next address isn't known until the current node is finished, the prefetcher can't guess it, and the CPU has to wait for memory again and again. Experiment 1 deliberately blocks the route; that's why the dependent-chain figure climbs to 115 ns.

Sequential array reads at 0.41 ms and random array reads at 1.08 ms make the difference clear. Random reads use the same array with not one extra byte, but consecutive accesses jump around, each may hit a line that hasn't been fetched, and the prefetcher can't help. If you write `for (int i : perm) s += data[i]`, `perm` is sequential but `data[i]` is random, and the compiler can't compute the addresses ahead for you either.

## How cache lines shape container design

When we choose a container, we look at its layout. `std::vector` packs same-type elements side by side, subscript access has no pointer hop, and addresses increase monotonically during traversal, so both the hardware prefetcher and spatial locality can be used. `std::list` wraps each element in a node, each node allocated separately on the heap, and traversal degrades into serial pointer chasing. `std::deque` keeps an array shape inside each block and only changes pointers when crossing blocks; it's a compromise.

Multithreading runs into another side. Suppose two threads each modify their own variable; if the variables fall on the same cache line, the two cores have to fight back and forth over write ownership of that line, and false sharing can slow things down a lot. The `std::hardware_destructive_interference_size` that C++17 gives is the alignment constant for this, letting two hot variables sit far enough apart. The details of concurrency have a dedicated article in vol5; this one only points you to where it is.

## What's next

These cache habits don't only affect reading arrays; they come up again and again later. A hash table turns a key into a subscript, and which bucket the subscript lands in and how the buckets line up bring us back to the lines and prefetch in this article. The next article, [Universal Hashing and Hash DoS](25-universal-hashing-and-dos.md), looks at how a hash function everyone can compute can be deliberately made to produce a pile of collisions, dragging the average case into the worst case.

<OnlineCompilerDemo
  title="Cache Line Experiments: Working-Set Latency and Three Traversal Orders"
  source-path="code/examples/vol3/primer_24_cache_locality.cpp"
  description="A dependent chain on the same machine measures access latency as the working set grows from small to large; the second experiment compares sequential vector reads, sequential list reads, and random vector reads. Timing numbers vary by machine; the order of magnitude and the ratios stay the same."
  allow-run
/>

## References

- [cppreference: std::hardware_destructive_interference_size](https://en.cppreference.com/w/cpp/thread/hardware_destructive_interference_size): the minimum spacing needed to avoid false sharing, available since C++17, with the value determined by the implementation
- Online example for this article: `code/examples/vol3/primer_24_cache_locality.cpp`, working-set latency and three traversal orders
- Previous article in this series: [Three Costs: No Subscript, Cache, Pointer Overhead](04-linked-list-three-costs.md): the first round of measured comparison between arrays and linked lists
