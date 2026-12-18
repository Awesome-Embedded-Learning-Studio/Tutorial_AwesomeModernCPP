---
title: "Why flat container lookup is fast: how many memory trips one find makes"
description: "The previous article counted comparisons for map versus flat_map; this one digs a layer deeper to see how memory moves behind each comparison. I measured cache counters for the two containers on 1 million keys with perf, measured lookup and traversal time with <chrono>, translated two passages from the P0429 author about find and traversal, and checked a small program against the three invariants P0429R6 wrote into the standard."
chapter: 7
order: 3
tags:
  - host
  - cpp-modern
  - intermediate
  - 容器
  - map
difficulty: intermediate
platform: host
reading_time_minutes: 10
prerequisites:
  - "Deep Dive into map and set: Red-Black Trees, Heterogeneous Lookup, and Node Handles"
  - "Why flat containers exist: from red-black tree node chasing to binary search on a contiguous array"
related:
  - "Why insertion and deletion in flat containers are slow: the price of moving one element"
  - "New Standard Containers: flat_map, inplace_vector, and mdspan"
cpp_standard: [23]
contributors:
  - github: Charliechen114514
    roles: [author, maintain]
    note:
      zh: "文章撰写与长期维护"
      en: "Article writing and ongoing maintenance"
translation:
  source: documents/vol3-standard-library/containers/flat-containers/03-why-lookup-is-fast.md
  source_hash: 4c1f5452ad11ffb90d1fdef104d0de02ab95402514f8213dd5a290c5efc57707
  translated_at: '2026-12-18T08:40:00+00:00'
  engine: deepseek-flash
  token_count: 3753
---

# Why flat container lookup is fast: how many memory trips one find makes

In [the previous article](02-why-flat-containers.md) we counted comparisons: for the worst key among 1024 elements, `std::map` makes 19 comparisons while `std::flat_map` needs only 12 binary-search comparisons. But the comparison count is only half the story. The other half hides behind each comparison: to fetch the key being compared, the CPU has to make a trip to memory. Tree nodes are scattered around the heap, so a trip very likely goes outside the cache; a binary search over an array touches adjacent positions, so most trips stay in cache. This article opens up that other half: I measure cache counters with `perf`, measure lookup and traversal time with `<chrono>`, and translate two of the author's judgments for you, landing on the three invariants P0429R6 wrote into the standard. The experiments are a batch of small programs on my own machine, not pasted in full here; as long as the trends line up, that's enough.

## Cache lines: the memory trip behind one comparison

Modern CPUs move data from memory in a minimum unit called a cache line, 64 bytes on this machine; even if you only want one byte, the hardware drags over a whole line. When a program accesses neighboring addresses within a short time, the line fetched on the first access is still in cache on the second one; this is spatial locality, and a hardware prefetcher also pulls later lines in early based on the access pattern. `flat_map`'s key array is contiguous memory. Although the indices a binary search visits jump from step to step, the gap between consecutive indices shrinks quickly as the range halves, so mid-range indices often fall into the same cache line. In the address experiment in the previous article, 0x586f098c20f4 and 0x586f098c20f8 were only four bytes apart, and adjacent elements shared a cache line; we already saw that once in the previous article's output. `map` gets no such treatment: every node is allocated separately, and the previous article measured a 48-byte gap between adjacent nodes. The addresses look close, but that closeness is a coincidence of this one little stretch of heap. Once there are more elements, the nodes scatter across the whole heap, and there's no guarantee that two adjacent comparisons land in the same cache line.

Words alone are no good, so I measured both containers with `perf`. `perf` is the performance counting tool that comes with Linux: it gets a program to report the numbers on the CPU's hardware counters. Both containers hold 1 million `int` keys; I shuffled the search order and called `find` once for every key. The counters I measured are cache references, last-level cache misses, and L1 data cache misses, corresponding to `cache-references`, `cache-misses`, and `L1-dcache-load-misses` in the output. The last-level cache is the tier of the cache hierarchy farthest from the CPU, and the largest. The `:u` after a counter name in the output means only user-mode events are counted; `seconds user` and `seconds sys` are the time the program spent in user mode and kernel mode, and the program's own `sink=` is the running sum of lookup results, there to stop the compiler from optimizing the whole lookup loop away as dead code:

```terminal
$ perf stat -e cache-references,cache-misses,L1-dcache-load-misses ./find_map
sink=499999500000

 Performance counter stats for './find_map':

        66,331,311      cache-references:u
        16,300,301      cache-misses:u
        50,596,352      L1-dcache-load-misses:u

       0.736454890 seconds time elapsed

       0.719748000 seconds user
       0.011995000 seconds sys
```

