---
title: "How to use flat containers: flat_map, flat_set, and the multi versions"
description: "Which header each of the four flat containers lives in, how the sorted_unique and sorted_equivalent tags let you skip one sort, how insert_range pours in a batch, what insert, insert_or_assign, try_emplace, at, and contains each return on flat_map, and how equal_range, count, and erase(key) behave on flat_multimap and flat_multiset. The output is pasted verbatim after the code."
chapter: 7
order: 5
tags:
  - host
  - cpp-modern
  - intermediate
  - 容器
  - map
difficulty: intermediate
platform: host
reading_time_minutes: 12
prerequisites:
  - "Deep Dive into map and set: Red-Black Trees, Heterogeneous Lookup, and Node Handles"
  - "Why flat containers exist: from red-black tree node chasing to binary search on a contiguous array"
related:
  - "New Standard Containers: flat_map, inplace_vector, and mdspan"
  - "Why flat containers exist: from red-black tree node chasing to binary search on a contiguous array"
cpp_standard: [23]
contributors:
  - github: Charliechen114514
    roles: [author, maintain]
    note:
      zh: "文章撰写与长期维护"
      en: "Article writing and long-term maintenance"
translation:
  source: documents/vol3-standard-library/containers/flat-containers/05-four-flat-containers-usage.md
  source_hash: 098d9ab04a28c12396bbaf2cd8528b2717a2f93769dc96a58a16d6da589b5f76
  translated_at: '2026-12-18T08:40:00+00:00'
  engine: deepseek-flash
  token_count: 5081
---

# How to use flat containers: flat_map, flat_set, and the multi versions

The two articles [Why flat containers exist](02-why-flat-containers.md) and [Why insertion and deletion are slow](04-why-insert-is-slow.md) lay out the trade-offs of flat containers: lookup and traversal get binary search over a contiguous array, insertion and deletion become linear moves, and iterators go invalid at the drop of a hat. This article walks through how to use the four containers themselves, starting with declaration and construction, then batch data loading and the several ways to insert a single element; how the multi versions handle equivalent keys (keys the comparator considers equal) comes later too. At the usage level they feel a lot like `map` and `set`: move over from a node container and most of the handling still works. The few places where they differ from `map` only show up when you compare them side by side, and I cover those in the later article [Where flat_map differs from map](07-flat-map-vs-map-differences.md).

I compiled and ran all the code in this article, and the output you see is pasted verbatim after each snippet.

## Four containers, two headers

`flat_map` and `flat_multimap` live in `<flat_map>`, while `flat_set` and `flat_multiset` live in `<flat_set>`. The split mirrors the headers for `map` and `set`, though when I write it myself I still reach for a single `#include` and then let the compiler tell me what I broke. Including only `<flat_map>` and then declaring a `flat_multiset` gives this output on my machine's g++:

```cpp
#include <flat_map>

std::flat_multiset<int> s;

int main() { return 0; }
```

```terminal
$ g++ -std=c++23 -c h.cpp
h.cpp:3:6: error: ‘flat_multiset’ in namespace ‘std’ does not name a template type; did you mean ‘flat_multimap’?
```

The `did you mean 'flat_multimap'` part of the error says `<flat_map>` only pulls in the two map versions; the other two need you to add `<flat_set>` yourself. Throughout this article we use the default underlying `std::vector`; swapping it out is the subject of [the article on changing the underlying container](09-custom-underlying-container.md).

## Construction: where the data comes from, and whether it's sorted

The most common source is an initializer list. Just like `std::set`, you hand it values in any order and it sorts them itself:

```cpp
std::flat_set<int> s{3, 1, 2};
std::flat_multiset<int> ms{3, 1, 3, 2};
```

When you already have a range in hand, you can use the `std::from_range` tag so you don't have to write out the `begin()` and `end()` iterators. We pour the same data with duplicates into `flat_set` and `flat_multiset`, and also build a `flat_map` from two `vector`s using the `sorted_unique` tag:

<OnlineCompilerDemo
  title="Constructing three containers with initializer lists, from_range, and sorted_unique"
  source-path="code/examples/vol3/flat-containers/05_a.cpp"
  description="Print three lines after running. The first line is a flat_map built from two vectors with the sorted_unique tag, the second is the deduplicated result of pouring the data into a flat_set via from_range, and the third is the same data poured into a flat_multiset with duplicates kept."
  run-options="-std=c++23"
  allow-run
>

```cpp
#include <flat_map>
#include <flat_set>
#include <print>
#include <string>
#include <vector>

int main() {
    std::vector<int> keys{1, 2, 3};
    std::vector<std::string> values{"one", "two", "three"};
    std::flat_map<int, std::string> m(std::sorted_unique, keys, values);

    std::vector<int> dup{3, 1, 2, 3, 1};
    std::flat_set<int> unique_set(std::from_range, dup);
    std::flat_multiset<int> multi_set(std::from_range, dup);

    for (auto const& [k, v] : m) std::print("({},{}) ", k, v);
    std::println();
    for (int x : unique_set) std::print("{} ", x);
    std::println("size={}", unique_set.size());
    for (int x : multi_set) std::print("{} ", x);
    std::println("size={}", multi_set.size());
    return 0;
}
```

</OnlineCompilerDemo>

```terminal
$ ./a
(1,one) (2,two) (3,three)
1 2 3 size=3
1 1 2 3 3 size=5
```

