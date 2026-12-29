---
title: "The history of flat containers: how a sorted array waited twenty years to enter the standard library"
description: "A sorted vector plus binary search is an approach older than C++11. Projects such as Boost and Chromium used it for years, but the standard library only took it in C++23. Following Matt Austern's article, Loki's AssocVector, Boost.Container's flat_map, SG14's P0038, and Zach Laine's P0429, six years in the making, this article explains where the flat container idea came from, what changed in committee, and how it made its way into C++23."
chapter: 7
order: 1
tags:
  - host
  - cpp-modern
  - intermediate
  - 容器
  - map
difficulty: intermediate
platform: host
reading_time_minutes: 18
prerequisites:
  - "Deep Dive into map and set: Red-Black Trees, Heterogeneous Lookup, and Node Handles"
related:
  - "Why flat containers exist: from red-black tree node chasing to binary search on a contiguous array"
  - "New Standard Containers: flat_map, inplace_vector, and mdspan"
cpp_standard: [23]
contributors:
  - github: Charliechen114514
    roles: [author, maintain]
    note:
      zh: "文章撰写与长期维护"
      en: "Article writing and ongoing maintenance"
translation:
  source: documents/vol3-standard-library/containers/flat-containers/01-history-of-flat-containers.md
  source_hash: 5811fe849ac161b5ec7e178cb579321e878677aa8f9b93543bbfcbd9603caf67
  translated_at: '2026-12-29T06:41:33+00:00'
  engine: anthropic
  token_count: 5061
---

# The history of flat containers: how a sorted array waited twenty years to enter the standard library

What timing! I had planned to push the topic aside for a bit, but while writing code earlier I suddenly noticed that the flat family of containers had entered the standard library! So I decided to pull it out and make a whole topic of it.

If you're reasonably familiar with `std::map`...

> Not familiar? Head over to [Deep Dive into map and set](../06-map-set-deep-dive.md) and take a look!

we know that each element lives in its own node on the heap, and a lookup hops from node to node following pointers. In the same algorithms class you also learned the other route: put the data in a sorted array and search with binary search. It takes no more than twenty lines of code, every algorithms book covers it, and it's older than C++11.

Yet the standard library waited until C++23 to take it in, as `<flat_map>` and `<flat_set>`. The technique is so simple, and industry used it for so many years; why did the committee take so long to act? I'm hardly a C++ history expert; I'm just leaning on an LLM's research ability to put this together.

## The starting point is 2000: an article arguing you shouldn't use set

Let's start with Boost. If you've used it, you'll know Boost.Container is the part of Boost that handles containers. Its documentation on non-standard containers <RefLink :id="1" preview="Boost.Container documentation, Non-standard containers" /> opens with an old article, Matt Austern's “Why You Shouldn't Use set, and What You Should Use Instead,” published in C++ Report in April 2000. The docs quote several passages that make a simple point: **red-black trees aren't the only way to get logarithmic lookup. All binary search needs is a sorted array.**

Austern gives numbers in the article: with g++, doing a million lookups on a million elements, a sorted `vector<double>` is faster than `set` and uses only about a third of the memory, at the cost of insertion growing from logarithmic back to linear time.

<StructureTrace kind="sorted" />

## Boost.Container's flat_map: a working implementation that had run for a decade

`AssocVector` turned the idea into usable code, and Boost turned it into a ready-made implementation for large-scale production. In his 2016 proposal P0429R0 <RefLink :id="4" preview="Zach Laine, A Standard flat_map, P0429R0, 2016" />, Zach Laine wrote that the proposal represents widely used existing practice and that `Boost.FlatMap` has been available since 2011 (Boost 1.48).

### Lookup is faster than the standard associative containers

Looking only at the complexity of `find`, the standard requires the same class for both kinds of container: logarithmic. The difference lies in the time spent locating the data after each comparison. Walk through a `map` lookup with me: after every comparison, the code follows a pointer to an individually allocated node; those nodes are scattered across the heap, and each hop is very likely a cache miss. `flat_map`'s keys live in a sorted contiguous array, the binary search runs on that array, and because the array is compact, the positions we just compared are mostly still in cache.

> We really did benchmark it, of course, but the detailed comparison goes in a later article. I'll leave a little suspense.

