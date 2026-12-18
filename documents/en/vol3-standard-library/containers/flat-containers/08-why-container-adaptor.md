---
title: "Why flat containers are built as adaptors: where the underlying container comes from"
description: "The identity of flat_map and flat_set in the standard is container adaptor, the same class as stack and queue, with the underlying container as a template parameter. This article draws on the original text of proposal P0429 to explain what this design is after: why the proposer thought restricting it to vector was wrong, why the requirement was relaxed to any random-access sequence container, why reserve and capacity were removed in a revision, and what interface consequences the adaptor identity brings."
chapter: 7
order: 8
tags:
  - host
  - cpp-modern
  - intermediate
  - 容器
difficulty: intermediate
platform: host
reading_time_minutes: 10
prerequisites:
  - "Deep Dive into map and set: Red-Black Trees, Heterogeneous Lookup, and Node Handles"
  - "How flat_map differs from map: two arrays, proxy references, and no node handles"
related:
  - "Replacing the Underlying Containers of a flat Container: KeyContainer and MappedContainer"
  - "Why keys and values are split into two arrays: a debate over proxy references"
cpp_standard: [23]
contributors:
  - github: Charliechen114514
    roles: [author, maintain]
    note:
      zh: "文章撰写与长期维护"
      en: "Article writing and ongoing maintenance"
translation:
  source: documents/vol3-standard-library/containers/flat-containers/08-why-container-adaptor.md
  source_hash: 724a95abcee0a3c761dff2a68016fd7e3f1e95b2442f295392c21c63d420f00c
  translated_at: '2026-12-18T08:40:00+00:00'
  engine: deepseek-flash
  token_count: 3637
---

# Why flat containers are built as adaptors: where the underlying container comes from

