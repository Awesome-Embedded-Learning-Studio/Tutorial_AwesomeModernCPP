---
title: "Collisions: Chaining and Open Addressing"
description: "Part 10 of the data structures primer. The previous article left us with two keys landing on the same index; this article runs both approaches: in a 7-slot chaining table, looking up 15 follows the chain through 3 comparisons, while in an open-addressing table, looking up 15 probes slots 1, 2, and 3 linearly, and inserting one more key, 9, has to probe all the way to slot 5. The standard's requirement that references and pointers not be invalidated pushed libstdc++ toward chaining; I checked the node type and bucket pointer type in libstdc++'s headers. All output comes from an actual run of g++ 16.2.1 on this machine."
chapter: 7
order: 10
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
  - "Hash Functions: Turning a Key into an Index"
  - "Nodes and Pointers: Tear Out Contiguity"
related:
  - "Load Factor and rehash"
  - "Deep Dive into unordered_map and unordered_set: Hash Tables, Buckets, and Custom Hashing"
cpp_standard: [11]
current_status:
  title: Polishing in progress
  detail: This is an early LLM-written draft, published to gather feedback
  variant: polishing
translation:
  source: documents/vol3-standard-library/containers/primer/10-hash-collision.md
  source_hash: 3ebe8280849fb8f71de5f01015a64516cd4c4f2215ba97bba4a63031f0fbaec5
  translated_at: '2026-12-18T08:40:00+00:00'
  engine: deepseek-flash
  token_count: 3472
---

# Collisions: Chaining and Open Addressing

In the experiment in the previous article, [Hash Functions: Turning a Key into an Index](09-hash-function.md), we already saw the trouble itself: 1000 multiples of 100 modulo 100 all land at index 0. A 7-slot table holding 4 keys is still small enough to work out by hand, but when there are only 100 slots and 100,000 keys, two keys computing the same index becomes the norm. The hash function is only responsible for spreading keys out; the ones that don't spread need someone to take them in, and there are two ways to take them in. This article runs both of them once for you.

NIST's Dictionary of Algorithms and Data Structures has an entry for each. Let's read them to you. The open addressing entry says all elements are stored inside the hash table itself, and on a collision a probe sequence computes another position until an empty slot is found. The separate chaining entry says each position in the table holds a list to handle collisions. One makes room inside the table, the other hangs chains outside it. Later you'll see the standard library and Python's dict happen to stand on opposite sides.

## Chaining: Hang a Chain on Every Bucket

Chaining takes the parts from [Nodes and Pointers: Tear Out Contiguity](02-node-and-pointer.md) as they are: the slots are still an array, each slot has a chain hanging off it, and colliding keys attach to the chain. Our hand-written version has only 7 buckets, and every index is computed as `key % 7`, so you can verify where each key lands with paper and pencil:

![Chaining: nodes 1, 8, and 15 trail behind bucket 1](./asset/10-hash-collision/chaining.drawio)

Insertion and lookup are both two steps. First, take the hash value modulo the bucket count and jump to the bucket, the same as in the previous article. Second, walk the chain comparing keys one by one, because every key on the chain is a lawful resident of the same index and only a comparison can tell which is real. We run both experiments in one program; the full program is at `code/examples/vol3/primer_10_hash_collision.cpp`, and in the fence below experiment 1 comes first:

```terminal
$ g++ -std=c++23 -O2 primer_10_hash_collision.cpp -o hash_collision && ./hash_collision
== experiment 1: separate chaining, key % 7 ==
insert  1 -> bucket 1 (link)
insert  8 -> bucket 1 (link)
insert 15 -> bucket 1 (link)
insert  2 -> bucket 2 (link)
bucket 0:
bucket 1: -> 1 -> 8 -> 15
bucket 2: -> 2
bucket 3:
bucket 4:
bucket 5:
bucket 6:
find 15: bucket 1 -> 1 -> 8 -> 15  (3 comparisons)
find  2: bucket 2 -> 2  (1 comparison)

== experiment 2: open addressing (linear probing), key % 7 ==
insert  1: probe 1
insert  8: probe 1 -> 2
insert 15: probe 1 -> 2 -> 3
insert  2: probe 2 -> 3 -> 4
slot 0: empty
slot 1: 1
slot 2: 8
slot 3: 15
slot 4: 2
slot 5: empty
slot 6: empty
find 15: probe 1 -> 2 -> 3  found at 3 (3 probes)
-- insert 9 (9 % 7 = 2), walk past the pile --
insert  9: probe 2 -> 3 -> 4 -> 5
slot 0: empty
slot 1: 1
slot 2: 8
slot 3: 15
slot 4: 2
slot 5: 9
slot 6: empty
```