### Iteration is much faster than the standard associative containers

The Boost documentation says iteration is much faster than with the standard associative containers; for lookup it uses only the single word “faster”—the extra “much” is the Boost documentation's own addition. Let's read the reasons the proposer gives, in section 2.5 of P0429R0: for the contiguous-storage version, traversal is much cheaper; any node-based associative container will never beat a flattened version at iteration, and in iteration-heavy scenarios this may be the consideration that decides runtime performance. Section 2.2 of P0429R0 adds that apart from `map` and `unordered_map`, traversal is about the same across the versions, all much faster than `map`.

Why is scanning a contiguous array so cheap? Let's look at it from the hardware side: scanning a contiguous array in order is the access pattern hardware prefetchers are best at. A 64-byte cache line holds 16 ints at once; while the CPU is still working on this line, the next one has already been fetched. In-order traversal of a red-black tree looks different: each step follows pointers to find the successor, the nodes are scattered across the heap, and there is no pattern for the prefetcher to guess.

Our measurements are in [Why lookup is fast](03-why-lookup-is-fast.md): traversing a million elements took `flat_map` a fraction of the time it took `map`, with a speedup of about 18× in all five runs. That article also draws the distinction between traversal and lookup: the lookup gain varies with cache size and key distribution, while the traversal gain comes from the storage layout itself, so it's stable.

### Iterators are random access

You can only move a `map` iterator one step at a time: cppreference's member types table for `std::map` says `iterator` satisfies BidirectionalIterator, so you move it with `++` and `--`. The corresponding table for `std::flat_map` <RefLink :id="2" preview="cppreference, std::flat_map" /> says the `flat_map` iterator satisfies `random_access_iterator`. We tried this directly in [Where flat_map differs from map](07-flat-map-vs-map-differences.md). With libstdc++, `it + 2`, `it += 1`, and `end() - begin()` all worked, and the last expression gave us 3. You'll find the details there.

Where does this ability come from? Let's trace it down to the bottom: the iterator mirrors the underlying container's iterator; the underlying container is a random-access sequence container, so adding n to the iterator is adding n to the array index—random access comes from the storage layout.

This ability is most directly useful when two iterators are a few elements apart: with `flat_map`, one subtraction gives the answer, while `map` can only count step by step. Once you have the result of `lower_bound`, subtracting `begin()` directly gives the target element's rank in the container.

We have to accept the costs too. Dereferencing the iterator hands back a freshly assembled temporary pair, so `auto& [k, v]` cannot bind; you can change the value but not the key. The underlying container must be random access, because every step of binary search jumps to the midpoint of a range; containers like `std::list` cannot come in. [Changing the underlying container](09-custom-underlying-container.md) is about exactly this requirement, and the iterator's random access follows from it.

### Less memory consumed per element

The most direct way to measure how much memory each element takes is to measure the address difference. Each element of `map` lives in a node, and besides the key and value the node has three pointers and a color bit—structural overhead for hanging on the tree. [Deep Dive into map and set](../06-map-set-deep-dive.md) describes what a node looks like in detail. On libstdc++ on this machine, the addresses of two adjacent values in `map<int, int>` differ by 48 bytes: 8 bytes of data plus 40 bytes of structural overhead. In `flat_map`, keys and values each occupy their own array, so an `int` is just 4 bytes. These numbers are from the address experiment in [Why flat containers exist](02-why-flat-containers.md).

Let's also count the allocations. `map` allocates on the heap once per inserted element, so the number of allocations grows with the element count. `flat_map`'s arrays grow by capacity, doubling; reallocation happens only on those few doublings, so measured over the whole container the allocation count is logarithmic.

Today's Boost documentation has half a sentence more under memory consumption: savings are obvious on small objects, while on large objects you need to call `shrink_to_fit` to get them. The text quoted in P0429R0 does not have that half sentence; only the “each element” wording remains. I'll fill in the reasoning here: 40 bytes of structure is several times the size of an 8-byte key-value pair, but a rounding error for an object of several thousand bytes; and doubling the array leaves a chunk of unused capacity, which for large objects may exceed the node overhead.

The savings are per element; the container itself saves little. I'll borrow a number measured in that article: the `sizeof` of an empty object is 48 for both. In the Austern numbers quoted at the start, “only about a third of the memory” is talking about exactly this memory saving.

