---
title: "Three Costs: No Subscript, Cache, Pointer Overhead"
description: "Part 4 of the data structures primer. A linked list buys insertion and deletion that only change pointers, and charges three costs: no subscript, so jumping to element #900,000 puts list more than four orders of magnitude behind vector; nodes scattered across the heap, so sequential traversal measures about 15x slower, the difference being the cache; and extra pointers every node carries, with a 4-byte int living in a 24-byte node. All four outputs are real runs on this machine, not retellings."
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
  source_hash: b583c02bfdc227f5adddd7071041a82df575884da884fd923bdf5c7348344299
  translated_at: '2026-12-18T08:40:00+00:00'
  engine: deepseek-flash
  token_count: 2583
---

# Three Costs: No Subscript, Cache, Pointer Overhead

At the end of the previous article we left one sentence: the list still has three costs of its own uncounted—no subscript, the cache penalty, and the extra pointer each node carries. The hundredfold gap in front-insertion timing compared only vector's expensive case with list's cheap case; to know the overall winner you have to lay out the other side too. In this article we'll count the three one by one, each backed by output from a real run, and when we're done you can look back and decide whether the linked list is worth it.

## No Subscript: Finding an Element Is Down to Asking the Way

Why does vector's `v[900000]` arrive in one step? Because the slots are contiguous, the address has a formula: base address plus 900000 times the slot width, computed with pure arithmetic. The linked list's nodes are scattered across the heap; where node #900000 lives, no formula can compute. We can only start at `head` and follow the slips 900,000 steps; that is the only road. So `std::list` simply has no `operator[]`, and writing `L[5]` doesn't even compile. The interface isn't offered because an O(1)-subscript linked list is genuinely impossible; if it were offered, every use would still start from the head.

We ran the comparison for real: access element #900,000 100 times each, using `std::next` on the list side, the standard spelling of walking n steps along the chain (real run on this machine):

```text
jump to elem #900000 x 100 tries | vector = 2 us | list = 164761 us
```

Let's read the numbers: for the same hundred jumps, list takes more than eighty thousand times as long as vector—more than four orders of magnitude. Worse, the cost of asking the way cannot be amortized: vector's moving is expensive only occasionally, and amortized it is constant; the linked list's way-asking is expensive every time—i steps is i steps, and the 10th ask costs as much real work as the 1,000,000th.

The previous article, [Insertion and Deletion Only Rewire Pointers](03-linked-list-insert-erase.md), left one caveat: the O(1) in linked-list insertion and deletion has “at a known position” as its subject, and finding the position is a separate matter. We've just put the timing numbers on the page, so the caveat has its measurement: position itself must be bought with O(n). The only positions you can jump to in one step are the two ends (`begin()` and `end()`); any position in between has to be walked to.

## The Cache Hurdle: The Price of Being Scattered Across the Heap

Sequential traversal is the linked list's most presentable job; let's count the second cost. Walking head to tail without a single detour, O(n), the same as vector—on the complexity table the two are even. But let's actually run it: each container holds 1,000,000 elements, summed head to tail, timed over 20 rounds (real run on this machine):

```text
walk 1000000 elems x 20 rounds | vector = 2462 us | list = 37271 us | sink = 19999980000000
```

Same 1,000,000 elements, the same single pass, and list is about 15x slower. Same complexity, but a constant that differs by an order of magnitude—the difference is the cache. The `sink` in the output's last column is the accumulated sum of the two containers' results over the twenty rounds. That number equals 2 times 20 times the sum from 0 to 999999, which confirms both sides walked from head to tail.

A CPU does not fetch memory byte by byte; it moves whole cache lines (usually 64 bytes). Vector's 1,000,000 `int`s are packed into about 4 MB of contiguous memory: one cache miss brings 64 bytes into cache, all 16 `int`s are inside, and the next 15 accesses are all hits. And the access pattern is strictly increasing addresses; the hardware prefetcher recognizes the rhythm and brings later lines in early, so the data is already in place by the time the CPU actually needs it. Traversing a vector, we barely wait.

How scattered the linked list's nodes live, the address list shows us directly. A `std::list` holding 8 elements, printing each element's address (real run on this machine):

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

The third cost is the most blunt, and it lands on memory. Nodes have to carry slips, and the slips themselves take up space. We measured two hand-written nodes and two standard containers: the doubly linked list's node is called `DNode`, the singly linked list's `SNode` (real run on x64 on this machine):

```text
sizes: int=4 ptr=8 DNode=24 SNode=16 std::list<int>=16 std::forward_list<int>=8
```

Let's do the arithmetic with `DNode`: it's a doubly linked list node—the data plus two pointers, `next` and `prev`; a 4-byte `int` plus 16 bytes of pointers plus 4 bytes of alignment padding makes 24 bytes per node. Storing 4 bytes of data in a 24-byte house: six times the overhead. The singly linked list's `SNode` drops one `prev` and comes in at 16 bytes, still four times. The `std::list` node has the same “one value plus two pointers” build; that's just how it has to be built.

The good news is that the ratio thins out as elements grow. Storing `int`, the pointers take up most of the node; store a 1 KB struct and the pointers are only one and a half percent. So the claim that linked lists have big memory overhead needs a condition: dense scenes of small elements are the disaster zone, and those same scenes also eat the cache loss from the previous section—the two weak spots often show up together.

The last two numbers in the output also deserve a look. The `std::list<int>` object itself is only 16 bytes: inside it are a pointer to the head node and an element count, while `next` and `prev` live in the heap nodes, so it's quite slim. `std::forward_list<int>` saves more, a single pointer at 8 bytes. But the singly linked list saves harder still: it doesn't even provide `size()`. To count its own elements it can only walk the whole chain, O(n), so the standard simply withholds the interface. Savings this deep change even the API—we've counted what the linked list pays for its structure down to the edge.

With the three costs counted, we look back at the linked list's most valuable property: a node lives at the same address from birth to death. No subscript, cache loss, and extra pointers buy you never moving house, so pointers, references, and iterators to a node aren't invalidated by other insertions and deletions. What never moving house really means is what the next article shows with the post-erase address experiment and `splice`; see [Address Stability and splice](05-stable-address-and-splice.md).

## References

- [cppreference: std::list](https://en.cppreference.com/w/cpp/container/list): the interface note explaining there is no `operator[]`, and the complexity guarantees
- [cppreference: std::forward_list](https://en.cppreference.com/w/cpp/container/forward_list): the singly linked list, and the design note on the absence of `size()`
- [MSVC STL's list source](https://github.com/microsoft/STL/blob/main/stl/inc/list): the two members `_Myhead` (pointer to the head node) and `_Mysize` (element count)
- In this volume: [Insertion and Deletion Only Rewire Pointers](03-linked-list-insert-erase.md) — the front-insertion timing and the known-position caveat that this article picks up
- In this volume: [Deep Dive into vector: Three Pointers, Reallocation, and Iterator Invalidation](../03-vector-deep-dive.md) — the full comparison from the contiguous-storage side