[The next article](09-custom-underlying-container.md) walks you through changing `flat_map`'s underlying container from `std::vector` to `std::deque`, `std::string`, and even `std::array`. Before doing that, one question is worth stopping for: `std::map`'s underlying storage is a hard-coded red-black tree that you can't replace, so why did the standard leave this opening for flat containers in the first place? The answer is written in their identity. The declaration on cppreference's [`std::flat_map` page](https://en.cppreference.com/w/cpp/container/flat_map) has five template parameters, the last two being `KeyContainer` and `MappedContainer`, both defaulting to `vector`. The standard puts `flat_map` and `flat_set` in the container adaptor category, sitting in the same row as `std::stack` and `std::queue`: an adaptor holds no data itself; it outsources storage to the container named by the template parameter and only maintains one sorted invariant on top. This article looks at what that design is after, based on the original text of proposal P0429 (proposer: Zach Laine) plus measurements on this machine.

## Why the proposer insisted on making it an adaptor

The container adaptor identity appears twice in the proposal. The first time is in section 3.2.2 of P0429R0, where the proposer lists the interface changes relative to `map` and says two of them are optional: an overload accepting an already-sorted sequence, and making `flat_map` a container adaptor. For both changes he gives the same motive in one sentence: to add opportunities for optimization. By section 3.2.3 he expands on the reasoning, and we'll translate it here.

`vector` is of course a very good candidate, but restricting `flat_map`'s storage to `vector` alone would be a mistake (the original says "would be a mistake"); there are plenty of other suitable choices, each fitting a particular kind of use. Counting them, he gives three examples. One is when the user already has a small-buffer `vector`-like implementation, such as LLVM's `SmallVector`, where data sits directly inside the object when there are few elements and never touches the heap, or `boost::container::small_vector`. Another is when the user already knows the upper bound N on the element count and wants to avoid heap allocation entirely; the proposer says they can switch to `boost::container::static_vector`. He closes by saying the user's own performance requirements decide which is best, a sentence the standard couldn't make for them but a template parameter can.

There is one stranger use case the proposer devotes its own paragraph to. Some users don't care whether the code using `flat_map` keeps the strong or the weak exception guarantee; for them, you can swap in an underlying container that always moves, even if a move may throw. Insertion then gets faster, and the performance curve can approach that of the custom sorted pair array for `<int, int>` in the benchmark chart earlier in the proposal. I noticed the proposer also admits this is not what most users want, but writes that there are many such niche uses, and implementations with hard-coded underlying storage don't take good care of them.

## From contiguous containers only to any sequence container

How far the adaptor opening goes was itself revised in the proposal. Section 3.2.3 of P0429R0 requires the underlying container to be a contiguous container, and section 3.2.6 further requires it to support `capacity()`, `reserve()`, and `shrink_to_fit()`. In the revision history of P0429R9, the change from R0 to R1 is written in one English sentence, "Drop the requirement on container contiguity, sequence container will do", meaning the contiguity requirement is dropped and a sequence container is enough. The same batch of changes also removes `capacity()`, `reserve()`, and `shrink_to_fit()` from the container requirements and from `flat_map`'s interface; we'll cover the removal of capacity separately in the next section.

What requirements remain after the loosening? The body of P0429R6 gives a ready answer: any sequence container whose iterators support random access can instantiate `flat_map`, and the proposal specifically says both `vector` and `deque` work. cppreference's current requirements on `KeyContainer` and `MappedContainer` match that sentence, plus one extra specific to `flat_map`: the two underlying containers' `size()` and `max_size()` don't throw. So after the opening is widened, `vector` and `deque` are safely usable; `std::list` is a sequence container but its iterators are only bidirectional and can't jump to the midpoint binary search needs, so it can't get in; whether `std::string` can get in depends on whether its `char` element type matches the key type. Which requirement blocks which, and what the errors look like, are shown one case at a time in [the next article](09-custom-underlying-container.md); we don't run experiments here.

The proposal went through LEWG review early on; reading the R9 revision history, I see it was later handed to LWG for wording, and [the history article](01-history-of-flat-containers.md) introduced what each of the two groups handles. Splitting keys and values from one array of pairs into two arrays, and changing the template parameters from a single `Container` to `KeyContainer` and `MappedContainer`, was settled in P0429R2; the story behind that change is covered in [Why keys and values are split into two arrays](06-why-keys-values-split.md).

## The removal of reserve and capacity, and whether they came back

The revision just mentioned leaves one loose end worth your attention. In R0's design, `flat_map` came with `capacity()`, `reserve()`, and `shrink_to_fit()`, with the semantics of `vector`'s members of the same name. R1 removed all three, from the container requirements and from `flat_map`'s interface. So C++23's `flat_map` doesn't have them, and that comes from the R1 revision history; the proposer removed them deliberately. He didn't expand on the reason in this batch of changes, so we won't fill it in for him.

The implementation on this machine doesn't have them either. I wrote a two-line probe, one calling `m.reserve(100)` and one calling `m.capacity()`, and neither compiles under libstdc++:

```terminal
$ g++ -std=c++23 -o fm_reserve_probe fm_reserve_probe.cpp
fm_reserve_probe.cpp:6:7: error: 'class std::flat_map<int, int>' has no member named 'reserve'
    6 |     m.reserve(100);
      |       ^~~~~~~
$ g++ -std=c++23 -o fm_cap_probe fm_cap_probe.cpp
fm_cap_probe.cpp:5:23: error: 'class std::flat_map<int, int>' has no member named 'capacity'
    5 |     std::size_t c = m.capacity();
      |                       ^~~~~~~~
```

Whether C++26 brought them back: while writing this article I looked at cppreference's `std::flat_map` page online (checked December 2026, page revision 191364). The Capacity section lists only `empty`, `size`, and `max_size`; the C++26 changes marked on the page are constexpr support and a defect fix backported to C++23 (P3567R2, fixing the behavior of several member functions of the flat-container adaptors), with no sign of `reserve` and `capacity` coming back. To do anything about capacity, the opening you have now is the adaptor identity itself — for example, using `std::array` as the underlying container in [the next article](09-custom-underlying-container.md), where capacity is fixed at compile time and `reserve` isn't needed at all.

## What else the adaptor identity implies

The two underlying containers can be different types. `KeyContainer` and `MappedContainer` are two independent template parameters, and the standard doesn't require them to be the same type; that was settled when P0429R2 split storage into two, and what the adaptor manages is two independent stores. In actual code, keys are often small trivially copyable types, and keeping them in a `vector` is friendliest to binary search; values may be large objects, and you can absolutely spell the two separately if you want another storage. [The next article](09-custom-underlying-container.md) has a compilable example with `vector` for keys and `deque` for values; we won't repeat it here.

Now look at `extract` and `replace`: they move the entire underlying container. Section 3.2.4 of P0429R0 records an interface change: `map`'s `extract()`, which moves one node at a time, is replaced by a version that moves the whole storage, and the `insert` overload that takes nodes is replaced by `replace`, which moves in a whole underlying container. The reason the proposer gives is the batch-insertion formula (N is the number of elements already in the container, M is the number to insert): inserting one at a time is O(M·log(N+M)), while appending and then sorting once is close to O(N); we worked that out in full in [Why insertion and deletion in flat containers are slow](04-why-insert-is-slow.md). The adaptor hands storage over to the underlying container completely, so a `replace` that moves the whole underlying container is legal; it returns the same optimization opportunity to the user without breaking the container's own sorted invariant.

The adaptor does not satisfy the requirements for an allocator-aware container. Section 3.2.5 of P0429R0 says that only when the underlying container is allocator-aware (that is, it has an allocator template parameter and all allocation and deallocation go through the allocator) do the standard's clauses about allocator-aware containers apply to `flat_map` itself. The weight of that sentence is in the two that follow: when the underlying container is modified, the validity of `flat_map`'s iterators is not guaranteed, and the whole set of exception-safety guarantees for associative containers doesn't apply to it either. When you pick an underlying container for `flat_map`, allocator and exception-safety matters follow the container: whatever the container provides, `flat_map` inherits, and the adaptor no longer covers for it.

## There really are two container objects inside the adaptor

Whether two container objects really lie inside the adaptor, we'll expose with type assertions and addresses. `static_assert` checks at compile time that `key_container_type` and `mapped_container_type` are exactly `std::vector<int>`, and at run time we print the two starting addresses from `keys().data()` and `values().data()`:

<OnlineCompilerDemo
  title="Confirming two independent container objects inside the adaptor"
  source-path="code/examples/vol3/flat-containers/08_adaptor_members.cpp"
  description="After running, see both type assertions pass, confirming the underlying containers are the default vector from the declaration, and then see that the starting addresses of the key array and the value array are two different values. The addresses change on every run."
  run-options="-Wextra -Wall -std=c++23"
  allow-run
>

```cpp
#include <flat_map>
#include <iostream>
#include <type_traits>
#include <vector>

int main() {
    static_assert(std::is_same_v<std::flat_map<int, int>::key_container_type, std::vector<int>>);
    static_assert(std::is_same_v<std::flat_map<int, int>::mapped_container_type, std::vector<int>>);
    std::flat_map<int, int> m;
    m.emplace(1, 10);
    m.emplace(2, 20);
    std::cout << "key_container_type 是 vector<int>: "
              << std::is_same_v<std::flat_map<int, int>::key_container_type, std::vector<int>> << '\n';
    std::cout << "mapped_container_type 是 vector<int>: "
              << std::is_same_v<std::flat_map<int, int>::mapped_container_type, std::vector<int>> << '\n';
    std::cout << "keys().data()=" << (void*)m.keys().data()
              << " values().data()=" << (void*)m.values().data() << '\n';
}
```

</OnlineCompilerDemo>

```terminal
$ ./adaptor_members
key_container_type 是 vector<int>: 1
mapped_container_type 是 vector<int>: 1
keys().data()=0x61d8288fe060 values().data()=0x61d8288fe020
```

The two `static_assert` lines leave no trace in the terminal; compiling successfully is their output. The two `data()` addresses being different shows that keys and values really are two independent container objects; the addresses being adjacent is just the allocator happening to place them in the same block of memory. The exact values on your run will differ; two different addresses are enough.

## References

- [std::flat_map — cppreference](https://en.cppreference.com/w/cpp/container/flat_map) (container adaptor identity, template parameter requirements, member list)
- [P0429R9: A Standard flat_map revision history — open-std](https://www.open-std.org/jtc1/sc22/wg21/docs/papers/2022/p0429r9.pdf) (section 0.1 is organized under "Changes from R..." headings; the R9 section is word for word identical to R8, so there is no separate R8 section)
- [P1222R4: flat_set — wg21](https://wg21.link/p1222) (the `flat_set` proposal page)
