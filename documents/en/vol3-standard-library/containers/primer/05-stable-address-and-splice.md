---
title: "Address Stability and splice"
description: "Part 5 of the data structures primer. In exchange for the three costs of a linked list, each node keeps the same address throughout its lifetime. We see this in two sets of output. Erasing a node in the middle leaves the other 7 addresses unchanged. Calling splice transfers three nodes between lists without changing their addresses, and the work depends only on the nodes being transferred. We close with a look at when to choose a linked list."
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
  - "Insertion and Deletion Only Rewire Pointers"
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
  source_hash: aa0fa8b00eb0c8a41902a4ccfdcdbcdb717e232a433c89eb2dc08c6dcbaf8d8d
  translated_at: '2026-12-29T06:41:34+00:00'
  engine: anthropic
  token_count: 2650
---

# Address Stability and splice

Last time we looked at what a linked list costs us. With all three costs in front of us, it's fair to ask: what do we get in return? The most valuable property of a linked list is that a node keeps the same address throughout its lifetime. Wherever `new` puts it, it stays there until we call `delete`. Other nodes can come and go without changing a single digit of its address.

We call this “never moving house.” Pointers, references, and iterators all find a node by its address. Since the node stays put, inserting or erasing other nodes doesn't invalidate them <RefLink :id="1" preview="cppreference, std::list" />. A dynamic array behaves just the opposite way: when it reallocates, all the old addresses become invalid.

On other containers this property is hard to match; go ahead and compare them one by one. The elements of `std::vector` move in batches as it grows and as you insert or erase in the middle. The linked list is the reverse: once a node is born, its address is bound to it; whoever comes and goes doesn't disturb it. The two experiments in this article, one on erasure and one on splicing, press this property from both ends.

## Erase a Node from the Middle and See Who Moved House

For our first experiment, let's put 8 elements in a `std::list`, erase the middle node holding 4, then print each remaining node's address. Keep the original 8 addresses in [Three Costs: No Subscript, Cache, Pointer Overhead](04-linked-list-three-costs.md) open for comparison. Here's the output after the erase. The numbers in brackets are indices. The values happen to run from 0 through 7, so each index matches its value. We erased the node at index 4:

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

Look at the three addresses in the second line. The nodes have a new owner, but not one digit has changed. The splice only updated a few pointers at the boundaries: `a`'s tail links to 11, and 13 links to the 14 left in `b`. It didn't write a single byte to the three nodes themselves. The work depends only on the nodes we transfer, not on the lengths of the two lists. As cppreference explains <RefLink :id="2" preview="cppreference, std::list::splice" />, splicing a single node or an entire list takes constant time. Splicing a range from the middle takes time linear in the length of that range. With `std::vector`, we'd have to copy the three elements into `a`, then shift the tail of `b` forward to close the gap. That's O(n) on both sides, and the larger the elements, the more it costs.

Let's weigh this difference in a practical scene. A splice moves three nodes holding integers; copying them with vector and filling the hole seems like a handful of instructions. But what if the objects being spliced are three million big structs? The linked list still rewires a few pointers; vector does a real full copy plus hole-filling. Once the scale goes up, the two paths aren't even in the same league. Nodes scattered on the heap make the linked list pay the cache price when traversing; what it gets in return is composure when handing data around.

![splice: the nodes do not move house; a few boundary pointers are rewired, and ownership moves from b to a](./asset/05-stable-address-and-splice/splice.drawio)

Any job that hands a stretch of data around between containers finds the linked list's change-ownership-only ability one of a kind. We've counted a few common shapes: several task queues merging, a buffer being handed from producer to consumer, a timer wheel relocating a batch that has come due — all of them hang existing nodes onto a different chain, with no copying and no moving house.

⚠️ A linked-list iterator becomes invalid only when we erase the node it points to <RefLink :id="1" preview="cppreference, std::list" />. Other insertions and erasures leave it alone because the node stays put. The usual way to erase nodes while traversing a list is `it = L.erase(it)`, where `L` is our `std::list`. The call to `erase` returns the next position, so we assign it to `it` and keep going. Dereferencing an iterator to a node we've already erased is like using a dangling pointer, just as we did with the old pointer after reallocation in [Dynamic Arrays: A Block of Memory That Moves House](01-dynamic-array.md).