### Better cache behavior: the data sits in contiguous memory

The first two speedups both come down to contiguous storage. Boost lists this as a separate item; I read that as because it covers a broader surface: any operation that walks along the elements is fast, and that includes `lower_bound`, `equal_range`, traversal, and construction from a sorted range.

Let's open up the mechanism. The smallest unit in which the CPU moves data from memory is a cache line, and on this machine a cache line is 64 bytes. Data at adjacent addresses is very likely still in cache on the second access—that is spatial locality—and a hardware prefetcher follows the access pattern to bring later data in before the CPU asks for it. A `map` node is 48 bytes, so two do not fit in one line, and each comparison touches a piece of memory that is very likely not in cache. The indices jump far apart in the first few steps of binary search; the range halves with each comparison, and in the later steps the indices crowd into a handful of cache lines.

The article [Why lookup is fast](03-why-lookup-is-fast.md) used `perf` to measure a million `int` keys looked up once each: for level-1 data cache misses, `map` had roughly forty percent more than `flat_map`, while last-level cache misses were close between the two, which says the bulk of the difference is in the layer closest to the CPU. Total program runtime differed by more than six times. The factors and trends are what we can take away; the raw counts are all in that article's terminal block.

C++23 also does one thing more: keys and values are split into two arrays. The keys are packed tighter, binary search only touches the array holding keys, and no matter how large the values get, they do not drag down this pass. One purpose of separate storage is to keep keys close to the cache, and the original proposal wording we read in [Why keys and values are split into two arrays](06-why-keys-values-split.md) says exactly that.

### Iterators are unstable: insertion and deletion invalidate them

Let's look at the first of the costs we pay: references are no longer stable. Insert an element into the middle of a sorted array and every element after the insertion point shifts one slot; the iterator, pointer, or reference that used to point at element k now points at something else that moved into that slot. If the array reallocates because of this, all iterators and references dangle together. Deletion is the reverse: elements shift forward, and iterators and references at and after the deletion point all become invalid. It is unavoidable; it comes with elements living in a contiguous array. The only way not to invalidate them is not to move elements, and then it is not a flat container.

P0429R9 <RefLink :id="5" preview="Zach Laine, A Standard flat_map, P0429R9, 2022" /> appeared on June 17, 2022. It was the final revision of the proposal and the one that went into C++23. The wording explicitly says that flat_map does not meet the iterator invalidation requirements. The standard classifies flat_map as a container adaptor, and the general requirements for container adaptors give an example: a single `insert` can invalidate all iterators. According to cppreference's `insert` page <RefLink :id="6" preview="cppreference, std::flat_map::insert" />, invalidation follows the underlying container's rules, typically invalidating all iterators (including `end()`) and all references. Its `erase` page <RefLink :id="7" preview="cppreference, std::flat_map::erase" /> says that erasure invalidates iterators and references at and after the point of erasure.

Why can `map` keep references valid? Look at its storage: elements live in their own nodes, and insertion changes only a few pointers. As cppreference's `std::map::insert` page <RefLink :id="3" preview="cppreference, std::map::insert" /> puts it, “No iterators or references are invalidated.” Erasure invalidates only those referring to the erased element.

Moving alone is enough to invalidate references; you don't have to wait for reallocation. The physical evidence is in the move experiment in [Why insertion and deletion are slow](04-why-insert-is-slow.md): a container holding three elements has a `capacity` of 4, so inserting one more needs no reallocation, yet the value for key 4 still moved from `...68` to `...6c`. In everyday code, saving a reference after `find`, inserting once in between, and then modifying the value through the reference is ordinary in `map` and undefined behavior in `flat_map`. The advice at the end of that article is to treat every iterator as invalidated after any insertion.

### Types that can neither be copied nor moved cannot be stored

Why can't they be stored? Start with the cost of moving an element. Moving an element means constructing it at the new location with a move or copy, or assigning it to an existing object at the destination and then destroying the old one. A type that can be neither copied nor moved cannot be moved anywhere, and a type that can't move can't go into an array that has to move its elements. A `map` element is constructed once in place in its node and never moves again; hanging it on the tree only changes pointers, so `map` can store such types. This restriction isn't far from us either: imagine a very natural use, one lock per key—`std::mutex` can be neither copied nor moved.

