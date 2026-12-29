---
title: "Why Keys and Values Are Split into Two Arrays: An Argument over Proxy References"
description: "Boost's flat_map stores key-value pairs in one array, but the C++23 standard's flat_map splits them into two, keys() and values(). This article goes through revisions of the P0429 proposal to explain how the design forked: LEWG would not accept handing out non-const keys as const keys, the insertion gains of split storage, and the cost of the two arrays in proxy references and extract(). The proposal views come from P0429R0, R2, R9, and P1727R0; the sizeof of the proxy reference comes from measurements on libstdc++."
chapter: 7
order: 6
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
  - "How to use flat containers: flat_map, flat_set, and the multi versions"
related:
  - "What flat_map Does Differently from map: Two Arrays, Proxy References, and No Node Handles"
  - "Replacing the Underlying Containers of a flat Container: KeyContainer and MappedContainer"
cpp_standard: [23]
contributors:
  - github: Charliechen114514
    roles: [author, maintain]
    note:
      zh: "文章撰写与长期维护"
      en: "Article writing and ongoing maintenance"
translation:
  source: documents/vol3-standard-library/containers/flat-containers/06-why-keys-values-split.md
  source_hash: 08235ccbf5c61f6aa2bb11919a989089d2ba708747554fac65b88664eb8b623c
  translated_at: '2026-12-29T06:41:33+00:00'
  engine: anthropic
  token_count: 3199
---

# Why Keys and Values Are Split into Two Arrays: An Argument over Proxy References

After trying all four flat containers in [the previous article](05-four-flat-containers-usage.md), you may have noticed something odd. The third-party library Boost stores the key-value pairs of its `flat_map` in a single `vector<pair<Key, T>>` (a vector of key-value pairs). The C++23 standard library's `flat_map` gives us two member functions, `keys()` and `values()`, with one array for keys and another for values. That means dereferencing an iterator has to gather data from two places. However you look at it, that's an extra step. Why did the standard library choose this design? Let's go through several revisions of P0429 <RefLink :id="4" preview="Zach Laine, A Standard flat_map, P0429R9, 2022" /> to see how we ended up with two arrays and what they cost.

Before I start, let me introduce two organizational names. The Library Evolution Working Group (LEWG) handles which direction a library feature should be designed in, and the Library Working Group (LWG) handles turning an agreed design into wording; [the history article](01-history-of-flat-containers.md) introduced them. P0429 got its direction in LEWG and polished its wording in LWG; most of the decisions this article discusses come from the LEWG stage.

## What the One-Array Pair Layout Looks Like

The first revision of P0429 (R0, 2016) <RefLink :id="2" preview="Zach Laine, A Standard flat_map, P0429R0, 2016" /> used the same storage layout as Boost. In R0's design section, the proposer Zach Laine makes it plain: the underlying container's element type is `pair<Key, T>`, with the key not const, because elements have to move around inside the array on insertion and deletion, and with a const key they could not move. But flat_map's outward-facing `value_type` has to be `pair<const Key, T>` to match `map`'s interface, and the difference is that one const. Let's look at the original wording in R0's design section: it requires flat_map's iterator to be “an iterator that adapts the underlying Container iterator,” handing you the non-const key as a `const Key` when dereferenced.

How does Boost fit into this history? The proposal's author didn't invent the single-array layout. Every existing implementation used it at the time. Boost's `flat_map` had been storing its elements that way since 2011.

## LEWG Would Not Hand Out a Non-Const Key

When the proposal reached LEWG, it ran into opposition. The design section of P0429R2 (2017) <RefLink :id="3" preview="Zach Laine, A Standard flat_map, P0429R2, 2017" /> explains why. According to the author, LEWG strongly opposed giving flat_map a `value_type` with a non-const key. The group was equally opposed to wrapping the elements of the underlying storage container, where keys necessarily lack const, to present them as if the keys were const. The concern was that this would require undefined or implementation-defined behavior.

Why the fear? Go through R0's adapting iterator once and it becomes clear. It gets a real `pair<Key, T>` object but has to hand out something shaped like `pair<const Key, T>`. If what it hands out is a reference, the memory layouts of the two pair objects do not match: the compiler reads memory stored as `pair<Key, T>` through `pair<const Key, T>&`, and the standard has nothing to say about what happens then. Getting around that takes compiler extensions or type punning or the like, and the standard library's own implementation is not allowed to depend on those. LEWG's stance ended R0's road: if this is to be done in the standard, a key cannot be handed out as modifiable in storage either.