```terminal
$ perf stat -e cache-references,cache-misses,L1-dcache-load-misses ./find_flat
sink=499999500000

 Performance counter stats for './find_flat':

        44,037,880      cache-references:u
        14,912,078      cache-misses:u
        35,607,600      L1-dcache-load-misses:u

       0.110547722 seconds time elapsed

       0.110592000 seconds user
       0.000000000 seconds sys
```

> Counts and timings change with the machine and the compiler version. What I care about is the trend, not these particular numbers.

Let's put the three counters side by side. The L1 data cache miss gap is the most obvious: `map`'s 50.6 million against `flat_map`'s 35.6 million, with `map` about 40% higher. That is the direct consequence of nodes being scattered across the heap: every comparison on the tree touches a piece of memory that most likely isn't in L1 cache. Last-level cache misses are closer on the two sides, 16.0 million against 14.9 million, which says the bulk of the gap happens in the L1 cache right next to the CPU. The gap in total wall time is harsher still, 0.74 s against 0.11 s, more than six times; the cache counters explain part of it, and we'll look at the rest in the next section.

## Binary search's branches: the predictor can't help

There's another layer beyond the cache; let's go through it layer by layer. The CPU pipeline wants the direction of each conditional branch to be guessed correctly, because a correct guess lets it prepare the following instructions in advance. Whether binary search goes left or right depends on the key being compared, and the key distribution offers the predictor no pattern to learn, so binary search's branch-prediction hit rate is naturally low. Tree lookup is restricted in the same way, and on top of that it compares more often and every comparison costs more in memory, so it loses on both counts. I looked at the assembly: the descending loop of libstdc++'s `std::map::find` is still a conditional jump, while on the binary search side whether and how the compiler rewrites the branch varies by implementation, so we won't measure the branch layer on its own.

The proposal author has something to say about this, and I dug up the original words for you. In section 2.3 of P0429R0, after pasting the find benchmark chart, he wrote that performance of find is the interesting part. He adds half a sentence more: results differ strikingly across platforms, the original wording being "strikingly different". In other words, this constant is heavily influenced by the implementation and the hardware.

Then I measured the trend. With 1024 keys, each container looks up every key 1000 times, timed with `<chrono>`'s `steady_clock`; the results are summed into `sum` and printed at the end so the compiler can't optimize the whole loop away as dead code. Five runs in a row:

```terminal
$ ./time_find
== run 1 ==
map find      3764 us
flat_map find 3147 us
sink=1047552000
== run 2 ==
map find      3613 us
flat_map find 3075 us
sink=1047552000
== run 3 ==
map find      4577 us
flat_map find 3207 us
sink=1047552000
== run 4 ==
map find      3787 us
flat_map find 3336 us
sink=1047552000
== run 5 ==
map find      3553 us
flat_map find 3267 us
sink=1047552000
```

`flat_map` is faster in all five runs, by an amount that floats within about 30%. The trend is stable, but don't treat the margin as a constant: when the table is small enough to fit in cache, the gap shrinks to around 10%; once the table grows too large for the cache, the gap opens up, and in the 1-million-key `perf` experiment above it had already opened to sixfold. For the part the previous section didn't finish explaining, I'm inclined to put it down to the randomness of node memory access: the taller the tree, the more pointers one `find` follows, and any of them may be outside the cache.

## Traversal is where the biggest win is

With lookup's logarithmic advantage covered, the author thinks the bigger dividend is in traversal. At the start of section 2.5 of P0429R0 he writes that for a contiguous-storage version, traversal is much cheaper; traversing any node-based associative container is slower than the flattened version, and for traversal-heavy code that may be the deciding runtime consideration. We already have the reasoning ready: traversing a contiguous array in order is the access pattern hardware prefetchers love most; line after line is pulled in and each element costs almost nothing extra, while traversing a red-black tree means hopping around the whole tree in inorder. Each hop is one uncertain memory access.

I measured it as the author described. Both containers hold 1 million elements; I traverse them in order, sum the values into `sum`, and stop the timer at the end. Again, five runs in a row:

```terminal
$ ./time_iter
== run 1 ==
map iterate      3635 us
flat_map iterate 191 us
sink=999999000000
== run 2 ==
map iterate      3525 us
flat_map iterate 201 us
sink=999999000000
== run 3 ==
map iterate      3400 us
flat_map iterate 191 us
sink=999999000000
== run 4 ==
map iterate      4061 us
flat_map iterate 196 us
sink=999999000000
== run 5 ==
map iterate      3479 us
flat_map iterate 189 us
sink=999999000000
```