Let's compile two small programs to show you. The first stores a lock in `std::map`, the second in `std::flat_map`; the source and the compile commands are below.

<OnlineCompilerDemo
  title="Storing a mutex in map: it compiles and runs"
  source-path="code/examples/vol3/flat-containers/01_mutex_map.cpp"
  description="The exit code after running is 0. A map element is constructed once in place in its node and never moved afterward, so a mutex, which can be neither copied nor moved, can be stored."
  run-options="-std=c++23"
  allow-run
>

```cpp
#include <map>
#include <mutex>

int main()
{
    std::map<int, std::mutex> locks;
    locks.try_emplace(1);
    locks.try_emplace(2);
    return locks.size() == 2 ? 0 : 1;
}
```

</OnlineCompilerDemo>

<OnlineCompilerDemo
  title="Storing a mutex in flat_map fails to compile"
  source-path="code/examples/vol3/flat-containers/01_mutex_flat.cpp"
  description="This one does not compile. Run it and read the errors: they land in vector's element-moving code, because mutex's copy assignment is deleted. Inserting a second element has to make room in the array, and mutex can't move."
  run-options="-std=c++23"
  allow-run
>

```cpp
#include <flat_map>
#include <mutex>

int main()
{
    std::flat_map<int, std::mutex> locks;
    locks.try_emplace(1);
    return locks.size() == 1 ? 0 : 1;
}
```

</OnlineCompilerDemo>

```terminal
$ ./mutex_map; echo "退出码 $?"
退出码 0
$ g++ -std=c++23 -o mutex_flat mutex_flat.cpp 2>&1 | grep -E "error:|^mutex_flat"
mutex_flat.cpp:7:22:   required from here
/usr/include/c++/16/bits/vector.tcc:447:19: error: use of deleted function ‘std::mutex& std::mutex::operator=(const std::mutex&)’
mutex_flat.cpp:7:22:   required from here
/usr/include/c++/16/bits/stl_construct.h:129:28: error: no matching function for call to ‘construct_at(std::mutex*&, std::mutex)’
/usr/include/c++/16/bits/stl_construct.h:133:7: error: use of deleted function ‘std::mutex::mutex(const std::mutex&)’
```

Put the two results side by side. `std::map<int, std::mutex>` compiles and runs; `std::flat_map<int, std::mutex>` can't even insert its first element and fails at the compilation stage. All three errors come from the element-moving path, called by `<vector>`: one is assigning the new element to a freed slot, two are copying existing elements to a new location, and both `std::mutex`'s copy assignment and copy constructor are deleted. Even when the container is empty and we are inserting the first element, the element-moving code is still instantiated and still won't compile.