For the same `{3, 1, 2, 3, 1}`, `flat_set` removes one of each duplicate 1 and 3 after sorting, leaving 3 elements, while `flat_multiset` keeps them all, 5. The `flat_map` line takes a different path: it receives two already-sorted `vector`s, one for keys and one for values, plus the `std::sorted_unique` tag. The tag means “I promise you this data is already sorted according to the comparator and has no duplicate keys, so don't sort it again.” cppreference's [flat_set constructor page](https://en.cppreference.com/w/cpp/container/flat_set/flat_set) puts it plainly: construction with the `sorted_unique` tag is constant time, while the version without the tag has to sort and deduplicate itself, N log N for N elements.

The counterpart to `sorted_unique` is `sorted_equivalent`, used on the multi versions: the data is already sorted but equivalent keys are allowed, so no deduplication. With the default `std::less<int>`, equivalent keys are keys with the same value. Both tags are new in C++23. My own rule is to use a tag only when the data really was moved over verbatim from another ordered container; otherwise I let it sort, because one extra sort buys me not having to guarantee anything myself.

::: warning
Using a tag means you've made a promise to the container on its behalf, and the container won't check it for you. cppreference says behavior is undefined if the data isn't actually sorted or has duplicates. On libstdc++ I poured `{1, 1, 2}` into a `flat_set` with `sorted_unique` and a `flat_multiset` with `sorted_equivalent` respectively, and nothing complained:

<OnlineCompilerDemo
  title="Duplicate-key data poured into the two tagged versions"
  source-path="code/examples/vol3/flat-containers/05_d.cpp"
  description="Hand the unsorted, undeduplicated {1, 1, 2} to a flat_set with sorted_unique and a flat_multiset with sorted_equivalent. After running, both 1s sit in the flat_set untouched while count(1) only counts 1; that's what happens when you attach a tag without honoring the guarantee, and the standard calls it undefined behavior."
  run-options="-std=c++23"
  allow-run
>

```cpp
#include <flat_set>
#include <print>
#include <vector>

int main() {
    std::flat_set<int> s(std::sorted_unique, std::vector<int>{1, 1, 2});
    std::print("flat_set 里: ");
    for (int x : s) std::print("{} ", x);
    std::println("size={} count(1)={}", s.size(), s.count(1));
    std::flat_multiset<int> ms(std::sorted_equivalent, std::vector<int>{1, 1, 2});
    std::print("flat_multiset 里: ");
    for (int x : ms) std::print("{} ", x);
    std::println("size={} count(1)={}", ms.size(), ms.count(1));
    return 0;
}
```

</OnlineCompilerDemo>

```terminal
$ ./d
flat_set 里: 1 1 2 size=3 count(1)=1
flat_multiset 里: 1 1 2 size=3 count(1)=2
```

Both 1s sit in the `flat_set` untouched, `size()` is 3, yet `count(1)` only counts 1. In other words, after you bring duplicate keys in, when you use `count` to look up that key, what this machine reports is as if there were only one. The standard doesn't say what should happen here; a different implementation may show something else.
:::

## insert_range: pour in a batch at once

`insert_range` is a member C++23 added to all associative containers, `std::map` and `std::set` included. The way it's implemented on flat containers is worth knowing, because it determines how the batch gets in. cppreference's [insert_range page](https://en.cppreference.com/w/cpp/container/flat_set/insert_range) describes it like this: the whole batch is appended to the end of the underlying container, then only the newly added segment is sorted, and finally the two sorted sequences are merged into one. For `flat_set` and `flat_map`, which accept only unique keys, the merge also keeps only one copy of each duplicate key. The complexity is N + M log M, where N is the number of existing elements and M is the size of the batch. Compared with inserting one by one, where each element has to shift positions in the middle, the batch merge avoids that movement.

We pour a batch into each of `flat_map`, `flat_set`, and `flat_multiset`, then add a tagged version for `flat_map` to see what it does:

<OnlineCompilerDemo
  title="insert_range pours batch data into four containers"
  source-path="code/examples/vol3/flat-containers/05_b.cpp"
  description="Look at four lines of output after running: the same unsorted batch goes into flat_map, flat_set, and flat_multiset; lines two and three compare whether duplicate keys are merged or kept; the last line is the append version with the sorted_unique tag."
  run-options="-std=c++23"
  allow-run
>

```cpp
#include <flat_map>
#include <flat_set>
#include <print>
#include <vector>

int main() {
    std::vector<std::pair<int, int>> batch{{1, 10}, {3, 30}, {2, 20}};
    std::flat_map<int, int> m;
    m.insert_range(batch);
    for (auto const& [k, v] : m) std::print("({},{}) ", k, v);
    std::println();

    std::flat_set<int> s{1, 3, 5};
    s.insert_range(std::vector<int>{4, 2, 3});
    for (int x : s) std::print("{} ", x);
    std::println("size={}", s.size());

    std::flat_multiset<int> ms{1, 3, 5};
    ms.insert_range(std::vector<int>{4, 2, 3});
    for (int x : ms) std::print("{} ", x);
    std::println("size={}", ms.size());

    std::vector<std::pair<int, int>> sorted{{4, 40}, {6, 60}};
    m.insert_range(std::sorted_unique, sorted);
    for (auto const& [k, v] : m) std::print("({},{}) ", k, v);
    std::println();
    return 0;
}
```

</OnlineCompilerDemo>

```terminal
$ ./b
(1,10) (2,20) (3,30)
1 2 3 4 5 size=5
1 2 3 3 4 5 size=6
(1,10) (2,20) (3,30) (4,40) (6,60)
```

Look at lines two and three: the same batch `{4, 2, 3}` goes into `flat_set` and `flat_multiset`; in `flat_set` the existing 3 and the new 3 merge into one, while in `flat_multiset` both 3s remain. The last call, `insert_range(std::sorted_unique, sorted)`, is the tagged version; it requires this batch itself to be sorted and duplicate-free, and the cost is that the whole operation is linear in the total number of elements after merging. Note that the tag guarantees the batch you pass in is sorted; the part already in the container was sorted to begin with, so the two segments can be merged directly.

There's one more restriction: the range passed to `insert_range` must not overlap the container itself, and cppreference also lists that as undefined behavior. If you want to take a stretch out of a container and pour it back into itself, you have to copy it into another container in between.

## Four ways to insert a single element into flat_map

Beyond batches, inserting one at a time is more common in daily use. On `flat_map`, `insert`, `insert_or_assign`, `try_emplace`, and `operator[]` can all put something in; what differs is what each does when the key already exists. I put the four variants side by side and ran them:

<OnlineCompilerDemo
  title="How each of flat_map's four single-insert variants behaves"
  source-path="code/examples/vol3/flat-containers/05_c.cpp"
  description="Read the output line by line: insert returns false on a duplicate key and leaves the old value alone, insert_or_assign overwrites, try_emplace does nothing when the key already exists, at throws when the key isn't found, and erase returns the number of elements removed."
  run-options="-std=c++23"
  allow-run
>

```cpp
#include <flat_map>
#include <print>

int main() {
    std::flat_map<int, int> m;
    auto [it, ok] = m.insert({1, 10});
    std::println("insert 新键: ok={} 值={}", ok, it->second);
    auto [it2, ok2] = m.insert({1, 99});
    std::println("insert 重复键: ok2={} 值={}", ok2, it2->second);

    auto r = m.insert_or_assign(1, 11);
    std::println("insert_or_assign: 是否新插={} 值={}", r.second, m.at(1));

    m.try_emplace(2, 20);
    m.try_emplace(2, 22);
    std::println("try_emplace 两次后 m[2]={}", m[2]);

    std::println("contains(2)={} contains(9)={}", m.contains(2), m.contains(9));
    try {
        (void)m.at(9);
    } catch (const std::out_of_range& e) {
        std::println("at(9) 抛 out_of_range: {}", e.what());
    }
    std::println("erase(2) 返回 {}", m.erase(2));
    return 0;
}
```

</OnlineCompilerDemo>

```terminal
$ ./c
insert 新键: ok=true 值=10
insert 重复键: ok2=false 值=10
insert_or_assign: 是否新插=false 值=11
try_emplace 两次后 m[2]=20
contains(2)=true contains(9)=false
at(9) 抛 out_of_range: flat_map::at
erase(2) 返回 1
```

Let's go through the output. `insert` returns `pair<iterator, bool>`; when the key already exists the `bool` is false and the existing value is left untouched, so after the second `insert({1, 99})` the value is still 10. `insert_or_assign` overwrites the old value when the key exists, and the `bool` in its return value tells you whether this was an overwrite or a fresh insertion; here it's false and the value becomes 11. `try_emplace` works like `insert`, doing nothing when the key exists, so the second `try_emplace(2, 22)` has no effect and `m[2]` is still 20, matching the behavior on `map`.

`at` throws `out_of_range` when it can't find the key, and the exception message carries the name `flat_map::at`, which libstdc++ fills in itself. `operator[]` default-constructs a value and inserts it if the key isn't found. When the line above reads `m[2]`, key 2 has already been inserted by `try_emplace`, so it never reaches the default-construction step. `erase(key)` returns the number of elements removed, which on `flat_map` can only be 0 or 1. `flat_set`'s `insert` likewise returns `pair<iterator, bool>`; when inserting a duplicate the `bool` is false, and its `count` can also only be 0 or 1. If you just want to know whether a value is present, `contains` reads more directly.

## The multi versions: how to find, count, and erase equivalent keys

`flat_multimap` and `flat_multiset` allow equivalent keys to coexist, just like `std::multimap` and `std::multiset`. Once equivalent keys exist, `find` hands back only one of them; to get all the elements under the same key you need `equal_range`. It returns a pair of iterators, a half-open range, which you can understand as the return values of `lower_bound` and `upper_bound`: one points to the first element not less than the key, the other to the first element greater than the key. We insert a few entries into a `flat_multimap` out of order and then look:

<OnlineCompilerDemo
  title="Finding, counting, and erasing all equivalent keys on the multi versions"
  source-path="code/examples/vol3/flat-containers/05_m1.cpp"
  description="After running, the first line shows equivalent elements grouped by key and kept in insertion order within each group; then equal_range fetches all elements under one key at once, count gives their number, erase wipes out a key and returns how many were removed, and finally the same operations on flat_multiset."
  run-options="-std=c++23"
  allow-run
>

```cpp
#include <flat_map>
#include <flat_set>
#include <iterator>
#include <print>
#include <string>

int main() {
    std::flat_multimap<std::string, int> mm;
    mm.insert({"b", 1});
    mm.insert({"a", 2});
    mm.insert({"d", 6});
    mm.insert({"b", 3});
    mm.insert({"a", 4});
    mm.insert({"c", 5});
    mm.insert({"d", 7});
    for (auto const& [k, v] : mm) std::print("({},{}) ", k, v);
    std::println();

    auto [lo, hi] = mm.equal_range("b");
    std::print("equal_range(b): ");
    for (auto it = lo; it != hi; ++it) std::print("({},{}) ", it->first, it->second);
    std::println("count={}", std::distance(lo, hi));
    std::println("count(a)={} count(z)={}", mm.count("a"), mm.count("z"));
    std::println("erase(a) 返回 {}", mm.erase("a"));
    for (auto const& [k, v] : mm) std::print("({},{}) ", k, v);
    std::println();
    std::println("find(b)->second={}", mm.find("b")->second);

    std::flat_multiset<int> ms{3, 1, 3, 2, 3};
    auto [lo2, hi2] = ms.equal_range(3);
    std::print("multiset equal_range(3): ");
    for (auto it = lo2; it != hi2; ++it) std::print("{} ", *it);
    std::println("count={}", ms.count(3));
    std::println("lower_bound(2)={} upper_bound(3)==end: {}",
                 *ms.lower_bound(2), ms.upper_bound(3) == ms.end());
    return 0;
}
```

</OnlineCompilerDemo>

```terminal
$ ./m1
(a,2) (a,4) (b,1) (b,3) (c,5) (d,6) (d,7)
equal_range(b): (b,1) (b,3) count=2
count(a)=2 count(z)=0
erase(a) 返回 2
(b,1) (b,3) (c,5) (d,6) (d,7)
find(b)->second=1
multiset equal_range(3): 3 3 3 count=3
lower_bound(2)=2 upper_bound(3)==end: true
```

The order in the first output line is worth a look. We inserted b, a, d, b, a, c, d; after sorting, entries are grouped by key, and within the same key the order is insertion order, so under b, 1 comes before 3. cppreference's [equal_range page](https://en.cppreference.com/w/cpp/container/flat_multiset/equal_range) notes that unhinted `insert` and `emplace` always insert at the upper-bound position, so equivalent elements keep insertion order, with the exception of when you've used hinted `insert` or `emplace_hint` to put an element somewhere else.

`count` is really useful only on the multi versions; it returns the number of equivalent keys, and `count("z")` returns 0. `erase(key)` with a key removes all elements under that key at once and returns how many were removed, here 2; after that both a entries are gone and the other keys are unaffected. If you only want to remove one of them, you need `erase(iterator)`, and you can get an iterator from the range `equal_range` hands back.

The last group is `flat_multiset`: `equal_range(3)` hands back three 3s, and `count(3)` is 3. `lower_bound` and `upper_bound` have the semantics described above, and `upper_bound(3)` points to `end()` because 3 is the largest element. With that you've run through the usage of all four containers. The places where they differ from `map` don't come up in this article — for example, structured bindings with `auto&` won't compile, and there are no node handles — and the later article [Where flat_map differs from map](07-flat-map-vs-map-differences.md) covers those two kinds of differences specifically.

## References

- [std::flat_set constructors — cppreference](https://en.cppreference.com/w/cpp/container/flat_set/flat_set), semantics and complexity of the `sorted_unique` tag
- [std::flat_set::insert_range — cppreference](https://en.cppreference.com/w/cpp/container/flat_set/insert_range), the append, sort, and merge implementation description and its complexity
- [std::flat_multiset::equal_range — cppreference](https://en.cppreference.com/w/cpp/container/flat_multiset/equal_range), note on insertion order of equivalent elements
- [std::flat_map — cppreference](https://en.cppreference.com/w/cpp/container/flat_map), member function overview
- [P0429: the flat_map proposal, wg21](https://wg21.link/p0429)
