---
title: "Three Costs: No Subscript, Cache, Pointer Overhead"
description: "Part 4 of the data structures primer. Inserting and erasing by rewiring pointers comes at a cost. With no indexing, list takes over four orders of magnitude longer than vector to reach element #900,000. Nodes scattered across the heap make poor use of the cache, slowing sequential traversal by a factor of about 15 in our test. And each node carries extra pointers, so a 4-byte int occupies a 24-byte node."
chapter: 7
order: 4
tags:
  - host
  - cpp-modern
  - 容器
  - 基础
  - 入门
  - beginner
difficulty: beginner
platform: host
reading_time_minutes: 8
prerequisites:
  - "Nodes and Pointers: Tear Out Contiguity"
  - "Insertion and Deletion Only Rewire Pointers"
related:
  - "Address Stability and splice"
  - "Deep Dive into vector: Three Pointers, Reallocation, and Iterator Invalidation"
cpp_standard: [11]
current_status:
  title: Polishing in progress
  detail: This is an early LLM-written draft, published to gather feedback
  variant: polishing
translation:
  source: documents/vol3-standard-library/containers/primer/04-linked-list-three-costs.md
  source_hash: ebb1c19ce194d44f1ac9aeb2f9d25ca13d5a1a91675afc97492b52eb63901ee6
  translated_at: '2026-12-29T06:41:34+00:00'
  engine: anthropic
  token_count: 2198
---

# Three Costs: No Subscript, Cache, Pointer Overhead

At the end of the previous article, we still had three costs to consider: a list has no subscript operator, makes poor use of the cache, and stores extra pointers in each node. The hundredfold gap we saw in front insertion compared an expensive operation for vector with a cheap one for list. To judge the overall trade-off, we need to look at the other side, too. We'll go through the output for each of those costs in turn, then you can decide whether a linked list is worth it.

## No Subscript: Finding an Element Is Down to Asking the Way

Why can we get straight to `v[900000]` in a vector? Because the slots are contiguous, we can calculate the address: the base address plus 900000 times the slot width. A linked list's nodes are scattered across the heap. No formula tells us where node #900000 lives. We have to start at `head` and follow the slips for 900,000 steps. That's why `std::list` has no `operator[]`, and `L[5]` won't even compile <RefLink :id="1" preview="cppreference, std::list" />. A linked list can't offer O(1) indexing. Even if it provided that operator, we'd still have to walk from the head on every call.

Let's access element #900,000 a hundred times in each container. For the list, we'll use `std::next`, the standard way to walk n steps along the chain:

```text
jump to elem #900000 x 100 tries | vector = 2 us | list = 164761 us
```

Let's read the numbers: for the same hundred jumps, list takes more than eighty thousand times as long as vector—more than four orders of magnitude. Worse, the cost of asking the way cannot be amortized: vector's moving is expensive only occasionally, and amortized it is constant; the linked list's way-asking is expensive every time—i steps is i steps, and the 10th ask costs as much real work as the 1,000,000th.

The previous article, [Insertion and Deletion Only Rewire Pointers](03-linked-list-insert-erase.md), left one caveat: the O(1) in linked-list insertion and deletion has “at a known position” as its subject, and finding the position is a separate matter. We've just put the timing numbers on the page, so the caveat has its measurement: position itself must be bought with O(n). The only positions you can jump to in one step are the two ends (`begin()` and `end()`); any position in between has to be walked to.

<StructureTrace kind="access" />

## The Cache Hurdle: The Price of Being Scattered Across the Heap

For the second cost, let's give the linked list its best shot: sequential traversal. A single pass from head to tail takes O(n) time, just as it does for vector. On paper, that's a tie. Let's put 1,000,000 elements in each container and time 20 rounds of summing them from start to finish:

```text
walk 1000000 elems x 20 rounds | vector = 2462 us | list = 37271 us | sink = 19999980000000
```

Same 1,000,000 elements, the same single pass, and list is about 15x slower. Same complexity, but a constant that differs by an order of magnitude—the difference is the cache. The `sink` in the output's last column is the accumulated sum of the two containers' results over the twenty rounds. That number equals 2 times 20 times the sum from 0 to 999999, which confirms both sides walked from head to tail.

A CPU does not fetch memory byte by byte; it moves whole cache lines (usually 64 bytes). Vector's 1,000,000 `int`s are packed into about 4 MB of contiguous memory: one cache miss brings 64 bytes into cache, all 16 `int`s are inside, and the next 15 accesses are all hits. And the access pattern is strictly increasing addresses; the hardware prefetcher recognizes the rhythm and brings later lines in early, so the data is already in place by the time the CPU actually needs it. Traversing a vector, we barely wait.

