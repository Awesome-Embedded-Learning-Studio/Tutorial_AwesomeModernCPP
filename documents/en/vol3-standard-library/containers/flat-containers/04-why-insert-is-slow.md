---
title: "Why insertion and deletion in flat containers are slow: the price of moving one element"
description: "flat_map's keys and values live in contiguous arrays, so lookup is binary search but insertion and deletion have to shift elements. This article measures where a value's address sits before and after insertion, and lays out the difference between a linear shift, a bulk byte copy, and element-by-element move construction, the effect of noexcept move on performance, why the exception guarantee is weaker than map's, and which equation the sorted_unique tag and insert_range are there for."
chapter: 7
order: 4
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
  - "Why flat container lookup is fast: how many memory trips one find makes"
related:
  - "How to use flat containers: flat_map, flat_set, and the multi versions"
  - "Why flat containers exist: from red-black tree node chasing to binary search on a contiguous array"
cpp_standard: [23]
contributors:
  - github: Charliechen114514
    roles: [author, maintain]
    note:
      zh: "文章撰写与长期维护"
      en: "Article writing and ongoing maintenance"
translation:
  source: documents/vol3-standard-library/containers/flat-containers/04-why-insert-is-slow.md
  source_hash: 04166fea8af91d15d35f92e26be67bf70260b239299ce3790e561281325a8ae8
  translated_at: '2026-12-29T06:41:33+00:00'
  engine: anthropic
  token_count: 3879
---

# Why insertion and deletion in flat containers are slow: the price of moving one element

In [the previous article](03-why-lookup-is-fast.md), we counted how many memory accesses one `find` makes. A sorted contiguous array lets flat containers use cache-friendly binary search. We pay for that layout on insertion and deletion: put an element in the middle of the array and every element after it has to shift. We mentioned this cost in [Why flat containers exist](02-why-flat-containers.md) but saved the experiment for this article. Let's see exactly what moves.

## What a shift looks like: pinned down with addresses

Let's start with a small experiment, looking only at `flat_map`. The container holds three elements, `{1, 10}`, `{2, 20}`, and `{4, 40}`; we record where the value for key 4 lives, insert a key 3 in the middle, and look at the address again:

<OnlineCompilerDemo
  title="Insert a key and see whether the later values' addresses move"
  source-path="code/examples/vol3/flat-containers/04_shift.cpp"
  description="Store three elements and record the address of the value for key 4, then insert key 3 in the middle and check again. When you run it, you'll find the array's first address hasn't moved, but the address of key 4's value has shifted one slot later; at the end it prints all the key-value pairs after insertion. Addresses change from run to run."
  run-options="-O2 -std=c++23"
  allow-run
>

```cpp
#include <cstdio>
#include <flat_map>

int main()
{
    std::flat_map<int, int> flat{{1, 10}, {2, 20}, {4, 40}};

    int* addr4 = &flat.at(4);
    std::printf("插入前：值数组首地址=%p capacity=%zu，key 4 的值地址=%p\n",
                (void*)flat.values().data(), flat.values().capacity(), (void*)addr4);

    flat.insert({3, 30});

    std::printf("插入后：值数组首地址=%p，key 4 的值地址=%p\n", (void*)flat.values().data(),
                (void*)&flat.at(4));
    std::printf("key 4 的值地址变了: %d\n", addr4 == &flat.at(4));
    for (auto kv : flat) std::printf("(%d,%d) ", kv.first, kv.second);
    std::printf("\n");
}
```

</OnlineCompilerDemo>

```terminal
$ ./shift
插入前：值数组首地址=0x587b8c683060 capacity=4，key 4 的值地址=0x587b8c683068
插入后：值数组首地址=0x587b8c683060，key 4 的值地址=0x587b8c68306c
key 4 的值地址变了: 0
(1,10) (2,20) (3,30) (4,40)
```