## The Gains from Splitting into Two Arrays

After R0 hit a wall, what direction did R2 change to? Read on and you'll know: keys and values now each go in their own container. The proposer lists the reasons in the same section, and on performance says: for small key and value types, separate storage brings significant performance gains for `insert()` and `erase()`, and no performance loss from separate storage is apparent.

Where do the gains come from? Look at the numbers in the introduction to R2 <RefLink :id="3" preview="Zach Laine, A Standard flat_map, P0429R2, 2017" />. Earlier benchmarks showed that separating keys and values cut the linear cost of inserting an element into flat_map by about half, at least for small key and value types. Think about inserting in the middle. A single array shifts keys and values together, while two arrays shift them separately, moving fewer bytes at a time.

The revision history confirms the timeline. The Revisions section of R9 <RefLink :id="4" preview="Zach Laine, A Standard flat_map, P0429R9, 2022" /> lists changes in reverse chronological order. “Changes from R0” covers the transition from R0 to R1, including `Add analysis of separated key and value storage`. Under “Changes from R1,” we see the change in R2: `Split storage of keys and values`. So the author did the analysis in R1 and waited until R2, after seeing the data, to separate the storage. On the lookup side, even P1727R0 <RefLink :id="5" preview="Denis Yaroshevskiy, Issues with current flat_map proposal, P1727R0, 2019" /> makes a case for separate storage. It explains that splitting keys and values into two arrays packs the keys together for better cache locality and faster lookup. With keys next to one another, binary search can jump around within a small stretch of memory. Even large values don't slow down the search.

<StructureTrace kind="split" />

## Why Not Just Make Two Containers

Since each has its own merits, could we keep two names? Call the one-array one flat_map and the two-array one split_flat_map. The proposer himself rejected the idea. R2's original words: separate flat_map and split_flat_map could both be made, but in use it would be easy to pick the suboptimal one, especially when maintaining code. His example: the code originally has `flat_map<std::string, int>`, and later hashing is introduced on the key, making it `flat_map<int, int>`; at that point you have to remember that split_flat_map is the better one. That depends entirely on memory, which is unreliable. With only one name left, users have no chance to choose wrong.

## Cost One: Iterators Hand Back a Proxy Object

The flip side of the gains follows close behind. The key sits at position i and the value sits at position i; the container has no pair object holding the two together, so when an iterator is dereferenced it can only assemble one on the spot. At R2 the wording had `value_type` as `pair<const Key&, T&>` and the iterator as a proxy iterator. Then the revision record from R2 to R3 changed it again: `value_type` is now `pair<const Key, T>`. Let's look at the final member type definitions in R9 <RefLink :id="4" preview="Zach Laine, A Standard flat_map, P0429R9, 2022" />. Here's the line for `reference`:

```cpp
using reference = pair<const key_type&, mapped_type&>;
```

The settled design: `value_type` is a real pair object (key without const), and `reference` is a temporary pair assembled on dereference, holding two references. You will see the consequences in [Where flat_map differs from map](07-flat-map-vs-map-differences.md): `auto& [k, v]` doesn't compile, and the root cause is this. Let's use sizeof to see how big that temporary is:

<OnlineCompilerDemo
  title="Compare the sizes of the two containers' dereference results"
  source-path="code/examples/vol3/flat-containers/06_proxy_vs_map.cpp"
  description="Running it prints two sizeof values. flat_map is 16 bytes, exactly two references, a temporary object assembled on dereference; map is 40 bytes, the real pair that lives in the node."
  run-options="-std=c++23"
  allow-run
>

```cpp
#include <flat_map>
#include <map>
#include <print>
#include <string>

int main()
{
    std::flat_map<int, std::string> fm;
    std::map<int, std::string> tm;
    std::println("flat_map sizeof(*it) = {}", sizeof(*fm.begin()));
    std::println("map      sizeof(*it) = {}", sizeof(*tm.begin()));
}
```

</OnlineCompilerDemo>

```terminal
$ ./proxy_vs_map
flat_map sizeof(*it) = 16
map      sizeof(*it) = 40
```

`map`'s 40 bytes are the real pair object itself in the node, one int plus one string. flat_map's 16 bytes are exactly two references, 8 bytes pointing at the key array and 8 at the value array; it is a temporary object assembled on the spot, and you won't find it in the container. For the full compiler diagnostics, see [Where flat_map differs from map](07-flat-map-vs-map-differences.md).

## Cost Two: extract() Hands Back Two Containers