No suspense here: all five runs land around 18x. `map` needs a bit over three milliseconds to walk 1 million elements, while `flat_map` needs about 0.2 ms. Compare the two ways of walking and it's clear: traversing a contiguous array in order lets the prefetcher fetch the data trip after trip, while inorder traversal of a red-black tree has to hop back and forth through the whole tree. Lookup gains depend on cache size and key distribution; traversal gains are almost handed over by the storage layout itself. As long as traversal and sequential scans make up the bulk of your work, `flat_map`'s advantage here is far steadier than its lookup advantage.

## Three invariants: how the standard ties the two arrays together

Almost done with speed; let's go back and look at what the standard requires of `flat_map`. Paragraph 4 of section 21.6.8 in P0429R6 lists the three invariants it must maintain, which I translate one by one. First, it holds the same number of keys and values. Second, the keys are sorted according to the comparator. Third, the value at offset o in the value container is the one associated with the key at offset o in the key container. The first two describe each array on its own; the third ties the two arrays together, so one index points at the same key-value pair on both sides. These clauses were polished by the Library Evolution Working Group (LEWG) and the Library Working Group (LWG) all the way into C++23; [the history article](01-history-of-flat-containers.md) covered what each of the two groups handles.

Invariants sound abstract, but at bottom they are two blocks of contiguous memory. I wrote a small program that prints the `data()` addresses and `size()` of the `keys()` and `values()` views, then prints the key-value pair at each index:

<OnlineCompilerDemo
  title="Verifying the three invariants of flat_map's two arrays"
  source-path="code/examples/vol3/flat-containers/03_invariants.cpp"
  description="It prints the starting addresses and element counts of the key and value containers, then prints the key-value pairing index by index. Same count, each container contiguous, and the same index matching the same key and value: all three invariants can be checked against the output. Addresses change on every run."
  run-options="-O2 -std=c++23"
  allow-run
>

```cpp
#include <cstdio>
#include <flat_map>

int main()
{
    std::flat_map<int, int> flat{{1, 10}, {2, 20}, {3, 30}};
    std::printf("键容器   data=%p size=%zu\n", (void*)flat.keys().data(), flat.keys().size());
    std::printf("值容器   data=%p size=%zu\n", (void*)flat.values().data(), flat.values().size());
    for (std::size_t o = 0; o < flat.keys().size(); ++o)
        std::printf("偏移 %zu：键 %d 值 %d\n", o, flat.keys()[o], flat.values()[o]);
}
```

</OnlineCompilerDemo>

```terminal
$ ./invariants
键容器   data=0x55ad10956040 size=3
值容器   data=0x55ad10956060 size=3
偏移 0：键 1 值 10
偏移 1：键 2 值 20
偏移 2：键 3 值 30
```

Both `size()` values are 3, matching the first invariant: same count. The addresses differ by 0x20, the two arrays are each contiguous, and the keys run in ascending order, matching the second. Offset 0 is key 1 paired with value 10, offset 1 is key 2 paired with value 20, matching the third. The `keys()` and `values()` you get in code are views over the two arrays. The standard only requires the count, the order, and the pairing to line up; how an implementation arranges cache lines for lookup is its own business.

## What's next

The gains and evidence on the lookup side are all laid out. The price of contiguous storage is on the other side: insertion and deletion have to move elements. In [the next article](04-why-insert-is-slow.md) we measure the cost of those moves and see exactly what one moved element costs.

## References

- [std::flat_map: cppreference](https://en.cppreference.com/w/cpp/container/flat_map), the container adaptor structure and the `keys()` and `values()` views
- [std::flat_map::find: cppreference](https://en.cppreference.com/w/cpp/container/flat_map/find), logarithmic complexity
- [std::map::find: cppreference](https://en.cppreference.com/w/cpp/container/map/find), logarithmic complexity
- [P0429: the flat_map proposal, wg21](https://wg21.link/p0429)
- [P0429R0: A Standard flat_map, benchmark discussion of find and traversal](https://www.open-std.org/jtc1/sc22/wg21/docs/papers/2016/p0429r0.pdf)
- [P0429R6: A Standard flat_map, the three invariants in section 21.6.8](https://www.open-std.org/jtc1/sc22/wg21/docs/papers/2019/p0429r6.pdf)
- [C++23 compiler support table: cppreference](https://cppreference.net/cpp/compiler_support/23.html)
