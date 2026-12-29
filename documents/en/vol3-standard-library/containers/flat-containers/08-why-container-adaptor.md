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
  - "What flat_map Does Differently from map: Two Arrays, Proxy References, and No Node Handles"
related:
  - "Replacing the Underlying Containers of a flat Container: KeyContainer and MappedContainer"
  - "Why Keys and Values Are Split into Two Arrays: An Argument over Proxy References"
cpp_standard: [23]
contributors:
  - github: Charliechen114514
    roles: [author, maintain]
    note:
      zh: "文章撰写与长期维护"
      en: "Article writing and ongoing maintenance"
translation:
  source: documents/vol3-standard-library/containers/flat-containers/08-why-container-adaptor.md
  source_hash: adfbfbeca4ba78418a2799e7ed54b3ab37b94b284f298bff728adf6ae41f3453
  translated_at: '2026-12-29T06:41:33+00:00'
  engine: anthropic
  token_count: 3180
---

# Why flat containers are built as adaptors: where the underlying container comes from

[The next article](09-custom-underlying-container.md) will walk you through changing the underlying container. Before we do that, why can we choose the storage for a flat container when we can't replace the red-black tree behind `std::map`? The answer lies in how the standard classifies these containers. The declaration on cppreference's `std::flat_map` page <RefLink :id="1" preview="cppreference, std::flat_map" /> has five template parameters. The last two, `KeyContainer` and `MappedContainer`, both default to `vector`. The standard puts `flat_map` and `flat_set` in the same category as `std::stack` and `std::queue`: container adaptors. An adaptor delegates storage to the container specified by a template parameter. In this case its own job is to keep the keys sorted. Let's read Zach Laine's proposal P0429 to see why he chose this design.

## Why the proposer insisted on making it an adaptor

The proposal brings up the idea of a container adaptor twice. The first mention is in section 3.2.2 of P0429R0 <RefLink :id="2" preview="Zach Laine, A Standard flat_map, P0429R0, 2016" />. The author lists the changes to `map`'s interface and singles out two as optional: overloads accepting an already sorted sequence and making `flat_map` a container adaptor. He gives both the same motivation: to allow more opportunities for optimization. Let's look at his reasoning in section 3.2.3 in plain English.

`vector` is an excellent candidate, but in the author's words, restricting `flat_map` to `vector` “would be a mistake.” Plenty of other choices suit particular uses. Let's look at three examples. You might already have a `vector`-like implementation with a small buffer, such as LLVM's `SmallVector` or `boost::container::small_vector`. With just a few elements, it stores the data inside the object without touching the heap. Or you might know the upper bound N on the number of elements and want to avoid heap allocations altogether. For that case, the author suggests `boost::container::static_vector`. He concludes that your performance requirements determine the best choice. The standard can't make that decision for you, but a template parameter lets you make it yourself.

The author devotes a separate paragraph to a more unusual case. Some users don't need either the strong or the weak exception guarantee in the code that uses `flat_map`. They could choose an underlying container that always moves elements, even if a move might throw. Insertion would then be faster, with a performance curve approaching that of the sorted array of custom `<int, int>` pairs in the proposal's earlier benchmark chart. The author acknowledges that most users don't need this, but he points out that there are many such niche uses that a fixed storage layout would serve poorly.

## From contiguous containers only to any sequence container

The proposal itself changed which containers the adaptor could accept. Section 3.2.3 of P0429R0 required a contiguous container, and section 3.2.6 also required `capacity()`, `reserve()`, and `shrink_to_fit()`. The revision history in P0429R9 <RefLink :id="4" preview="Zach Laine, A Standard flat_map, P0429R9, 2022" /> lists this change from R0 to R1: “Drop the requirement on container contiguity, sequence container will do.” The storage no longer had to be contiguous. The same revision removed `capacity()`, `reserve()`, and `shrink_to_fit()` from both the container requirements and `flat_map`'s interface. We'll look at the removal of capacity in the next section.

What requirements remained? P0429R6 <RefLink :id="3" preview="Zach Laine, A Standard flat_map, P0429R6, 2019" /> gives a direct answer: any sequence container that supports random-access iteration can be used to instantiate `flat_map`. It explicitly names `vector` and `deque`. The current cppreference requirements for `KeyContainer` and `MappedContainer` <RefLink :id="1" preview="cppreference, std::flat_map" /> agree, with one extra condition specific to `flat_map`: `size()` and `max_size()` must not throw on either underlying container. So `vector` and `deque` both work. `std::list` is a sequence container, but its bidirectional iterators can't jump to the midpoint for binary search, which rules it out. Whether `std::string` works depends on whether its element type, `char`, matches the key type. We'll save the experiments for [the next article](09-custom-underlying-container.md), where we'll try each container and see which requirement it runs up against and what the errors look like.

