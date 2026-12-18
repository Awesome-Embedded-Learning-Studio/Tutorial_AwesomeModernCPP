---
title: "Address Stability and splice"
description: "Part 5 of the data structures primer. The linked list pays three costs and buys back one thing: a node lives at the same address from birth to death. This article uses two real runs on this machine as evidence: erase one node from the middle and the other 7 nodes' addresses don't budge a single digit; splice cuts three nodes from one chain onto another, their addresses not changing by a single character, with the work spent only on the nodes being cut. The end answers when it is the linked list's turn."
chapter: 7
order: 5
tags:
  - host
  - cpp-modern
  - 容器
  - 基础
  - 入门
  - beginner
difficulty: beginner
platform: host
reading_time_minutes: 9
prerequisites:
  - "Insertion and Erasure Only Rewire Pointers"
  - "Three Costs: No Subscript, Cache, Pointer Overhead"
related:
  - "deque, list, and forward_list: Three Alternatives to vector"
  - 'Container Adapters: How stack, queue, and priority_queue Are "Wrapped"'
cpp_standard: [11]
current_status:
  title: Polishing in progress
  detail: This is an early LLM-written draft, published to gather feedback
  variant: polishing
translation:
  source: documents/vol3-standard-library/containers/primer/05-stable-address-and-splice.md
  source_hash: d02aa516e76ab3f25f21b14552125e2852ceb87f83c81acaf96244bb48609476
  translated_at: '2026-12-18T08:40:00+00:00'
  engine: deepseek-flash
  token_count: 3303
---

# Address Stability and splice

Last time we counted the linked list's costs all the way to the edge. With the three costs laid out side by side, you can't help but ask: paying this much, what did we actually buy? The answer is the linked list's most valuable property: **a node lives at the same address from birth to death**. Where a node lands when it is `new`ed, that is where it stays until it is `delete`d; other nodes come and go, and its address doesn't change a single digit.

Let's call it never moving house. Pointers, references, and iterators that point at a node all find it by address. If the node doesn't move house, they won't be invalidated by other insertions and erasures. Contrast the dynamic array: when it grows, it moves house, and all the old addresses are voided — exactly the opposite direction. Claims need proof: this article uses two real runs as evidence; once you've seen them, you can decide whether this trade is worth it.

On other containers this property is hard to match; go ahead and compare them one by one. The elements of `std::vector` move in batches as it grows and as you insert or erase in the middle. The linked list is the reverse: once a node is born, its address is bound to it; whoever comes and goes doesn't disturb it. The two experiments in this article, one on erasure and one on splicing, press this property from both ends.

## Erase a Node from the Middle and See Who Moved House

First experiment: a `std::list` holds 8 elements. Erase the middle node holding 4, then print the address of each remaining node. The list of the 8 addresses before the erase is in [Three Costs: No Subscript, Cache, Pointer Overhead](04-linked-list-three-costs.md); keep it open and count along. Here is the output after the erase (a real run on this machine). The numbers in brackets are indices; in this example the element values happen to be 0 through 7, so index and value look alike, and what got erased is precisely the node at index 4:

```text
after erasing the node holding 4:
  [ 0] 0000019B99206B80
  [ 1] 0000019B99206BC0
  [ 2] 0000019B99206C00
  [ 3] 0000019B99206C20
  [ 5] 0000019B99206C60
  [ 6] 0000019B991FEBB0
  [ 7] 0000019B991FE670
```

Let's read it line by line against the pre-erase list: of the 7 remaining nodes, not one digit of the addresses moved. The house holding 4 has been returned; the two houses before and after it each rewrite their slip to go around it, and everyone else lives on as before. In the same experiment let `std::vector` erase `v[4]`, and the scene is entirely different: element 5 moves into 4's old address, 6 into 5's, 7 into 6's; the whole back half shifts forward one slot, a real physical move.

Look closely at what the erase touched and we can see where address stability comes from. Counting it up, there are only two places: the deleted node's two neighbors each edit one slip to go around it, and then the node itself is `delete`d. Beyond that, nothing in the whole chain is touched; the other nodes don't even get a single byte written. "Insertion and erasure only rewire pointers" is, in physical memory, this small circle of changes, and everything outside the circle stays as it was — which is exactly why addresses are stable.

If you want to see it with your own eyes, we put this experiment in the online compiler:

<OnlineCompilerDemo
  title="Erase a Node: Every Other Address Stays Put"
  source-path="code/examples/vol3/primer_02_address_stability.cpp"
  description="Erase the node holding 4; the addresses of the other 7 nodes match the pre-erase addresses exactly. If you're curious, swap std::list for std::vector and do the same thing: the addresses all shift forward, and the dynamic array scene replays."
  allow-run
/>

## splice: New Owner, House Stays Put

The second experiment is the linked list's signature dish, `splice`, literally "cut and join". In terms of slips, what it does is quite smooth: cut a whole segment out of the middle of one chain and graft it onto the tail of another, touching not a single node in between. Let's try two chains: `a` holds 0 1 2, `b` holds 10 11 12 13 14. Cut 11, 12, 13 out of the middle of `b` and graft them onto the tail of `a`:

```text
after splice: a = 0 1 2 11 12 13 | b = 10 14
node addresses now: 11@0000019B991FE5F0 12@0000019B991FE5B0 13@0000019B991FE990 (unchanged)
```

Look at the three addresses in the second line: new owner, not one digit changed. The splice moved only a few boundary pointers: `a`'s tail links to 11, and 13 links to the 14 left in `b`; not one byte of the three nodes themselves was written. The work spent depends only on the nodes being cut over, not on how long the two chains are. cppreference states: splicing a single node or a whole chain is constant time; splicing a range in the middle is linear in the length of that range. Hand the same job to `std::vector`, and it has to copy the three elements over to `a` and then shift `b`'s tail forward as a whole to fill the hole — O(n) on both ends, and the bigger the elements, the more it hurts.