The array's first address didn't move, and `capacity` is 4, so inserting one element into three doesn't force a reallocation. But the value for key 4 still moved from `...68` to `...6c`, one `int` later. Key 3 belongs at index 2, so the element that was at index 2 and everything after it shift back one slot; that's what the linear cost looks like. The worst case is inserting at the very front: a new element goes into position 0 and the entire array has to move. According to cppreference, `insert` takes time linear in `size()` <RefLink :id="1" preview="cppreference, std::flat_map::insert" />, and `erase` is typically linear too <RefLink :id="2" preview="cppreference, std::flat_map::erase" />. Here we stored only three elements, so shifting one value means moving four bytes. With a million elements, inserting at the front takes a million shifts. The same operation on `map` takes a logarithmic number of steps.

<StructureTrace kind="shift" />

## Moving an int and moving a string take different amounts of work

The elements in the experiment above are two `int`s, so the implementation shifts them byte by byte. When the element is a type that owns a resource, things change. The standard divides types into two kinds, and the criterion is `std::is_trivially_copyable` <RefLink :id="3" preview="cppreference, std::is_trivially_copyable" />. Let's ask the compiler:

<OnlineCompilerDemo
  title="Ask the compiler whether int and string are trivially copyable"
  source-path="code/examples/vol3/flat-containers/04_trivial.cpp"
  description="The program prints two results, 1 for int and 0 for string. Trivially copyable types can be shifted as whole bytes; non-trivial ones can only go through move construction, and that's the line between fast and slow shifts."
  run-options="-std=c++23"
  allow-run
>

```cpp
#include <cstdio>
#include <string>
#include <type_traits>

int main()
{
    std::printf("is_trivially_copyable_v<int>=%d\n", std::is_trivially_copyable_v<int>);
    std::printf("is_trivially_copyable_v<std::string>=%d\n",
                std::is_trivially_copyable_v<std::string>);
}
```

</OnlineCompilerDemo>

```terminal
$ ./trivial
is_trivially_copyable_v<int>=1
is_trivially_copyable_v<std::string>=0
```

`int` is trivially copyable; its memory representation is four bytes, so it can be copied to a new location byte by byte and used as-is. `std::string` is not trivial: it holds a pointer to a character buffer on the heap, and copying those bytes verbatim would leave two objects pointing at the same buffer, which blows up on destruction. So a type that owns a resource can only be shifted by move construction or move assignment, transferring ownership of the heap resource from the old object to the new one, one element at a time, and that can't be fast. The standard doesn't mandate which method an implementation uses, but triviality determines whether a shift can be a bulk byte copy. When we put small, flat types like `{int, int}` in a `flat_map`, shifts are cheap; switch to a `std::string` key and every insertion's shift becomes a chain of move constructions.

## How much does a noexcept move actually buy

There's a point that's easy to miss here: with the same move construction, whether it's marked `noexcept` changes which path the implementation takes. When inserting into the middle of a vector, the standard library's general approach is to use a temporary space as a buffer and move the elements after the insertion point into it; the way it moves is tied to what the container expects the type to do about exceptions. If the type promises that moving won't throw, the implementation can safely move all the way; if a move might throw, then to preserve the strong exception guarantee (if the operation fails, the container has to go back to its state before the operation), the implementation has to copy instead or take some other slow path. When we write a `vector` of `std::string`, that gap is real.

The proposal's author noticed something interesting here. In section 2.5 of P0429R0 <RefLink :id="4" preview="Zach Laine, A Standard flat_map, P0429R0, 2016" />, he reports that a sorted vector of custom structs performed much better in his benchmarks than a `vector<pair<int, int>>`. The apparent reason was that none of the custom type's special member functions could throw (he calls them “nothrow special functions”). Once he defined each of those functions explicitly and marked it as potentially throwing, the two versions performed the same. He tested with MSVC 2015, Clang 3.8 with libc++, and g++ 4.8 with libstdc++, all compilers from 2015 and 2016.

Let's repeat the experiment on this machine. We use two sorted `vector`s, one holding `std::pair<int, int>` and one holding a custom `NothrowPair` whose construction, copy, and move operations are all marked `noexcept`. Starting with both vectors empty, we insert 200,000 elements into each in the same random order. We time the insertions with `<chrono>` and run the test five times:

```terminal
$ g++ -std=c++23 -O2 -o noexcept_bench noexcept_bench.cpp && ./noexcept_bench
第1遍 pair<int,int>=1937ms NothrowPair=1932ms
第2遍 pair<int,int>=1934ms NothrowPair=1903ms
第3遍 pair<int,int>=1911ms NothrowPair=1948ms
第4遍 pair<int,int>=1916ms NothrowPair=1962ms
第5遍 pair<int,int>=1936ms NothrowPair=1909ms
五遍最优：pair<int,int>=1911ms NothrowPair=1903ms
```

Across five runs the two were neck and neck, neither with a stable lead; this machine didn't reproduce the wide gap from the proposal. I think the reason isn't hard to find: the gap the proposers saw depended on the two versions taking different paths. On this machine's libstdc++, moving and move-assigning a `pair<int, int>` already doesn't throw, and we can print it out to check:

<OnlineCompilerDemo
  title="Check whether pair's move operations are marked noexcept"
  source-path="code/examples/vol3/flat-containers/04_noexcept_probe.cpp"
  description="The program prints three 1s: pair's move assignment and move construction don't throw, and the same holds with string members. That explains why NothrowPair didn't show the gap from the proposal in the experiment."
  run-options="-std=c++23"
  allow-run
>

```cpp
#include <cstdio>
#include <string>
#include <type_traits>
#include <utility>

int main()
{
    std::printf("pair<int,int> 移动赋值不抛: %d\n",
                noexcept(std::declval<std::pair<int,int>&>() =
                             std::declval<std::pair<int,int>&&>()));
    std::printf("pair<int,int> 移动构造不抛: %d\n",
                std::is_nothrow_move_constructible_v<std::pair<int,int>>);
    std::printf("pair<string,string> 移动赋值不抛: %d\n",
                noexcept(std::declval<std::pair<std::string,std::string>&>() =
                             std::declval<std::pair<std::string,std::string>&&>()));
}
```

</OnlineCompilerDemo>

```terminal
$ ./noexcept_probe
pair<int,int> 移动赋值不抛: 1
pair<int,int> 移动构造不抛: 1
pair<string,string> 移动赋值不抛: 1
```

All three are 1. `pair`'s move operations derive `noexcept` member by member; an `int` member naturally doesn't throw, and the same goes for a `std::string` member because `string`'s own move constructor is `noexcept`. So on this machine `pair<int, int>` and `NothrowPair` take the same non-throwing path, and the gap never gets a chance to appear. Whether `pair` took that same path on the proposers' compilers, I couldn't verify, so I'll stop there. The takeaway for you is practical: to get shifts onto the fastest path, mark your type's move operations `noexcept` and let the implementation use them.

## A weaker exception guarantee than map

Beyond performance there's a more hidden difference. Section 3.1 of P0429R0 quotes Boost.Container's (the container sub-library in the third-party Boost library) docs on the nine trade-offs between node containers and flat containers; one of them is that flat associative containers have weaker exception safety than standard associative containers, because when insertion and deletion shift elements, copy or move construction can throw. Let's unpack it.