1, 8, and 15 all give 1 modulo 7, so all three keys hang on one chain. In the output for looking up 15 you can count it: the program compares 1, 8, and 15 in turn, 3 comparisons before it accepts the target. Looking up 2 takes only 1 comparison because it occupies bucket 2 alone. The correspondence between chain length and comparison count is right there in the output: the longer the chain, the slower the lookup. This machine's libstdc++ `std::hash<int>` returns integers as they are (we checked that in the previous article), so `key % 7` in our experiment is the hand-written equivalent of `std::hash<int>{}(key) % 7`; swap in any other hash function and not one step of the flow changes.

## Open Addressing: A Table Where Everyone Lives in a Slot

Open addressing removes the chains; the array is everything. Colliding keys no longer hang outside the table but follow a probe sequence to the next slot. The most common probe sequence is linear probing: if a slot is taken, move to the next one, and keep moving until an empty slot. NIST's linear probing entry defines it as putting the element in the nearest empty slot after the occupied position. The quadratic probing entry states that the spacing between positions grows as a square, and the double hashing entry states that the spacing is given by another hash function; we can treat them as variants of one idea, with a different stride but the same walk.

The second half of the fence above is experiment 2, from the same run. Let's take the insertion paths line by line: 1 lands at index 1, 8 belongs at 1 but it's taken, so it moves to 2, 15 keeps moving to 3, and 2 belongs at 2 but has to pass 3 before it settles in 4. Looking up 15 follows the same walk: start at index 1, if the key in the slot isn't 15 move to the next, and it takes walking through indices 1, 2, and 3 to find it. If you hit an empty slot without finding it, the table doesn't have it; an empty slot is the signal that the search ends.

![Open addressing: 1, 8, 15, and 2 crowd indices 1 through 4; looking up 15 walks three slots](./asset/10-hash-collision/open-addressing.drawio)

The pileup is right there in the open-addressing diagram. Indices 1 through 4 are occupied in a row, so the 9 inserted later, which belongs at 2, has to walk from 2 to 5 before it meets an empty slot. The longer the occupied run, the more easily later keys walk into it and the farther they have to go. NIST's linear probing entry names the pileup primary clustering and states that even at a low load factor, primary clustering slows lookups. Both paths pay for lookups: chaining pays in chain length, linear probing pays in clustering. The costs take different forms, and neither is naturally cheaper than the other. Whether one is faster calls for measurement; this article didn't time anything, so we won't pass judgment for them.

The program for the two experiments is deterministic and prints the same output every time; you can also run it yourself online:

<OnlineCompilerDemo
  title="Chaining and linear probing: two ways to take in the same batch of keys"
  source-path="code/examples/vol3/primer_10_hash_collision.cpp"
  description="Run it online: in experiment 1, the chain on bucket 1 holds 1, 8, and 15, and looking up 15 takes 3 comparisons. In experiment 2, the same four keys crowd indices 1 through 4, and inserting 9 probes from index 2 to 5. Both experiments use key % 7, so you can check every step with paper and pencil."
  allow-run
/>

## Why the Standard Library Sides with Chaining

`unordered_map` is a container that entered the standard in C++11, and cppreference's std::unordered_map page lists the rules under iterator invalidation: `clear`, `rehash`, `reserve`, and `operator=` invalidate all iterators, while `erase` invalidates only the iterator to the erased element. The page's Notes also have a sentence we should read carefully: references and pointers to a key or value inside the container are invalidated only when that element is erased, even if the corresponding iterator has already been invalidated.

Let's match cppreference's rule against the two structures. In chaining, each element lives in its own node on the heap, and the buckets store only pointers to nodes. A rehash rearranges the bucket array while the nodes stay in place, so references and pointers to elements naturally remain valid. In open addressing, elements live directly in the slot array, so growing or rearranging the table must move elements into a new slot array; after the move all element addresses change, and references and pointers to elements have nowhere to point. cppreference's rule amounts to requiring that elements stay in place during a rearrangement. Open addressing can't give that guarantee, so the standard library is pushed toward chaining by the rule.

