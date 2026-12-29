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
reading_time_minutes: 8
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
  source_hash: c515c4ee9b4c047436f5c25511ed460337b8253ded1c1fad1d93add9ef798aa3
  translated_at: '2026-12-29T06:41:33+00:00'
  engine: anthropic
  token_count: 3836
---

# Why flat containers exist: from red-black tree node chasing to binary search on a contiguous array

I think the quickest way to answer that question is to look at the addresses:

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

Compare the two sets of numbers. In `map` the addresses of adjacent values are 0x30 apart, which is 48 bytes; the space in between is the node's own overhead, the three pointers and color bits drawn in [Deep Dive into map and set](../06-map-set-deep-dive.md), unrelated to the data you stored. In `flat_map` the three value addresses sit right next to each other, one `int` is four bytes, and the whole array is 12 bytes. cppreference describes `std::flat_map` the same way <RefLink :id="1" preview="cppreference, std::flat_map" />: it's a container adaptor wrapping two underlying containers. The array holding the keys is sorted, the value for each key sits at the same index in the value array, and the two arrays always have the same number of elements. Our `sizeof` measurements match that structure too:

```terminal
$ g++ -std=c++23 -o sizes sizes.cpp && ./sizes
sizeof flat_map<int,int>=48 map<int,int>=48 flat_set<int>=24 set<int>=48
```

An empty object has `sizeof` 48 for both, and that number doesn't show the difference — I hadn't expected the empty objects to be the same size either. The difference shows up once elements are in: every extra element in `map` adds a heap node, which on this machine takes 48 bytes, while `flat_map` only adds the key and value themselves into the arrays. So a node container pays per element, a contiguous array pays once per container; the smaller and more numerous the elements, the wider the ratio gets.

> The numbers on the `sizeof` line above can change with the compiler or machine. Look at the trend rather than memorizing 48 as a constant.

## How memory moves during lookup: jumping on a tree, binary search on an array

Now back to the question from the start: how many times does one `find` touch memory?

In a red-black tree, finding a key means following a pointer to a new node on every comparison. We already saw that the nodes are scattered. As elements grow, the number of nodes a lookup visits grows with the tree height; every node is allocated separately on the heap and none are adjacent, so a CPU cache line (the smallest unit the CPU moves data from memory, usually 64 bytes) can't hold many of them. The comparison count is still O(log n), but behind each comparison there is very likely a cache miss. Let's see how flat containers reduce that constant factor.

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

The search stops after three steps, at indices 4, 6, and 5. Notice that indices 4 and 5 are only one `int` apart, so they're likely to share a cache line. The nodes visited in two consecutive tree comparisons come with no such guarantee. The standard requires logarithmic complexity for `flat_map::find`, just as it does for `map` <RefLink :id="4" preview="cppreference, std::flat_map::find" />. So we don't count on making fewer comparisons. We save time fetching the data after each one.

We can count the comparisons too. How far apart are the two containers? Let's give each one a counting comparator, insert 1024 elements, call `find` for every key, and record the worst case:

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
    (void)tree.find(n);  // A missing key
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

So why did we get these numbers? The number of comparisons in a red-black tree depends on its height. Inserting 1024 elements in order with libstdc++ gave us a worst case of 19 comparisons. Binary search halves the range at each comparison. log₂1024 is 10, and the worst case we measured on this machine was 12. That count tells us only how many comparisons we made. For cache hits and timings, see [Why lookup is fast](03-why-lookup-is-fast.md).

<StructureTrace kind="lookup" />

## The costs: insertion and deletion move elements, and iterators go invalid with them

Contiguous storage comes at a price. Let's look at the two costs in turn. Insert an element in the middle of a sorted array and everything after it shifts back one slot. Erasing an element shifts the rest forward. The standard is explicit: `insert` takes time linear in `size()` <RefLink :id="2" preview="cppreference, std::flat_map::insert" />, and so does `erase` <RefLink :id="3" preview="cppreference, std::flat_map::erase" />. In `map`, insertion and deletion take logarithmic time.

The move experiment doesn't run in this article; [Why insertion and deletion are slow](04-why-insert-is-slow.md) will re-measure the address changes before and after insertion. This cost scales with the number of elements: put a million elements in and insert one at the front, and that's a million moves, whereas `map` doesn't touch any other node at all.

Invalidation rules follow the storage. `map`'s elements live in their own nodes, so inserting other keys doesn't move this node; pointers, references, and iterators taken before an insertion still work afterwards. That's what the invalidation section in [Deep Dive into map and set](../06-map-set-deep-dive.md) says: insertion invalidates no existing iterator, and deletion invalidates only the one deleted. `flat_map` doesn't get that: an insertion usually invalidates every iterator and reference, and deletion invalidates the deletion point and everything after it; I've put cppreference's wording and the details in [Why insertion and deletion are slow](04-why-insert-is-slow.md). If you carry over `std::map` habits — keep a reference to an element while traversing, then change the value through it later — on `flat_map` that's undefined behavior.