When `map` inserts an element, the node is constructed outside the container and only then linked in; if construction throws, the container hasn't been touched at all, so the insertion either happens or doesn't and the container stays as it was. `flat_map` is different: insertion has to shift a run of elements after the insertion point to new positions, and if some move construction throws halfway, the array stops in an intermediate state: some elements have moved, some haven't, and the container's invariants are broken. Trivial types don't throw, so they don't have this problem. If you use a type that owns resources and whose move operations can throw, you need to think through what guarantees code using `flat_map` still has on the exception path. The [Why they're built as adaptors](08-why-container-adaptor.md) article brings this up again when it covers the adaptor identity.

## What equation are sorted_unique and insert_range for

One-at-a-time insertion is slow, but often what we need to insert is a large batch; the proposers recorded an equation in P0429R0: inserting M elements into a map of size N one at a time is O(M·log(N+M)). If M is known, there's another route: append the M elements to the end of the array and re-sort the whole thing once, which is close to O(N), with the speed depending on the sorting implementation. The proposers go on to write that many users had long hoped Boost's `flat_map` would have such an interface.

In C++23, the idea above maps to two things. One is the `std::sorted_unique` tag: hand it to a constructor or `insert` and you promise the container that the data is already sorted and has no duplicate keys, so the container skips sorting and deduplication and takes it as-is. The other is `insert_range`, the member function C++23 added to associative containers for bulk insertion <RefLink :id="5" preview="cppreference, std::flat_set::insert_range" />. Flat containers append the batch to the underlying container, sort the new segment, then merge it with the existing one. This avoids shifting elements in the middle on every insertion. Let's insert the same 10,000 elements one at a time with `emplace` and in one batch with `insert_range` and the `sorted_unique` tag, three runs each:

```terminal
$ g++ -std=c++23 -O2 -o bulk_insert bulk_insert.cpp && ./bulk_insert
逐个 emplace 10000 个=1344 微秒，sorted_unique insert_range 10000 个=27 微秒
逐个 emplace 10000 个=1250 微秒，sorted_unique insert_range 10000 个=18 微秒
逐个 emplace 10000 个=1279 微秒，sorted_unique insert_range 10000 个=19 微秒
```

All three runs are of the same order of magnitude; one-at-a-time insertion takes tens of times longer. If the data is already ordered, don't push it in one by one; the batch interface is waiting for you. For the exact syntax of `sorted_unique` and `insert_range`, and the guarantee you make to the container behind the tag, [How to use flat containers](05-four-flat-containers-usage.md) has complete examples; I won't repeat them here.

## Once you hold a reference, treat one insertion as invalidation

As we saw in [Why flat containers exist](02-why-flat-containers.md), shifting elements also has a consequence unrelated to performance. According to cppreference's `insert` page <RefLink :id="1" preview="cppreference, std::flat_map::insert" />, the rules for invalidating iterators and references follow those of the underlying container. Typically, all iterators (including `end()`) and all references become invalid. The `erase` page <RefLink :id="2" preview="cppreference, std::flat_map::erase" /> says that erasure invalidates iterators and references at and after the point of erasure. We saw this in the address experiment above: after insertion, the old location of the value for key 4 held different data. In `map`, each element lives in its own node, so inserting a different key leaves that node alone.

::: warning
Once we take a reference or iterator from a `flat_map`, if we insert an element in between, treat all of them as invalid. To change a value, change it immediately after finding it, or keep the key and `find` it again later. The same goes for deletion: after erasing, don't use any reference you held that points at the erased position or anything after it.
:::

So I'd suggest using flat containers where the data is built up first, then mainly queried and occasionally modified in batches. Next let's look at [How to use flat containers](05-four-flat-containers-usage.md); the declarations, tags, and batch interfaces of the four containers are all covered there.

<ReferenceCard title="References">
  <ReferenceItem
    :id="1"
    author="cppreference.com"
    title="std::flat_map::insert"
    publisher="cppreference.com"
    chapter="Linear complexity and invalidation of iterators and references"
    url="https://en.cppreference.com/w/cpp/container/flat_map/insert"
  />
  <ReferenceItem
    :id="2"
    author="cppreference.com"
    title="std::flat_map::erase"
    publisher="cppreference.com"
    chapter="Invalidation at and after the point of erasure"
    url="https://en.cppreference.com/w/cpp/container/flat_map/erase"
  />
  <ReferenceItem
    :id="3"
    author="cppreference.com"
    title="std::is_trivially_copyable"
    publisher="cppreference.com"
    chapter="Criteria for trivially copyable types"
    url="https://en.cppreference.com/w/cpp/types/is_trivially_copyable"
  />
  <ReferenceItem
    :id="4"
    author="Zach Laine"
    title="A Standard flat_map (P0429R0)"
    publisher="WG21"
    :year="2016"
    chapter="Section 2.5 on noexcept benchmarks, section 3.1 on Boost's nine trade-offs, and the bulk insertion formula"
    url="https://www.open-std.org/jtc1/sc22/wg21/docs/papers/2016/p0429r0.pdf"
  />
  <ReferenceItem
    :id="5"
    author="cppreference.com"
    title="std::flat_set::insert_range"
    publisher="cppreference.com"
    chapter="How bulk insertion appends, sorts, and merges elements"
    url="https://en.cppreference.com/w/cpp/container/flat_set/insert_range"
  />
</ReferenceCard>