Let's weigh this difference in a practical scene. A splice moves three nodes holding integers; copying them with vector and filling the hole seems like a handful of instructions. But what if the objects being spliced are three million big structs? The linked list still rewires a few pointers; vector does a real full copy plus hole-filling. Once the scale goes up, the two paths aren't even in the same league. Nodes scattered on the heap make the linked list pay the cache price when traversing; what it gets in return is composure when handing data around.

![splice: the nodes do not move house; a few boundary pointers are rewired, and ownership moves from b to a](./asset/05-stable-address-and-splice/splice.drawio)

Any job that hands a stretch of data around between containers finds the linked list's change-ownership-only ability one of a kind. We've counted a few common shapes: several task queues merging, a buffer being handed from producer to consumer, a timer wheel relocating a batch that has come due — all of them hang existing nodes onto a different chain, with no copying and no moving house.

⚠️ The only way a linked-list iterator is invalidated is that the node it points to gets erased. Other insertions and erasures can't touch it — that is the gift of never moving house. For erasing while traversing we use the `it = L.erase(it)` form, where `L` is the `std::list` variable in our hands; `erase` returns the next position, and we catch it in `it` and keep walking — the standard posture for erasing while traversing a list. Continuing to dereference an iterator to an already-erased node is a dangling pointer, the same kind of accident as the old pointer after growth in [Dynamic Arrays: A Block of Memory That Moves House](01-dynamic-array.md).

If you look back at the two experiments together, you'll find they are two sides of the same fact: **addresses follow the node, not the position**. In the erase experiment the position changed and the address didn't. In the splice experiment even the ownership changed, and the address still didn't. From here on, when you store pointers, references, or iterators into a linked list, what you rely on is that nodes never move house.

## When It Is the Linked List's Turn

With the evidence laid out, let's put the choice on the table. On the linked-list side, work where you already hold the positions in hand and will insert and erase frequently at those positions: it wins, and address stability comes free — maintaining a crowd of long-lived observers or callbacks (the bunch that register in and get notified when an event arrives), an LRU cache's eviction chain (the LRU cache lines up the least recently used at one end and evicts from that end when full), a timer queue — all have this shape. For work dominated by subscript access and whole-range scanning, `std::vector` wins, and it wins harder than the complexity table suggests. You saw the measurements in [Three Costs: No Subscript, Cache, Pointer Overhead](04-linked-list-three-costs.md): that 15x constant gap from slower sequential traversal still sits underneath.

Let's look at the two shapes a little more closely. Why does an observer list suit the linked list's temperament? Observers register in and drop out; the middle of the list gets insertions and erasures every day, yet no other observer's address should be disturbed. If you still hold a pointer to some observer and a container insertion or erasure voids it, the whole callback mechanism can't be built. Same for the LRU eviction chain: every access detaches a node and moves it to the head of the chain; both the detach and the attach happen at known positions, exactly the linked list's line of work. Scanning work, on the other hand: walking from head to tail in one pass, vector's contiguous slots let the cache and the prefetcher run the whole way along; the linked list jumps house to house, and that 15x cache gap takes effect as is.

So our advice is to turn the question around. "Which is faster, linked list or vector?" doesn't ask the right thing. Look at the work in your hands: are the positions ready-made or do you have to walk to find them? Do the elements stay put year in and year out or get scanned in batches? The first shape goes to the linked list, the second to vector; in most scenes you won't go wrong following this split.

There is also a middle ground we tend to skip over: elements that are large and expensive to move. Moving one 4-byte `int` is an instant inside `memmove` (the C standard library function that copies a block of memory, mentioned in [Dynamic Arrays: A Block of Memory That Moves House](01-dynamic-array.md) when dynamic arrays move house). But move a million objects whose destructors and constructors are costly, and that is a real storm. Whether vector relocates on growth and how, with the `std::move_if_noexcept` subtleties, was worked out in [Deep Dive into vector: Three Pointers, Reallocation, and Iterator Invalidation](../03-vector-deep-dive.md); the linked list earns one more reason here.

The formal usage of `std::list` and `std::forward_list`, and how to choose them against `deque`, continues in this volume's [deque, list, and forward_list](../05-deque-list-forward-list.md). Also, `merge` and `sort` are member functions specific to linked lists; the standard library gives them dedicated versions, with details on cppreference's `std::list` page. If you want to hand-write a linked list yourself, vol8's mini STL practice is waiting at [vol8 Data Structures in Practice](../../../vol8-domains/data-structure/index.md).

The linked-list set of four articles ends here. Next article we change perspective: narrow the interface over the array and linked-list foundations until only a few operations remain, and what you get is a stack and a queue — see [Stacks and Queues: Arrays with a Narrowed Interface](06-stack-and-queue.md).

## References

- [cppreference: std::list](https://en.cppreference.com/w/cpp/container/list): the semantics of `splice` and `erase`, and iterator invalidation rules
- [cppreference: std::list::splice](https://en.cppreference.com/w/cpp/container/list/splice): the complexity guarantees for the three kinds of splicing
- This volume's [Three Costs: No Subscript, Cache, Pointer Overhead](04-linked-list-three-costs.md): the pre-erase node address list, the control group for this article's experiment
- This volume's [deque, list, and forward_list: Three Alternatives to vector](../05-deque-list-forward-list.md): the formal usage of `std::list` and trade-offs between containers
- This volume's [Stacks and Queues: Arrays with a Narrowed Interface](06-stack-and-queue.md): next article, narrowing the two foundations into a stack and a queue