This restriction isn't unique to flat_map. `std::vector<std::mutex>` doesn't compile either. The restriction comes from the underlying container. See [Why they're built as adaptors](08-why-container-adaptor.md) for how flat_map delegates storage to it. We can work around this by putting the immovable object behind a movable pointer: `std::flat_map<int, std::unique_ptr<std::mutex>>` compiles and runs.

### Exception safety is weaker than the standard associative containers

You can see `map`'s guarantee by checking the wording: the Exceptions section of cppreference's `std::map::insert` says that if any operation throws, the insertion has no effect. The node is constructed outside the tree and only then linked in; if the constructor throws, the container hasn't been touched—it either happens or it doesn't. Deletion doesn't touch other elements at all.

Let's see where `flat_map` is weaker. On insertion, binary search finds the position, then a run of elements after the insertion point is moved to its new location, and the new element is constructed in the freed slot. If a move or copy throws halfway through, some elements have already moved and some are still in place. The standard promises only what P0429R9 says: if any member function exits by throwing, the invariants are restored. The note in the wording adds that restoring the invariants may leave the flat_map entirely empty. The wording guarantees only that the container is still usable; the elements inside may already be gone. Section 3.2.5 of P0429R0 puts it more directly: the exception-safety guarantees that associative containers provide do not apply to flat_map.

### Insertion and deletion are slower than the standard associative containers, especially when elements can't move

Slow, and slow because of moving elements. Let's walk through insertion on both sides. `map` insertion compares down the tree log₂N times, allocates one node, and changes a few pointers, without touching any other element. `flat_map` insertion binary-searches for the position, which is logarithmic, and then shifts every element after the insertion point one slot, which is linear. Deletion shifts the other way. The P0429R9 wording states this explicitly: inserting or erasing a single element is linear in time, and the overloads that take an insertion hint are linear too, because the hint saves only the search for the position and none of the element-moving work. cppreference's `insert` and `erase` pages likewise say linear in `size()`, and [Why insertion and deletion are slow](04-why-insert-is-slow.md) quotes both.

The proposer's benchmarks point the same way. Let's look at two sections. Section 2.1 of P0429R0 says it is no surprise that insertion is slower on contiguous-storage implementations: Boost.FlatMap and a sorted `vector<pair<int, int>>` have the steepest growth curves. Section 2.4 of P0429R0 adds that deletion behaves almost the same as insertion.

For the title's phrase about being especially slow when elements can't move, let's do the arithmetic and it becomes clear. Moving a movable type hands over resources; moving a `string` takes over the pointer to the character buffer without allocating memory. Moving an immovable type can only copy; copying a `string` is one heap allocation plus one copy, and inserting one at the front of an array of a million elements is a million copies and a million allocations. Today's Boost documentation writes one more sentence before its nine points: since move semantics arrived, insertion and deletion got a lot faster—put the other way round, the slow path that remains is the immovable kind. There's another layer on top: when moving an element may throw, implementations don't dare use moves during reallocation and fall back to slower copies; the noexcept section of that article is about exactly this. In section 2.5 of P0429R0, the proposer says custom types whose special member functions don't throw are much faster; that article reran the experiment, and on this machine the two sets of numbers were very close—it did not measure the gap from the proposal, and the article analyzes why itself.

## Beyond the standard: each flat is its own

By the time the standard was settled, several implementations were already available, and they weren't all alike. Take Boost.Container's `flat_map`, which we saw earlier. Boost stores one array of `pair` objects, while C++23's `std::flat_map` uses two parallel containers for keys and values.

Chromium is the open-source project behind the Chrome browser. Its base library has its own `base::flat_map`. Volume 9 walks through the source file by file, starting with [flat_map Prerequisites (Part 0)](../../../vol9-open-source-project-learn/chrome/03_flat_map/full/pre-00-flat-map-ordered-assoc-container-intro.md).

## That's where our history and the reasons for the choice end

Yes, that's enough for now; next time we'll look at why `flat_*` containers are chosen in some scenarios.

<ReferenceCard title="References">
  <ReferenceItem
    :id="1"
    author="Boost"
    title="Boost.Container documentation: Non-standard containers"
    publisher="boost.org"
    chapter="Opening quotations from Matt Austern's 2000 article in C++ Report"
    url="https://www.boost.org/doc/libs/latest/doc/html/container/non_standard_containers.html"
  />
  <ReferenceItem
    :id="2"
    author="cppreference.com"
    title="std::flat_map"
    publisher="cppreference.com"
    chapter="Member types table"
    url="https://en.cppreference.com/w/cpp/container/flat_map"
  />
  <ReferenceItem
    :id="3"
    author="cppreference.com"
    title="std::map::insert"
    publisher="cppreference.com"
    chapter="Iterator invalidation"
    url="https://en.cppreference.com/w/cpp/container/map/insert"
  />
  <ReferenceItem
    :id="4"
    author="Zach Laine"
    title="A Standard flat_map (P0429R0)"
    publisher="WG21"
    :year="2016"
    chapter="Benchmarks in sections 2.1, 2.4, and 2.5, and design in section 3.2"
    url="https://www.open-std.org/jtc1/sc22/wg21/docs/papers/2016/p0429r0.pdf"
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
    author="cppreference.com"
    title="std::flat_map::insert"
    publisher="cppreference.com"
    chapter="Linear complexity and iterator invalidation"
    url="https://en.cppreference.com/w/cpp/container/flat_map/insert"
  />
  <ReferenceItem
    :id="7"
    author="cppreference.com"
    title="std::flat_map::erase"
    publisher="cppreference.com"
    chapter="Invalidation at and after the point of erasure"
    url="https://en.cppreference.com/w/cpp/container/flat_map/erase"
  />
</ReferenceCard>
