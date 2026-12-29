---
title: "How to use flat containers: flat_map, flat_set, and the multi versions"
description: "Which header each of the four flat containers lives in, how the sorted_unique and sorted_equivalent tags let you skip one sort, how insert_range loads a batch, what insert, insert_or_assign, try_emplace, at, and contains each return on flat_map, and how equal_range, count, and erase(key) behave on flat_multimap and flat_multiset. The output is pasted verbatim after the code."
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
  source_hash: 0af9c7ec484a3c099c9a0f8ef344c56feb90d11ff8fe2464709a8224b674a58e
  translated_at: '2026-12-29T06:41:33+00:00'
  engine: anthropic
  token_count: 5218
---

# How to use flat containers: flat_map, flat_set, and the multi versions

[Why flat containers exist](02-why-flat-containers.md) and [Why insertion and deletion are slow](04-why-insert-is-slow.md) explained the trade-off: contiguous arrays give us binary search for lookup and fast traversal, but insertion and deletion take linear time to shift elements and can easily invalidate iterators. Let's walk through how to use all four containers. We'll start with declarations and construction, try loading data in batches, and compare the ways to insert a single element. Then we'll see how the multi versions handle equivalent keys (keys the comparator considers equal). We'll cover the differences from `map` in [Where flat_map differs from map](07-flat-map-vs-map-differences.md).

## Four containers, two headers

`flat_map` and `flat_multimap` live in `<flat_map>`, while `flat_set` and `flat_multiset` live in `<flat_set>`. The split mirrors the headers for `map` and `set`, though when I write it myself I still reach for a single `#include` and then let the compiler tell me what I broke. Including only `<flat_map>` and then declaring a `flat_multiset` gives this output with g++:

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

When you already have a range in hand, you can use the `std::from_range` tag so you don't have to write out the `begin()` and `end()` iterators. Let's load the same data with duplicates into `flat_set` and `flat_multiset`, and also build a `flat_map` from two `vector`s using the `sorted_unique` tag:

<OnlineCompilerDemo
  title="Constructing three containers with initializer lists, from_range, and sorted_unique"
  source-path="code/examples/vol3/flat-containers/05_a.cpp"
  description="The program prints three lines. The first shows the flat_map built from two vectors with the sorted_unique tag. The second shows how flat_set removes duplicates when constructed with from_range. The third shows flat_multiset keeping the duplicates in the same input."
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

For the same `{3, 1, 2, 3, 1}`, `flat_set` removes one of each duplicate 1 and 3 after sorting, leaving 3 elements, while `flat_multiset` keeps them all, 5. The `flat_map` line takes a different path: it receives two already-sorted `vector`s, one for keys and one for values, plus the `std::sorted_unique` tag. The tag means “I promise you this data is already sorted according to the comparator and has no duplicate keys, so don't sort it again.” cppreference puts it plainly <RefLink :id="1" preview="cppreference, std::flat_set constructors" />: construction with the `sorted_unique` tag is constant time, while the version without the tag has to sort and deduplicate itself, N log N for N elements.

The counterpart to `sorted_unique` is `sorted_equivalent`, used on the multi versions: the data is already sorted but equivalent keys are allowed, so no deduplication. With the default `std::less<int>`, equivalent keys are keys with the same value. Both tags are new in C++23. My own rule is to use a tag only when the data really was moved over verbatim from another ordered container; otherwise I let it sort, because one extra sort buys me not having to guarantee anything myself.

::: warning
Using a tag means you've made a promise to the container on its behalf, and the container won't check it for you. cppreference says behavior is undefined if the data isn't actually sorted or has duplicates. On libstdc++ I passed `{1, 1, 2}` to a `flat_set` with `sorted_unique` and a `flat_multiset` with `sorted_equivalent` respectively, and nothing complained:

<OnlineCompilerDemo
  title="Passing duplicate keys to both tagged constructors"
  source-path="code/examples/vol3/flat-containers/05_d.cpp"
  description="Pass {1, 1, 2} without removing duplicates to a flat_set with sorted_unique and a flat_multiset with sorted_equivalent. Both 1s remain in the flat_set, but count(1) reports only one. Breaking the promise made by the tag leads to undefined behavior under the standard."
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

## insert_range: inserting a batch at once

`insert_range` is a member C++23 added to all associative containers, `std::map` and `std::set` included. The way it's implemented on flat containers is worth knowing, because it determines how the batch gets in. Here's how cppreference describes it <RefLink :id="2" preview="cppreference, std::flat_set::insert_range" />: the whole batch is appended to the end of the underlying container, then only the newly added segment is sorted, and finally the two sorted sequences are merged into one. For `flat_set` and `flat_map`, which accept only unique keys, the merge also keeps only one copy of each duplicate key. The complexity is N + M log M, where N is the number of existing elements and M is the size of the batch. Calling `insert` for each element would mean shifting elements in the middle every time. Merging the batch avoids those shifts.

Let's load a batch into each of `flat_map`, `flat_set`, and `flat_multiset`, then add a tagged version for `flat_map` to see what it does:

<OnlineCompilerDemo
  title="Loading data into four containers with insert_range"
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

There's one restriction: the range passed to `insert_range` must not overlap the container itself. cppreference lists that as undefined behavior too <RefLink :id="2" preview="cppreference, std::flat_set::insert_range" />. To insert a range taken from the same container, first copy it into a different container.

## Four ways to insert a single element into flat_map

In everyday code, we're more likely to insert elements one at a time. In `flat_map`, `insert`, `insert_or_assign`, `try_emplace`, and `operator[]` can all insert an element. They differ in what happens when the key already exists. Let's run all four side by side:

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

<StructureTrace kind="equal" />

Look at the order on the first line of output. We inserted b, a, d, b, a, c, d. Sorting groups the entries by key but preserves insertion order within each group, so 1 comes before 3 under b. As cppreference explains <RefLink :id="3" preview="cppreference, std::flat_multiset::equal_range" />, unhinted `insert` and `emplace` always insert at the upper bound. Equivalent elements therefore stay in insertion order unless you use a hinted `insert` or `emplace_hint` to put an element somewhere else.

`count` is really useful only on the multi versions; it returns the number of equivalent keys, and `count("z")` returns 0. `erase(key)` with a key removes all elements under that key at once and returns how many were removed, here 2; after that both a entries are gone and the other keys are unaffected. If you only want to remove one of them, you need `erase(iterator)`, and you can get an iterator from the range `equal_range` hands back.

The last group is `flat_multiset`: `equal_range(3)` hands back three 3s, and `count(3)` is 3. `lower_bound` and `upper_bound` have the semantics described above, and `upper_bound(3)` points to `end()` because 3 is the largest element. With that you've run through the usage of all four containers. The places where they differ from `map` don't come up in this article — for example, structured bindings with `auto&` won't compile, and there are no node handles — and the later article [Where flat_map differs from map](07-flat-map-vs-map-differences.md) covers those two kinds of differences specifically.

<ReferenceCard title="References">
  <ReferenceItem
    :id="1"
    author="cppreference.com"
    title="std::flat_set constructors"
    publisher="cppreference.com"
    chapter="Semantics and complexity of the sorted_unique tag"
    url="https://en.cppreference.com/w/cpp/container/flat_set/flat_set"
  />
  <ReferenceItem
    :id="2"
    author="cppreference.com"
    title="std::flat_set::insert_range"
    publisher="cppreference.com"
    chapter="How the append, sort, and merge steps work and what they cost"
    url="https://en.cppreference.com/w/cpp/container/flat_set/insert_range"
  />
  <ReferenceItem
    :id="3"
    author="cppreference.com"
    title="std::flat_multiset::equal_range"
    publisher="cppreference.com"
    chapter="Insertion order of equivalent elements"
    url="https://en.cppreference.com/w/cpp/container/flat_multiset/equal_range"
  />
</ReferenceCard>