To see how far apart the nodes are, let's put 8 elements in a `std::list` and print each element's address:

```text
list of 8, element addresses:
  [ 0] 0000019B99206B80
  [ 1] 0000019B99206BC0
  [ 2] 0000019B99206C00
  [ 3] 0000019B99206C20
  [ 4] 0000019B99206C40
  [ 5] 0000019B99206C60
  [ 6] 0000019B991FEBB0
  [ 7] 0000019B991FE670
```

Read this output: the first six nodes happened to land in the same neighborhood, while the seventh and eighth were assigned to another street more than 30 KB away. That's already good luck—on consecutive `push_back`s the allocator habitually piles same-sized blocks in one place. And this is only 8 nodes; on a million-node chain, the physical addresses are all over the map. Every step, the address `next` points to is a jump: a node is 24 bytes, not enough to fill a cache line, so one miss serves exactly one element. The jumped-to addresses follow no pattern, leaving the prefetcher no help. One cache miss per element—the 15x gap is accumulated layer by layer.

![Cache view: vector's contiguous slots let one cache line serve several elements along the way; linked-list nodes are scattered across the heap, one jump per step](./asset/04-linked-list-three-costs/cache-locality.drawio)

I'd like you to take one lesson away on its own: same complexity, different physical layout, and performance can differ by an order of magnitude. From now on, in any discussion of linked lists versus arrays, locality is the hidden variable you cannot get around; we'll keep coming back to it when we talk about container choice and data-structure design.

## The Extra Pointers Every Node Carries

The third cost is easy to measure: memory. Each node has to carry its slips, and those slips take up space. Let's measure two node types of our own and two standard containers. We'll call the doubly linked node `DNode` and the singly linked node `SNode`:

```text
sizes: int=4 ptr=8 DNode=24 SNode=16 std::list<int>=16 std::forward_list<int>=8
```

Let's do the arithmetic with `DNode`: it's a doubly linked list node—the data plus two pointers, `next` and `prev`; a 4-byte `int` plus 16 bytes of pointers plus 4 bytes of alignment padding makes 24 bytes per node. Storing 4 bytes of data in a 24-byte house: six times the overhead. The singly linked list's `SNode` drops one `prev` and comes in at 16 bytes, still four times. The `std::list` node has the same “one value plus two pointers” build; that's just how it has to be built.

The good news is that the ratio thins out as elements grow. Storing `int`, the pointers take up most of the node; store a 1 KB struct and the pointers are only one and a half percent. So the claim that linked lists have big memory overhead needs a condition: dense scenes of small elements are the disaster zone, and those same scenes also eat the cache loss from the previous section—the two weak spots often show up together.

Take a look at the last two numbers in the output. The `std::list<int>` object itself occupies just 16 bytes: a pointer to the head node and an element count <RefLink :id="2" preview="Microsoft STL Team, stl/inc/list in microsoft/STL" />. The `next` and `prev` pointers live in the nodes on the heap. `std::forward_list<int>` is even smaller, just one 8-byte pointer. The singly linked list goes so far as to omit `size()`. Counting its elements would require an O(n) walk through the entire list, so the standard leaves that function out <RefLink :id="3" preview="cppreference, std::forward_list" />. We've now traced the cost of the linked list's layout all the way to its public interface.

With the three costs counted, we look back at the linked list's most valuable property: a node lives at the same address from birth to death. No subscript, cache loss, and extra pointers buy you never moving house, so pointers, references, and iterators to a node aren't invalidated by other insertions and deletions. What never moving house really means is what the next article shows with the post-erase address experiment and `splice`; see [Address Stability and splice](05-stable-address-and-splice.md).

For the full comparison from the contiguous-storage side, see [Deep Dive into vector: Three Pointers, Reallocation, and Iterator Invalidation](../03-vector-deep-dive.md) in this volume.

<ReferenceCard title="References">
  <ReferenceItem
    :id="1"
    author="cppreference.com"
    title="std::list"
    publisher="cppreference.com"
    chapter="The interface without operator[] and the complexity guarantees"
    url="https://en.cppreference.com/w/cpp/container/list"
  />
  <ReferenceItem
    :id="2"
    author="Microsoft STL Team"
    title="_Myhead and _Mysize in the list header"
    publisher="microsoft/STL repository"
    :year="2026"
    chapter="The _Myhead (pointer to the head node) and _Mysize (element count) members on the main branch"
    url="https://github.com/microsoft/STL/blob/main/stl/inc/list"
  />
  <ReferenceItem
    :id="3"
    author="cppreference.com"
    title="std::forward_list"
    publisher="cppreference.com"
    chapter="The singly linked list and the rationale for omitting size()"
    url="https://en.cppreference.com/w/cpp/container/forward_list"
  />
</ReferenceCard>