I checked the shape of the chaining implementation in libstdc++'s headers. At lines 293 to 300 of `/usr/include/c++/16/bits/hashtable_policy.h`, `_Hash_node_base` has only one member, `_M_nxt`, of type `_Hash_node_base*`; at lines 361 to 370 of the same file, `_Hash_node` puts a value on top of `_Hash_node_base`, exactly the shape of a linked-list node. On the bucket side, lines 1512 to 1517 set the bucket element type to `__node_base_ptr`, which expands to a pointer to a chain of nodes; the bucket stores only node pointers, and the elements live in the nodes. I looked through the file and found no trace of elements living in slots; what I found was nothing but pointers to nodes. That's how the chaining identity of the implementation was confirmed.

On the cppreference page, `load_factor` and `max_load_factor` are described as returning the average number of elements per bucket and managing the upper limit on the average number of elements per bucket; both names take elements divided by buckets as the basic quantity. How high the load factor should go before growing and how expensive one growth is are the remedy for both chain length and clustering, all explained in the next article, which we'll meet at [Load Factor and rehash](11-load-factor-and-rehash.md). For day-to-day `unordered_map` usage, custom hashing, and hash denial-of-service attacks, this volume has another article, [Deep Dive into unordered_map and unordered_set: Hash Tables, Buckets, and Custom Hashing](../07-unordered-map-set-deep-dive.md), if you want to go deeper; here we're just handing over the address.

Python's dict stands on the other side. A comment starting at line 1347 of the CPython source `Objects/dictobject.c` says dict lookup is based on Algorithm D from Knuth volume 3, and it chose open addressing over chaining because the pointer overhead of chained links would be sizable under typical malloc overhead. The comment at the top of dictobject.c also gives the recurrence for the probe sequence: after the initial index, each step uses `5*j + 1` plus a perturb value, precisely so that consecutive keys don't clump together the way linear probing does. We haven't read the source of hash table implementations outside Python one by one, so we won't speak for which path each one takes.

## Reference Resources

- [cppreference: std::unordered_map](https://en.cppreference.com/w/cpp/container/unordered_map): the iterator invalidation rules table (`clear`, `rehash`, `reserve`, and `operator=` invalidate everything; `erase` invalidates only the erased element), the Notes stating that references and pointers to a key or value are invalidated only when that element is erased, the definitions of `load_factor` and `max_load_factor`, in the standard since C++11
- [NIST DADS: open addressing](https://xlinux.nist.gov/dads/HTML/openAddressing.html): the definition of open addressing, all elements stored inside the table, collisions resolved by a probe sequence looking for an empty slot, with clustering noted as its cost
- [NIST DADS: separate chaining](https://xlinux.nist.gov/dads/HTML/separateChaining.html): the definition of separate chaining, each position in the table holding a list to handle collisions
- [NIST DADS: linear probing](https://xlinux.nist.gov/dads/HTML/linearprobng.html): the definition of linear probing and the note that primary clustering slows lookups
- [NIST DADS: quadratic probing](https://xlinux.nist.gov/dads/HTML/quadraticprb.html): the definition of quadratic probing, spacing between probe positions growing as a square
- [NIST DADS: double hashing](https://xlinux.nist.gov/dads/HTML/doublehashng.html): the definition of double hashing, spacing given by another hash function, with a note that it minimizes clustering
- [CPython: Objects/dictobject.c](https://github.com/python/cpython/blob/main/Objects/dictobject.c): the comment at lines 1347 to 1361 says dict is based on Knuth's Algorithm D and chose open addressing because chained-link pointer overhead is high; the comment at the top gives the probe sequence recurrence
- The libstdc++ header on this machine: `/usr/include/c++/16/bits/hashtable_policy.h`, `_Hash_node_base` at lines 293 to 300, `_Hash_node` at lines 361 to 370, bucket element type `__node_base_ptr` at lines 1512 to 1517
- This article's online example: `code/examples/vol3/primer_10_hash_collision.cpp`, combining the chaining and linear probing experiments in one program, its output matching the fence in the article verbatim