LEWG reviewed the early proposal. The R9 revision history shows that LWG later took over the wording. We introduced the work of both groups in [the history article](01-history-of-flat-containers.md).

## The removal of reserve and capacity, and whether they came back

The revision just mentioned leaves one loose end worth your attention. In R0's design, `flat_map` came with `capacity()`, `reserve()`, and `shrink_to_fit()`, with the semantics of `vector`'s members of the same name. R1 removed all three, from the container requirements and from `flat_map`'s interface. So C++23's `flat_map` doesn't have them, and that comes from the R1 revision history; the proposer removed them deliberately. He didn't expand on the reason in this batch of changes, so we won't fill it in for him.

Our local implementation doesn't have them either. Let's try two calls, `m.reserve(100)` and `m.capacity()`. Neither compiles with libstdc++:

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

Did C++26 bring them back? While writing this article, we checked cppreference's `std::flat_map` page <RefLink :id="1" preview="cppreference, std::flat_map" /> (December 2026, page revision 191364). Under Capacity it lists only `empty`, `size`, and `max_size`. The changes marked C++26 are constexpr support and a defect correction applied retroactively to C++23 (P3567R2, which fixes the behavior of several flat container adaptor member functions). There's no sign of `reserve` or `capacity` returning. For now, the adaptor design itself gives us control over capacity. In [the next article](09-custom-underlying-container.md), for example, we'll use `std::array` as the underlying container. Its capacity is fixed at compile time, so we don't need `reserve` at all.

## What else the adaptor identity implies

The two underlying containers can have different types. `KeyContainer` and `MappedContainer` are independent template parameters, and the standard doesn't require them to name the same type. P0429R2 settled this when it split storage into two independent containers for the adaptor to manage. In practice, keys are often small, trivially copyable types that work well in a `vector` for binary search. The values may be large objects that you'd rather store some other way. You can choose each container separately. [The next article](09-custom-underlying-container.md) has a working example with `vector` for keys and `deque` for values.

Now look at `extract` and `replace`: they move the entire underlying container. Section 3.2.4 of P0429R0 records an interface change: `map`'s `extract()`, which moves one node at a time, is replaced by a version that moves the whole storage, and the `insert` overload that takes nodes is replaced by `replace`, which moves in a whole underlying container. The reason the proposer gives is the batch-insertion formula (N is the number of elements already in the container, M is the number to insert): inserting one at a time is O(M·log(N+M)), while appending and then sorting once is close to O(N); we worked that out in full in [Why insertion and deletion in flat containers are slow](04-why-insert-is-slow.md). The adaptor hands storage over to the underlying container completely, so a `replace` that moves the whole underlying container is legal; it returns the same optimization opportunity to the user without breaking the container's own sorted invariant.

The adaptor doesn't meet the requirements for an allocator-aware container. Section 3.2.5 of P0429R0 says that only the underlying containers are allocator-aware (they take an allocator template parameter and delegate allocation and deallocation to it). The standard's requirements for allocator-aware containers don't apply to `flat_map` itself. The next two sentences spell out the consequences. When the underlying containers change, `flat_map` doesn't guarantee that its iterators remain valid. The exception-safety guarantees for associative containers don't apply to it either. When you choose the underlying containers for `flat_map`, you also choose how allocation and exception safety work. `flat_map` inherits what those containers provide and adds no guarantees of its own.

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

<StructureTrace kind="adaptor" />

<ReferenceCard title="References">
  <ReferenceItem
    :id="1"
    author="cppreference.com"
    title="std::flat_map"
    publisher="cppreference.com"
    chapter="Classification as a container adaptor, template parameter requirements, and list of members"
    url="https://en.cppreference.com/w/cpp/container/flat_map"
  />
  <ReferenceItem
    :id="2"
    author="Zach Laine"
    title="A Standard flat_map (P0429R0)"
    publisher="WG21"
    :year="2016"
    chapter="Sections 3.2.2 through 3.2.6 on the rationale for a container adaptor and the original contiguity requirement"
    url="https://www.open-std.org/jtc1/sc22/wg21/docs/papers/2016/p0429r0.pdf"
  />
  <ReferenceItem
    :id="3"
    author="Zach Laine"
    title="A Standard flat_map (P0429R6)"
    publisher="WG21"
    :year="2019"
    chapter="Wording allowing instantiation with any random-access sequence container"
    url="https://www.open-std.org/jtc1/sc22/wg21/docs/papers/2019/p0429r6.pdf"
  />
  <ReferenceItem
    :id="4"
    author="Zach Laine"
    title="A Standard flat_map (P0429R9)"
    publisher="WG21"
    :year="2022"
    chapter="Revision history in section 0.1, identical in R8 and R9, with no separate entry for R8"
    url="https://www.open-std.org/jtc1/sc22/wg21/docs/papers/2022/p0429r9.pdf"
  />
</ReferenceCard>