::: warning
I need to make two points. The linear cost is heavier when the elements are non-trivial types like `std::string`, because the moves go through move construction or move assignment rather than a block `memcpy`. If your usage interleaves lookups and insertions, `map`'s logarithmic insertion and deletion is very likely the better fit; don't switch over just because lookup is fast. And once we take a reference or iterator from `flat_map`, if any insertion happens in between, treat all of them as invalid.
:::

## When to choose it

At this point the costs and benefits are both on the table, so I'll list the selection criteria for you to check against your own situation one by one:

- Data built once and queried many times: config tables, error-code-to-message maps, enum-to-name maps. This kind of data is loaded at startup and afterwards only needs `find` and traversal; the linear insertion cost is paid once here.
- The element count stays small. At this scale, most of the savings come from avoiding per-element node overhead and allocations, as we saw in the `sizeof` and address measurements above.
- No code holds a long-lived reference or iterator to an element.
- Memory-tight places, like looking up a few thousand entries on an embedded board. The tens of bytes of node overhead saved per element can be counted on a small board.

Conversely, in these cases I'd suggest staying with `map`: frequent insertion and deletion at runtime, especially when the element type is expensive to move. An external structure keeps pointers or references to elements for a long time. Or you need node handles and `extract` to move nodes between containers — we covered that in [Deep Dive into map and set](../06-map-set-deep-dive.md); flat versions have no node handles, and [Where flat_map differs from map](07-flat-map-vs-map-differences.md) measures that.

There's one more boundary: if you want unordered constant amortized lookup, then what you want is `unordered_map`. Flat containers keep the ordered traversal and `lower_bound` abilities of associative containers, which `unordered_map` doesn't have; the two have separate use cases to begin with.

## Meet the four containers

The four templates in this series are `flat_map`, `flat_set`, `flat_multimap`, and `flat_multiset`. They live in the `<flat_map>` and `<flat_set>` headers and all joined the standard in C++23. The proposal for `flat_map` was P0429 <RefLink :id="5" preview="Zach Laine, A Standard flat_map, P0429R9, 2022" />, and the one for `flat_set` was P1222 <RefLink :id="6" preview="Zach Laine, A Standard flat_set, P1222R4, 2022" />. `flat_set` stores only keys. `flat_multimap` and `flat_multiset` allow duplicate keys. The standard defines feature-test macros so the compiler can report at compile time whether it implements a particular feature. The macro value encodes the year and month of the revision, so 202511L in the output below means November 2025. Here's what we get with libstdc++ on this machine:

```terminal
$ printf '#include <flat_map>\n' > v.cpp && g++ -std=c++23 -dM -E v.cpp | grep __cpp_lib_flat_map
#define __cpp_lib_flat_map 202511L
```

For cache measurements and lookup timings, see [Why lookup is fast](03-why-lookup-is-fast.md). [How to use flat containers](05-four-flat-containers-usage.md) shows how to declare all four containers, load data in batches with the `sorted_unique` tag and `insert_range`, and use `equal_range` and `count` with the multi versions.

<ReferenceCard title="References">
  <ReferenceItem
    :id="1"
    author="cppreference.com"
    title="std::flat_map"
    publisher="cppreference.com"
    chapter="Container adaptor layout and member types"
    url="https://en.cppreference.com/w/cpp/container/flat_map"
  />
  <ReferenceItem
    :id="2"
    author="cppreference.com"
    title="std::flat_map::insert"
    publisher="cppreference.com"
    chapter="Linear complexity and iterator invalidation"
    url="https://en.cppreference.com/w/cpp/container/flat_map/insert"
  />
  <ReferenceItem
    :id="3"
    author="cppreference.com"
    title="std::flat_map::erase"
    publisher="cppreference.com"
    chapter="Linear complexity and range of invalidation"
    url="https://en.cppreference.com/w/cpp/container/flat_map/erase"
  />
  <ReferenceItem
    :id="4"
    author="cppreference.com"
    title="std::flat_map::find"
    publisher="cppreference.com"
    chapter="Logarithmic complexity"
    url="https://en.cppreference.com/w/cpp/container/flat_map/find"
  />
  <ReferenceItem
    :id="5"
    author="Zach Laine"
    title="A Standard flat_map (P0429R9)"
    publisher="WG21"
    :year="2022"
    chapter="Final wording adopted for C++23, with revision history in section 0.1"
    url="https://www.open-std.org/jtc1/sc22/wg21/docs/papers/2022/p0429r9.pdf"
  />
  <ReferenceItem
    :id="6"
    author="Zach Laine"
    title="A Standard flat_set (P1222R4)"
    publisher="WG21"
    :year="2022"
    chapter="The flat_set proposal"
    url="https://www.open-std.org/jtc1/sc22/wg21/docs/papers/2022/p1222r4.pdf"
  />
</ReferenceCard>
