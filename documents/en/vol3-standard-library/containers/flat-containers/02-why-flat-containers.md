---
title: "Why flat containers exist: from red-black tree node chasing to binary search on a contiguous array"
description: "Each std::map element lives in its own node on the heap, so lookup jumps from node to node. C++23's flat_map puts keys and values into two separate sorted contiguous arrays and switches lookup to binary search. This article is the overview for the series: it measures the element addresses and find comparison counts of both, and walks through the structure, benefits, and costs of flat containers. The measurements for insert and erase moves, caching, and timing come in later articles."
chapter: 7
order: 2
tags:
  - host
  - cpp-modern
  - intermediate
  - 容器
  - map
difficulty: intermediate
platform: host
reading_time_minutes: 17
prerequisites:
  - "Deep Dive into map and set: Red-Black Trees, Heterogeneous Lookup, and Node Handles"
  - "New Standard Containers: flat_map, inplace_vector, and mdspan"
related:
  - "Deep Dive into map and set: Red-Black Trees, Heterogeneous Lookup, and Node Handles"
  - "New Standard Containers: flat_map, inplace_vector, and mdspan"
  - "How to use flat containers: flat_map, flat_set, and the multi versions"
cpp_standard: [23]
contributors:
  - github: Charliechen114514
    roles: [author, maintain]
    note:
      zh: "文章撰写与长期维护"
      en: "Article writing and ongoing maintenance"
translation:
  source: documents/vol3-standard-library/containers/flat-containers/02-why-flat-containers.md
  source_hash: 768168b75f32b210d0060b139af9f76c80e8631f5cbfe83e2a1d81cb34e811cf
  translated_at: '2026-12-18T08:40:00+00:00'
  engine: deepseek-flash
  token_count: 4693
---

# Why flat containers exist: from red-black tree node chasing to binary search on a contiguous array

[Deep Dive into map and set](../06-map-set-deep-dive.md) opened up the innards of `std::map`: it's a red-black tree, each element gets its own `new`ed node, the node holds the key-value pair, and three pointers hang it on the tree. That time I covered tree balancing and why iterators stay stable, but I didn't stop to count how many memory jumps one `find` makes. This article starts from that question and lays out flat containers as they stand now. I'll use an address experiment to show you where the elements of `map` and `flat_map` live, run a raw binary search over an array, and only sketch the costs here. [The previous article](01-history-of-flat-containers.md) covered where this way of storing things came from, and the details are in the following articles: [Why lookup is fast](03-why-lookup-is-fast.md) unfolds the cache and timing measurements, [Why insertion and deletion are slow](04-why-insert-is-slow.md) re-measures the moves, and [How to use flat containers](05-four-flat-containers-usage.md) covers the day-to-day use of the four containers.