Look at the two experiments together and you'll see the same principle at work: the address belongs to the node, not its position. In the erase experiment the position changed and the address didn't. In the splice experiment even the owner changed, and the address still didn't. When you keep a pointer, reference, or iterator to a list element, you're relying on the node staying put.

<StructureTrace kind="splice" />

## When It Is the Linked List's Turn

With the evidence laid out, let's put the choice on the table. On the linked-list side, work where you already hold the positions in hand and will insert and erase frequently at those positions: it wins, and address stability comes free — maintaining a crowd of long-lived observers or callbacks (the bunch that register in and get notified when an event arrives), an LRU cache's eviction chain (the LRU cache lines up the least recently used at one end and evicts from that end when full), a timer queue — all have this shape. For work dominated by subscript access and whole-range scanning, `std::vector` wins, and it wins harder than the complexity table suggests. You saw the measurements in [Three Costs: No Subscript, Cache, Pointer Overhead](04-linked-list-three-costs.md): that 15x constant gap from slower sequential traversal still sits underneath.

Let's look at the two shapes a little more closely. Why does an observer list suit the linked list's temperament? Observers register in and drop out; the middle of the list gets insertions and erasures every day, yet no other observer's address should be disturbed. If you still hold a pointer to some observer and a container insertion or erasure voids it, the whole callback mechanism can't be built. Same for the LRU eviction chain: every access detaches a node and moves it to the head of the chain; both the detach and the attach happen at known positions, exactly the linked list's line of work. Scanning work, on the other hand: walking from head to tail in one pass, vector's contiguous slots let the cache and the prefetcher run the whole way along; the linked list jumps house to house, and that 15x cache gap takes effect as is.

So our advice is to turn the question around. "Which is faster, linked list or vector?" doesn't ask the right thing. Look at the work in your hands: are the positions ready-made or do you have to walk to find them? Do the elements stay put year in and year out or get scanned in batches? The first shape goes to the linked list, the second to vector; in most scenes you won't go wrong following this split.

There is also a middle ground we tend to skip over: elements that are large and expensive to move. Moving one 4-byte `int` is an instant inside `memmove` (the C standard library function that copies a block of memory, mentioned in [Dynamic Arrays: A Block of Memory That Moves House](01-dynamic-array.md) when dynamic arrays move house). But move a million objects whose destructors and constructors are costly, and that is a real storm. Whether vector relocates on growth and how, with the `std::move_if_noexcept` subtleties, was worked out in [Deep Dive into vector: Three Pointers, Reallocation, and Iterator Invalidation](../03-vector-deep-dive.md); the linked list earns one more reason here.

We'll cover how to use `std::list` and `std::forward_list` and when to choose them over `deque` in this volume's [deque, list, and forward_list](../05-deque-list-forward-list.md). The standard library also provides dedicated `merge` and `sort` member functions for linked lists. See the `std::list` page on cppreference <RefLink :id="1" preview="cppreference, std::list" /> for details.

The linked-list set of four articles ends here. Next article we change perspective: narrow the interface over the array and linked-list foundations until only a few operations remain, and what you get is a stack and a queue — see [Stacks and Queues: Arrays with a Narrowed Interface](06-stack-and-queue.md).

<ReferenceCard title="References">
  <ReferenceItem
    :id="1"
    author="cppreference.com"
    title="std::list"
    publisher="cppreference.com"
    chapter="The semantics of splice and erase, and iterator invalidation rules"
    url="https://en.cppreference.com/w/cpp/container/list"
  />
  <ReferenceItem
    :id="2"
    author="cppreference.com"
    title="std::list::splice"
    publisher="cppreference.com"
    chapter="Complexity guarantees for the three forms of splice"
    url="https://en.cppreference.com/w/cpp/container/list/splice"
  />
</ReferenceCard>