The second cost is also at the end of R2's design section. The proposer's words: as far as he knows, the only obvious downside of separate storage is that extracting and replacing the underlying storage becomes less useful, for example the result of `extract()` can no longer be handed to most standard algorithms because it is split into two containers. Think about the one-array case: `extract()` pulls out a sorted `vector<pair<Key, T>>`, and `std::sort` and `std::find_if` can use it right away. With two arrays, what comes out is a key container plus a value container, and the single sequence standard algorithms want is gone. In today's flat_map, we call `extract()` on an rvalue and get an object with two members, `keys` and `values`. The extract section of [Where flat_map differs from map](07-flat-map-vs-map-differences.md) shows how to use it with `replace()`, the operation that installs a whole new set of underlying containers.

## The Objections Entered the Record Too: P1727R0

The design drew explicit opposition within the committee. In 2019, Denis Yaroshevskiy wrote P1727R0 <RefLink :id="5" preview="Denis Yaroshevskiy, Issues with current flat_map proposal, P1727R0, 2019" />, titled `Issues with current flat_map proposal`. Let's follow the argument in the introduction. An adaptor built on two containers requires a proxy object as its reference type. The standard library has tried this more than once, most famously with `vector<bool>`. The same problem held back both the multi-span proposal for a multidimensional span type and the audio proposal for standard library audio buffers. Both relied on proxy references, and the committee accepted neither. He went further: at one point the committee removed zip_view from the ranges proposal. This general-purpose view for traversing several containers together was exactly what flat_map iteration needed. His recommendation was to wait until zip_view was settled rather than standardize a design with known flaws.

The objection didn't stop P0429. As the revision history in R9 (June 2022) shows, the revisions after R5 kept refining the wording in response to LWG feedback, and the proposal made it into C++23 that year. The cppreference page for std::flat_map <RefLink :id="1" preview="cppreference, std::flat_map" /> marks it as C++23 too. The debate over proxy references continued on the language side, though. Later, zip_view joined the C++23 range adaptors, and the reputation of `vector<bool>` never did improve.

::: warning
Proxy references are not a flat_map-only problem. `vector<bool>`'s `operator[]` also returns a proxy object, so when we write generic code that binds a reference to `*it`, takes its address, or captures it by value, we need to watch out on both sides. For what the errors look like on the flat_map side, see [Where flat_map differs from map](07-flat-map-vs-map-differences.md).
:::

## With That, the Lines That Don't Compile Make Sense

Splitting keys and values into two arrays is the decision the proposer bought with the insertion gains after LEWG turned down non-const keys, and along the way he did not want to give users a chance to choose wrong. The cost is proxy references and a diminished `extract()`. Now that you know where it came from, when you look at the forms carried over from `map` in [the next article](07-flat-map-vs-map-differences.md) that won't compile, every error in front of you will land on the same decision.

<ReferenceCard title="References">
  <ReferenceItem
    :id="1"
    author="cppreference.com"
    title="std::flat_map"
    publisher="cppreference.com"
    chapter="Final definitions of reference and value_type in the member types table"
    url="https://en.cppreference.com/w/cpp/container/flat_map"
  />
  <ReferenceItem
    :id="2"
    author="Zach Laine"
    title="A Standard flat_map (P0429R0)"
    publisher="WG21"
    :year="2016"
    chapter="The single array of pairs and the iterator adapted from the underlying container's iterator"
    url="https://www.open-std.org/jtc1/sc22/wg21/docs/papers/2016/p0429r0.pdf"
  />
  <ReferenceItem
    :id="3"
    author="Zach Laine"
    title="A Standard flat_map (P0429R2)"
    publisher="WG21"
    :year="2017"
    chapter="LEWG's objections, three reasons to separate storage, and why extract becomes less useful"
    url="https://www.open-std.org/jtc1/sc22/wg21/docs/papers/2017/p0429r2.pdf"
  />
  <ReferenceItem
    :id="4"
    author="Zach Laine"
    title="A Standard flat_map (P0429R9)"
    publisher="WG21"
    :year="2022"
    chapter="Final member type definitions, with revision history in section 0.1"
    url="https://www.open-std.org/jtc1/sc22/wg21/docs/papers/2022/p0429r9.pdf"
  />
  <ReferenceItem
    :id="5"
    author="Denis Yaroshevskiy"
    title="Issues with current flat_map proposal (P1727R0)"
    publisher="WG21"
    :year="2019"
    chapter="The case against the two-array design"
    url="https://www.open-std.org/jtc1/sc22/wg21/docs/papers/2019/p1727r0.pdf"
  />
</ReferenceCard>