On compiler support I'll keep it to one sentence. `<flat_map>` is available from GCC 15, libc++ 20, and MSVC STL 19.51; `<flat_set>` is likewise in GCC 15 and MSVC STL 19.51, while libc++ waits until 21. For specifics, see [cppreference's C++23 compiler support page](https://cppreference.net/cpp/compiler_support/23.html).

## A look at addresses: where map's elements live and where flat_map's live

Let's print the address of every value in both containers. Both hold three elements `{1, 10}`, `{2, 20}`, `{3, 30}`:

<OnlineCompilerDemo
  title="Printing the address of every value in map and flat_map"
  source-path="code/examples/vol3/flat-containers/02_addr.cpp"
  description="After running, compare the two groups of addresses. Adjacent values in map are 48 bytes apart, with the node's structural overhead in between; flat_map's values sit back to back, 4 bytes apart, and the end of the output prints the start address of the key array and the value array. Addresses change on every run."
  run-options="-std=c++23"
  allow-run
>

```cpp
#include <cstdio>
#include <flat_map>
#include <map>

int main()
{
    std::map<int, int> tree{{1, 10}, {2, 20}, {3, 30}};
    std::flat_map<int, int> flat{{1, 10}, {2, 20}, {3, 30}};

    for (auto& [k, v] : tree) std::printf("map      key=%d 值的地址=%p\n", k, (void*)&v);
    for (auto kv : flat) std::printf("flat_map key=%d 值的地址=%p\n", kv.first, (void*)&kv.second);
    std::printf("flat_map 键数组首地址=%p 值数组首地址=%p\n", (void*)flat.keys().data(),
                (void*)flat.values().data());
}
```

</OnlineCompilerDemo>

```terminal
$ ./addr
map      key=1 值的地址=0x586f098c2044
map      key=2 值的地址=0x586f098c2074
map      key=3 值的地址=0x586f098c20a4
flat_map key=1 值的地址=0x586f098c20f0
flat_map key=2 值的地址=0x586f098c20f4
flat_map key=3 值的地址=0x586f098c20f8
flat_map 键数组首地址=0x586f098c20d0 值数组首地址=0x586f098c20f0
```

Compare the two sets of numbers. In `map` the addresses of adjacent values are 0x30 apart, which is 48 bytes; the space in between is the node's own overhead, the three pointers and color bits drawn in [Deep Dive into map and set](../06-map-set-deep-dive.md), unrelated to the data you stored. In `flat_map` the three value addresses sit right next to each other, one `int` is four bytes, and the whole array is 12 bytes. cppreference's [`std::flat_map` page](https://en.cppreference.com/w/cpp/container/flat_map) describes the structure the same way: it's a container adaptor wrapping two underlying containers. The array holding the keys is sorted, the value for each key sits at the same index in the value array, and the two arrays always have the same number of elements. The `sizeof` measured on this machine matches that structure too:

```terminal
$ g++ -std=c++23 -o sizes sizes.cpp && ./sizes
sizeof flat_map<int,int>=48 map<int,int>=48 flat_set<int>=24 set<int>=48
```

An empty object has `sizeof` 48 for both, and that number doesn't show the difference — I hadn't expected the empty objects to be the same size either. The difference shows up once elements are in: every extra element in `map` adds a heap node, which on this machine takes 48 bytes, while `flat_map` only adds the key and value themselves into the arrays. So a node container pays per element, a contiguous array pays once per container; the smaller and more numerous the elements, the wider the ratio gets.

> The `sizeof` line above comes from a local run; the numbers change with a different compiler or machine. I'm looking at the trend, so don't memorize 48 as a constant.

## How memory moves during lookup: jumping on a tree, binary search on an array

Now back to the question from the start: how many times does one `find` touch memory?

In a red-black tree, finding a key means following a pointer to a new node on every comparison. We already saw that the nodes are scattered. As elements grow, the number of nodes a lookup visits grows with the tree height; every node is allocated separately on the heap and none are adjacent, so a CPU cache line (the smallest unit the CPU moves data from memory, usually 64 bytes) can't hold many of them. The comparison count is still O(log n), but behind each comparison there is very likely a cache miss. [The new standard containers article](../10-new-containers-cpp23-26.md) calls this cache-unfriendly behavior eating into the constant factor, and next we'll see how flat containers push that constant down.

`flat_map`'s approach is to flatten the tree: sort the keys into one contiguous array and switch lookup to binary search. I'll write a raw binary search and print the index it looks at each time, so you can see how it moves over the array. The keys are 1 through 8, and we're looking for 6:

<OnlineCompilerDemo
  title="Hand-written binary search that prints each index it looks at"
  source-path="code/examples/vol3/flat-containers/02_probe.cpp"
  description="Looking for 6 among the sorted keys 1 through 8; after running you'll see the binary search takes three steps, with indices 4, 6, 5, and stops at index 5."
  run-options="-std=c++23"
  allow-run
>

```cpp
#include <cstdio>
#include <vector>

int main()
{
    std::vector<int> keys{1, 2, 3, 4, 5, 6, 7, 8};
    int key = 6;
    std::size_t lo = 0, hi = keys.size();
    while (lo < hi) {
        std::size_t mid = lo + (hi - lo) / 2;
        std::printf("看下标 %zu（键 %d）\n", mid, keys[mid]);
        if (keys[mid] < key) lo = mid + 1;
        else hi = mid;
    }
    std::printf("停在下标 %zu，键是 %d\n", lo, keys[lo]);
}
```

</OnlineCompilerDemo>

```terminal
$ ./probe
看下标 4（键 5）
看下标 6（键 7）
看下标 5（键 6）
停在下标 5，键是 6
```

Three steps and it stops; the indices are 4, 6, 5. What's interesting here is that indices 4 and 5 are one `int` apart, so they're very likely in the same cache line, while two adjacent comparisons on a tree come with no such guarantee. The standard requires `flat_map::find` to be logarithmic, the same as `map`; you can look it up on the find page linked under references at the end. So we don't expect fewer comparisons; what we save is the time to fetch the data after each comparison.

But how much do the comparison counts actually differ? I measured that too while I was at it. The setup is to give each container a counting comparator, store 1024 elements, `find` every key, and record the worst case:

<OnlineCompilerDemo
  title="Counting the worst-case comparisons of find"
  source-path="code/examples/vol3/flat-containers/02_cmp.cpp"
  description="Give each container a counting comparator, store 1024 elements, and look up every key. The output shows the worst-case comparison counts for map and flat_map, then separately the counts for looking up a key that doesn't exist."
  run-options="-std=c++23"
  allow-run
>

```cpp
#include <cstdio>
#include <flat_map>
#include <map>

long tree_count = 0;
long flat_count = 0;
struct TreeLess {
    bool operator()(int a, int b) const { ++tree_count; return a < b; }
};
struct FlatLess {
    bool operator()(int a, int b) const { ++flat_count; return a < b; }
};

int main()
{
    constexpr int n = 1024;
    std::map<int, int, TreeLess> tree;
    std::flat_map<int, int, FlatLess> flat;
    for (int i = 0; i < n; ++i) {
        tree.emplace(i, i);
        flat.emplace(i, i);
    }

    long worst_tree = 0, worst_flat = 0;
    for (int key = 0; key < n; ++key) {
        tree_count = flat_count = 0;
        (void)tree.find(key);
        (void)flat.find(key);
        if (tree_count > worst_tree) worst_tree = tree_count;
        if (flat_count > worst_flat) worst_flat = flat_count;
    }
    std::printf("1024 个元素，find 最坏比较次数：map=%ld flat_map=%ld\n", worst_tree, worst_flat);

    tree_count = flat_count = 0;
    (void)tree.find(n);  // 不存在的键
    (void)flat.find(n);
    std::printf("查一个不存在的键：map=%ld flat_map=%ld\n", tree_count, flat_count);
}
```

</OnlineCompilerDemo>

```terminal
$ ./cmp
1024 个元素，find 最坏比较次数：map=19 flat_map=12
查一个不存在的键：map=18 flat_map=10
```

This difference is real in my measurements: comparisons in a red-black tree follow the tree height, and with 1024 elements inserted in order on libstdc++ the worst case reached 19 comparisons. Binary search halves the range on every comparison; log₂1024 is 10, and on this machine the worst case was 12. The count only answers the question of comparison count; cache hits and real timing are in [Why lookup is fast](03-why-lookup-is-fast.md). The flat_map series in volume 9 has another set of measurements, [Testing and performance comparison](../../../vol9-open-source-project-learn/chrome/03_flat_map/full/03-6-flat-map-testing-and-perf.md), which weighs `std::map` alongside `absl::btree_map` (the B-tree version of the map in Google's open source Abseil library); what it measures is a teaching flat_map written along the design lines of Chromium's base library (repo path `//base`), and the teaching version stores pairs in one array while the standard library splits keys and values into two arrays.

## The costs: insertion and deletion move elements, and iterators go invalid with them

A contiguous array isn't free, and I'll split the cost into two parts. Inserting an element in the middle of a sorted array means every element after it shifts one slot back, and deletion shifts the other way. The standard is blunt about this: cppreference's [`flat_map::insert` page](https://en.cppreference.com/w/cpp/container/flat_map/insert) gives a complexity linear in `size()`, and the [`erase` page](https://en.cppreference.com/w/cpp/container/flat_map/erase) also says linear in `size()` in the usual case. `map`'s insertion and deletion are logarithmic.

The move experiment doesn't run in this article; [Why insertion and deletion are slow](04-why-insert-is-slow.md) will re-measure the address changes before and after insertion. This cost scales with the number of elements: put a million elements in and insert one at the front, and that's a million moves, whereas `map` doesn't touch any other node at all.

Invalidation rules follow the storage. `map`'s elements live in their own nodes, so inserting other keys doesn't move this node; pointers, references, and iterators taken before an insertion still work afterwards. That's what the invalidation section in [Deep Dive into map and set](../06-map-set-deep-dive.md) says: insertion invalidates no existing iterator, and deletion invalidates only the one deleted. `flat_map` doesn't get that: an insertion usually invalidates every iterator and reference, and deletion invalidates the deletion point and everything after it; I've put cppreference's wording and the details in [Why insertion and deletion are slow](04-why-insert-is-slow.md). If you carry over `std::map` habits — keep a reference to an element while traversing, then change the value through it later — on `flat_map` that's undefined behavior.

::: warning
I need to make two points. The linear cost is heavier when the elements are non-trivial types like `std::string`, because the moves go through move construction or move assignment rather than a block `memcpy`. If your usage interleaves lookups and insertions, `map`'s logarithmic insertion and deletion is very likely the better fit; don't switch over just because lookup is fast. And once we take a reference or iterator from `flat_map`, if any insertion happens in between, treat all of them as invalid.
:::

## When to choose it

At this point the costs and benefits are both on the table, so I'll list the selection criteria for you to check against your own situation one by one:

- Data built once and queried many times: config tables, error-code-to-message maps, enum-to-name maps. This kind of data is loaded at startup and afterwards only needs `find` and traversal; the linear insertion cost is paid once here.
- The element count stays small. The volume 9 measurements give small N as the reason the constant factor dominates and zero-allocation wins big — that is, the per-element saving of node overhead and allocation count. By its data, the cache benefit has to wait for larger N, or for keys to become heavier to compare like `std::string`. Its conclusion is that flat_map wins at small N, and std::map overtakes when N is large and there are many writes; where exactly the line falls depends on your element size and machine.
- No code holds a long-lived reference or iterator to an element.
- Memory-tight places, like looking up a few thousand entries on an embedded board. The tens of bytes of node overhead saved per element can be counted on a small board.

Conversely, in these cases I'd suggest staying with `map`: frequent insertion and deletion at runtime, especially when the element type is expensive to move. An external structure keeps pointers or references to elements for a long time. Or you need node handles and `extract` to move nodes between containers — we covered that in [Deep Dive into map and set](../06-map-set-deep-dive.md); flat versions have no node handles, and [Where flat_map differs from map](07-flat-map-vs-map-differences.md) measures that.

There's one more boundary: if you want unordered constant amortized lookup, then what you want is `unordered_map`. Flat containers keep the ordered traversal and `lower_bound` abilities of associative containers, which `unordered_map` doesn't have; the two have separate use cases to begin with.

## Meet the four containers

`flat_map`, `flat_set`, `flat_multimap`, and `flat_multiset` are four templates, in the headers `<flat_map>` and `<flat_set>` respectively; all are standard as of C++23. The proposal for `flat_map` is [P0429](https://wg21.link/p0429), and for `flat_set` it's [P1222](https://wg21.link/p1222); this little series is about them. `flat_set` has only keys; `flat_multimap` and `flat_multiset` allow duplicate keys. Feature test macros are macros the standard defines per feature so the compiler can report at compile time whether a feature is implemented; the macro's value is a version number encoded as year and month, so the 202511L in the output below is the November 2025 version. On libstdc++ here these are their feature test macros:

```terminal
$ printf '#include <flat_map>\n' > v.cpp && g++ -std=c++23 -dM -E v.cpp | grep __cpp_lib_flat_map
#define __cpp_lib_flat_map 202511L
```

> While writing this I tried `flat_set`'s `reserve()` and it didn't compile under libstdc++, reporting `has no member named 'reserve'`. I later found what the standard says: the `flat_map` proposal P0429 removed `reserve` and `capacity` from the interface in revision R1, and `flat_set`'s proposal P1222 has no `reserve` or `capacity` either. The revision record is P0429R9 under references at the end, and the removal is detailed in [Why they're built as adaptors](08-why-container-adaptor.md).

For the cache and timing measurements on the lookup side, see [Why lookup is fast](03-why-lookup-is-fast.md). How to declare the four containers, how to pour in data in batches with the `sorted_unique` tag and `insert_range`, and how the multi versions' `equal_range` and `count` work are all in [How to use flat containers](05-four-flat-containers-usage.md).

## References

- [std::flat_map: cppreference](https://en.cppreference.com/w/cpp/container/flat_map), structure description and member types
- [std::flat_map::insert: cppreference](https://en.cppreference.com/w/cpp/container/flat_map/insert), linear complexity and iterator invalidation
- [std::flat_map::erase: cppreference](https://en.cppreference.com/w/cpp/container/flat_map/erase), linear complexity and invalidation range
- [std::flat_map::find: cppreference](https://en.cppreference.com/w/cpp/container/flat_map/find), logarithmic complexity
- [P0429: the flat_map proposal, wg21](https://wg21.link/p0429)
- [P0429R9: A Standard flat_map revision record, open-std](https://www.open-std.org/jtc1/sc22/wg21/docs/papers/2022/p0429r9.pdf)
- [P1222: the flat_set proposal, wg21](https://wg21.link/p1222)
- [C++23 compiler support table: cppreference](https://cppreference.net/cpp/compiler_support/23.html)
