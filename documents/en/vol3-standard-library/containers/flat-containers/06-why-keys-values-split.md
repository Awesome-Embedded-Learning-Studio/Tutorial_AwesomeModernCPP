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
  - "Using flat Containers: flat_map, flat_set, and the Multi Versions"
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
  source_hash: 6fe12ba4f1332602c7102fec6b83b13c7c730b58d5680ff0a03ab3a15d140003
  translated_at: '2026-12-18T08:40:00+00:00'
  engine: deepseek-flash
  token_count: 3838
---

# Why Keys and Values Are Split into Two Arrays: An Argument over Proxy References

[The previous article](05-four-flat-containers-usage.md) finished going through the four flat containers, and if you were paying attention you may have noticed something odd: Boost's `flat_map` puts key-value pairs in one `vector<pair<Key, T>>` (a vector whose elements are key-value pairs), while the C++23 standard's `flat_map` gives two member functions, `keys()` and `values()`, one array for keys and one for values. Two arrays mean every iterator dereference has to gather data from two places, which looks like one extra step however you count. If you have read [Where flat_map differs from map](07-flat-map-vs-map-differences.md), you also know it brings a pile of forms that won't compile. Why did the standard library design it this way? Let's go through several revisions of proposal [P0429](https://wg21.link/p0429) and lay out both where the two arrays came from and what they cost.

Before I start, let me introduce two organizational names. The Library Evolution Working Group (LEWG) handles which direction a library feature should be designed in, and the Library Working Group (LWG) handles turning an agreed design into wording; [the history article](01-history-of-flat-containers.md) introduced them. P0429 got its direction in LEWG and polished its wording in LWG; most of the decisions this article discusses come from the LEWG stage.

## What the One-Array Pair Layout Looks Like

The first revision of P0429 (R0, 2016) took exactly Boost's way of storing things. In R0's design section, the proposer Zach Laine makes it plain: the underlying container's element type is `pair<Key, T>`, with the key not const, because elements have to move around inside the array on insertion and deletion, and with a const key they could not move. But flat_map's outward-facing `value_type` has to be `pair<const Key, T>` to match `map`'s interface, and the difference is that one const. Let's look at the original wording in R0's design section: it requires flat_map's iterator to be an iterator that adapts the underlying Container iterator, handing you the non-const key as a `const Key` when dereferenced.

Let's also cover where Boost came from. Storing things in one array is not the proposer's invention; it was what every existing implementation did at the time: Boost's `flat_map` had stored that way since 2011. The series in volume 9 that takes apart Chromium's source (the open-source project behind the Chrome browser) also describes `flat_tree` (the base class template Chromium's flat_map inherits from, which holds the sorted vector) in terms of a single array; [flat_map prerequisite (V)](../../../vol9-open-source-project-learn/chrome/03_flat_map/full/pre-05-flat-map-enua-ebo-and-pair-storage.md) explains why Chromium's version stores `pair<K, V>` and puts the const at the interface layer. If you want to read them side by side, start there.

## LEWG Would Not Hand Out a Non-Const Key

When the proposal reached LEWG, we can read about the opposition it met in P0429R2's (2016) design section. The proposer's words: LEWG strongly opposed a flat_map `value_type` whose key is not const, and likewise strongly opposed wrapping the elements in the underlying storage container (whose keys necessarily lack const) and handing them out as if the keys were const; the worry was that doing so cannot avoid undefined or implementation-defined behavior.

Why the fear? Go through R0's adapting iterator once and it becomes clear. It gets a real `pair<Key, T>` object but has to hand out something shaped like `pair<const Key, T>`. If what it hands out is a reference, the memory layouts of the two pair objects do not match: the compiler reads memory stored as `pair<Key, T>` through `pair<const Key, T>&`, and the standard has nothing to say about what happens then. Getting around that takes compiler extensions or type punning or the like, and the standard library's own implementation is not allowed to depend on those. LEWG's stance ended R0's road: if this is to be done in the standard, a key cannot be handed out as modifiable in storage either.

## The Gains from Splitting into Two Arrays

After R0 hit a wall, what direction did R2 change to? Read on and you'll know: keys and values now each go in their own container. The proposer lists the reasons in the same section, and on performance says: for small key and value types, separate storage brings significant performance gains for `insert()` and `erase()`, and no performance loss from separate storage is apparent.

Where do the gains come from? I found the numbers in R2's introduction: earlier benchmark results showed that after storing keys and values separately, the linear cost of inserting one element into flat_map was reduced by about half, at least for small key and value types. The reason is not hard to see: inserting an element in the middle makes the one-array layout move keys and values together, while the two arrays move each on its own, so the bytes to move each time are fewer.

The revision history lines up with the timeline too. R9's Revisions section is the proposal's revision record, arranged newest first; the Changes from R0 column records the changes from R0 to the next revision, R1, and notes that R1 added an analysis of separated key and value storage, in the original words `Add analysis of separated key and value storage`. The other column, Changes from R1, records that R2 changed the design, in the original words `Split storage of keys and values`. In other words, the proposer did the analysis in R1 and only split the storage in R2, after seeing the data. For the lookup benefits, I looked at P1727R0 and found it speaking well of separate storage: it says splitting keys and values into two arrays is meant to pack keys together next to the cache and speed up lookup. Keys sit next to keys, each binary-search step jumps within the same small stretch of memory, and no matter how large the value, it does not drag down this pass.

## Why Not Just Make Two Containers

Since each has its own merits, could we keep two names? Call the one-array one flat_map and the two-array one split_flat_map. The proposer himself rejected the idea. R2's original words: separate flat_map and split_flat_map could both be made, but in use it would be easy to pick the suboptimal one, especially when maintaining code. His example: the code originally has `flat_map<std::string, int>`, and later hashing is introduced on the key, making it `flat_map<int, int>`; at that point you have to remember that split_flat_map is the better one. That depends entirely on memory, which is unreliable. With only one name left, users have no chance to choose wrong.

## Cost One: Iterators Hand Back a Proxy Object

The flip side of the gains follows close behind. The key sits at position i and the value sits at position i; the container has no pair object holding the two together, so when an iterator is dereferenced it can only assemble one on the spot. At R2 the wording had `value_type` as `pair<const Key&, T&>` and the iterator as a proxy iterator. Then the revision record from R2 to R3 changed it again: `value_type` is now `pair<const Key, T>`. I checked the final wording of the member types in R9, and the `reference` line is:

```cpp
using reference = pair<const key_type&, mapped_type&>;
```

The settled design: `value_type` is a real pair object (key without const), and `reference` is a temporary pair assembled on dereference, holding two references. You will see the consequences in [Where flat_map differs from map](07-flat-map-vs-map-differences.md): `auto& [k, v]` doesn't compile, and the root cause is this. I used sizeof to see how temporary it is:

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

`map`'s 40 bytes are the real pair object itself in the node, one int plus one string. flat_map's 16 bytes are exactly two references, 8 bytes pointing at the key array and 8 at the value array; it is a temporary object assembled on the spot, and you won't find it in the container. For the detailed compile failures, [Where flat_map differs from map](07-flat-map-vs-map-differences.md) has the complete record; I won't paste them again here.

## Cost Two: extract() Hands Back Two Containers

The second cost is also at the end of R2's design section. The proposer's words: as far as he knows, the only obvious downside of separate storage is that extracting and replacing the underlying storage becomes less useful, for example the result of `extract()` can no longer be handed to most standard algorithms because it is split into two containers. Think about the one-array case: `extract()` pulls out a sorted `vector<pair<Key, T>>`, and `std::sort` and `std::find_if` can use it right away. With two arrays, what comes out is a key container plus a value container, and the single sequence standard algorithms want is gone. Today flat_map's `extract()` is called on an rvalue and returns an object with two members, `keys` and `values`; its use and how it works with `replace()` (the operation that swaps in a whole set of underlying containers) are recorded in full in the extract section of [Where flat_map differs from map](07-flat-map-vs-map-differences.md), and you can see the code there.

## The Objections Entered the Record Too: P1727R0

This design also drew direct opposition in the committee. In 2019, Denis Yaroshevskiy wrote [P1727R0](https://www.open-std.org/jtc1/sc22/wg21/docs/papers/2019/p1727r0.pdf), titled `Issues with current flat_map proposal`. I read its introduction; the line of objection is this: an adaptor built on two containers requires the reference type to be a proxy object, and the standard library has tried that more than once, most famously `vector<bool>`. The multi-span and audio proposals both shrank from doing it for the same reason—the former was a multidimensional span type proposed for the standard at the time, the latter a proposal to add an audio buffer type to the standard library—both leaned on proxy references, and the committee declined both. He goes further: starting from a certain revision of the ranges proposal, the committee deleted zip_view, the general view that traverses several containers at once, and that is exactly what flat_map iteration really needs. So his suggestion is not to put a design known to be flawed into the standard before zip_view is settled.

The objection did not stop P0429, which I can read from the revision record of R9 (June 2022): revisions after R5 kept polishing the wording per LWG's comments, and that year it entered the standard with C++23. cppreference's [std::flat_map page](https://en.cppreference.com/w/cpp/container/flat_map) also marks it as C++23. The argument over proxy references did stay on the language side, though: zip_view later entered C++23's range adaptors, and `vector<bool>`'s reputation has never improved.

::: warning
Proxy references are not a flat_map-only problem. `vector<bool>`'s `operator[]` also returns a proxy object, so when we write generic code that binds a reference to `*it`, takes its address, or captures it by value, we need to watch out on both sides. For what the errors look like on the flat_map side, see [Where flat_map differs from map](07-flat-map-vs-map-differences.md).
:::

## With That, the Lines That Don't Compile Make Sense

Splitting keys and values into two arrays is the decision the proposer bought with the insertion gains after LEWG turned down non-const keys, and along the way he did not want to give users a chance to choose wrong. The cost is proxy references and a diminished `extract()`. Now that you know where it came from, when you look at the forms carried over from `map` in [the next article](07-flat-map-vs-map-differences.md) that won't compile, every error in front of you will land on the same decision.

## References

- [std::flat_map: cppreference](https://en.cppreference.com/w/cpp/container/flat_map), the final wording of `reference` and `value_type` in the member types table
- [P0429R0: A Standard flat_map, open-std](https://www.open-std.org/jtc1/sc22/wg21/docs/papers/2016/p0429r0.pdf), the one-array design
- [P0429R2: A Standard flat_map, open-std](https://www.open-std.org/jtc1/sc22/wg21/docs/papers/2017/p0429r2.pdf), the three reasons and the passage about extract becoming less usable
- [P0429R9: A Standard flat_map, open-std](https://www.open-std.org/jtc1/sc22/wg21/docs/papers/2022/p0429r9.pdf), the final member types and the revision record
- [P1727R0: Issues with current flat_map proposal, open-std](https://www.open-std.org/jtc1/sc22/wg21/docs/papers/2019/p1727r0.pdf), a direct objection to the two-array design
- [flat_map prerequisite (V): NO_UNIQUE_ADDRESS, EBO, and pair storage](../../../vol9-open-source-project-learn/chrome/03_flat_map/full/pre-05-flat-map-enua-ebo-and-pair-storage.md), volume 9's article on Chromium's one-array pair storage
