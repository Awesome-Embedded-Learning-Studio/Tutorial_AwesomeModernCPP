---
title: "Collisions: Chaining and Open Addressing"
description: "Part 10 of the data structures primer. What happens when two keys map to the same index? We try both approaches. In a 7-slot table with separate chaining, finding 15 takes 3 comparisons along a chain. With open addressing, a linear probe for 15 visits slots 1, 2, and 3. Inserting 9 takes us all the way to slot 5. The standard's requirement that references and pointers remain valid pushed libstdc++ toward chaining. We check the node and bucket pointer types in its headers."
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
  - "Load Factor and Rehash"
  - "Deep Dive into unordered_map and unordered_set: Hash Tables, Buckets, and Custom Hashing"
cpp_standard: [11]
current_status:
  title: Polishing in progress
  detail: This is an early LLM-written draft, published to gather feedback
  variant: polishing
translation:
  source: documents/vol3-standard-library/containers/primer/10-hash-collision.md
  source_hash: b6d321388e88bffcc2623c77723a539e3a974fbbd4a4038b4165b3f4607fe1a2
  translated_at: '2026-12-29T06:41:17+00:00'
  engine: anthropic
  token_count: 3442
---

# Collisions: Chaining and Open Addressing

In the experiment in the previous article, [Hash Functions: Turning a Key into an Index](09-hash-function.md), we already saw the trouble itself: 1000 multiples of 100 modulo 100 all land at index 0. A 7-slot table holding 4 keys is still small enough to work out by hand, but when there are only 100 slots and 100,000 keys, two keys computing the same index becomes the norm. The hash function is only responsible for spreading keys out; the ones that don't spread need someone to take them in, and there are two ways to take them in. This article runs both of them once for you.

NIST's Dictionary of Algorithms and Data Structures has an entry for each approach. Let's see how it defines them. With open addressing, all elements live inside the hash table. On a collision, we follow a probe sequence to try other positions until we find an empty slot <RefLink :id="1" preview="NIST Dictionary, open addressing" />. With separate chaining, each position in the table has a list to handle collisions <RefLink :id="2" preview="NIST Dictionary, separate chaining" />. One approach finds room inside the table, the other hangs chains off it. As we'll see, the C++ standard library and Python's dictionaries take opposite approaches.

## Chaining: Hang a Chain on Every Bucket

Chaining takes the parts from [Nodes and Pointers: Tear Out Contiguity](02-node-and-pointer.md) as they are: the slots are still an array, each slot has a chain hanging off it, and colliding keys attach to the chain. Our hand-written version has only 7 buckets, and every index is computed as `key % 7`, so you can verify where each key lands with paper and pencil:

![Chaining: nodes 1, 8, and 15 trail behind bucket 1](./asset/10-hash-collision/chaining.drawio)

Insertion and lookup both take two steps. First, take the hash value modulo the bucket count and jump to that bucket, just as in the previous article. Then walk the chain, comparing keys one by one. Every key on the chain maps to the same index, so only a comparison can tell us which one matches. We run both experiments in a single program, `code/examples/vol3/primer_10_hash_collision.cpp`. The output starts with experiment 1:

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

The keys 1, 8, and 15 all give 1 modulo 7, so all three end up on the same chain. You can count the comparisons in the output: to find 15, the program checks 1, 8, and 15 in turn, for a total of 3 comparisons. Finding 2 takes just 1 comparison because it has bucket 2 to itself. The connection between chain length and the number of comparisons is right there in the output: the longer the chain, the slower the lookup. In libstdc++, `std::hash<int>` returns integers unchanged, so our `key % 7` is the hand-written equivalent of `std::hash<int>{}(key) % 7`. Swap in another hash function and the steps stay the same.

## Open Addressing: A Table Where Everyone Lives in a Slot

Open addressing does away with the chains. All we have is the array. When keys collide, we follow a probe sequence to find another slot inside the table. The most common approach is linear probing: if a slot is taken, move to the next one and keep going until you find an empty slot. NIST defines linear probing as placing the element in the first empty slot after the occupied one <RefLink :id="3" preview="NIST Dictionary, linear probing" />. In quadratic probing, the gaps between positions grow quadratically <RefLink :id="4" preview="NIST Dictionary, quadratic probing" />. In double hashing, a second hash function gives us the step size <RefLink :id="5" preview="NIST Dictionary, double hashing" />. These are variations on the same idea. We change how far we step, but we still follow a sequence of probes.

The second half of the output above comes from experiment 2 in the same run. Let's follow the insertions line by line. The key 1 lands at index 1. The key 8 also maps to 1, but that slot is taken, so it moves to 2. The key 15 goes all the way to 3. The key 2 maps to 2 but has to go past 3 to settle at 4. Looking up 15 follows the same path: start at index 1 and move to the next slot whenever the key isn't 15. We visit indices 1, 2, and 3 before finding it. If we reach an empty slot without a match, the key isn't in the table. That's our signal to stop.

![Open addressing: 1, 8, 15, and 2 crowd indices 1 through 4; looking up 15 walks three slots](./asset/10-hash-collision/open-addressing.drawio)

<StructureTrace kind="hash">

![Both methods take three comparisons to find 15. Inserting 9 probes indices 2, 3, 4, and 5 in order.](./asset/10-hash-collision/trace.png)

</StructureTrace>

You can see the cluster in the open-addressing diagram. Slots 1 through 4 are all occupied, so even though 9 maps to 2, inserting it takes us from 2 all the way to 5 before we find an empty slot. The longer the run of occupied slots, the more likely a new key is to land in it and the farther it has to travel. NIST's entry on linear probing calls this primary clustering and notes that it can slow lookups even at low load factors <RefLink :id="3" preview="NIST Dictionary, linear probing" />. With chaining, lookup costs depend on chain length. With linear probing, they depend on clustering. Neither approach is inherently cheaper. To say which is faster, we'd need measurements, and we haven't timed these experiments.

The program for the two experiments is deterministic and prints the same output every time; you can also run it yourself online:

<OnlineCompilerDemo
  title="Chaining and linear probing: two ways to take in the same batch of keys"
  source-path="code/examples/vol3/primer_10_hash_collision.cpp"
  description="Run it online: in experiment 1, the chain on bucket 1 holds 1, 8, and 15, and looking up 15 takes 3 comparisons. In experiment 2, the same four keys crowd indices 1 through 4, and inserting 9 probes from index 2 to 5. Both experiments use key % 7, so you can check every step with paper and pencil."
  allow-run
/>

## Why the Standard Library Sides with Chaining

`unordered_map` joined the standard in C++11. The iterator invalidation table on cppreference's `std::unordered_map` page <RefLink :id="6" preview="cppreference, std::unordered_map" /> lists the rules: `clear`, `rehash`, `reserve`, and `operator=` invalidate all iterators, while `erase` invalidates only iterators to erased elements. Look closely at the Notes: references and pointers to a key or value in the container remain valid until that element is erased, even if the corresponding iterator has already been invalidated.

Let's see how that rule <RefLink :id="6" preview="cppreference, std::unordered_map" /> applies to the two structures. With chaining, each element lives in its own node on the heap, and the buckets store only pointers to nodes. A rehash rearranges the bucket array while the nodes stay in place, so references and pointers to elements remain valid. With open addressing, elements live directly in the slot array. Growing or rearranging the table means moving the elements into a new array. Their addresses all change, so existing references and pointers no longer point to them. In effect, the rule requires elements to stay put during a rehash. Open addressing can't give that guarantee, which pushes the standard library toward chaining.

Let's look at how libstdc++ implements chaining <RefLink :id="7" preview="GNU libstdc++, bits/hashtable_policy.h" />. At lines 293–300 of `bits/hashtable_policy.h`, `_Hash_node_base` has only one member, `_M_nxt`, of type `_Hash_node_base*`. At lines 361–370 of the same file, `_Hash_node` adds a value to `_Hash_node_base`, giving us the familiar shape of a linked-list node. On the bucket side, lines 1512–1517 define the bucket element type as `__node_base_ptr`, a pointer to a chain of nodes. The buckets hold only node pointers. The elements live in the nodes. We looked through the whole file for signs of elements stored directly in slots and found nothing but pointers to nodes.

On cppreference <RefLink :id="6" preview="cppreference, std::unordered_map" />, `load_factor` returns the average number of elements per bucket, and `max_load_factor` manages the upper limit on that average. Both work with the element count divided by the bucket count. Growing the table can help with both long chains and clustering. At what load factor should it grow, and how much does that cost? We'll look at both questions in [Load Factor and Rehash](11-load-factor-and-rehash.md). For everyday use of `unordered_map`, custom hashing, and hash-based denial-of-service attacks, see [Deep Dive into unordered_map and unordered_set: Hash Tables, Buckets, and Custom Hashing](../07-unordered-map-set-deep-dive.md) in this volume.

Python's dictionaries take the other approach. A comment starting at line 1347 of CPython's `Objects/dictobject.c` says that dictionary lookup is based on Algorithm D from volume 3 of Knuth. CPython chose open addressing over chaining because the extra pointers for chaining would be quite expensive given typical `malloc` overhead. The comment at the top of `dictobject.c` also gives the recurrence for the probe sequence: after the initial index, each step uses `5*j + 1` plus a perturbation term to keep consecutive keys from clustering as they would with linear probing <RefLink :id="8" preview="Python Software Foundation, Objects/dictobject.c in CPython" />. We haven't gone through the source of every other hash table implementation, so we won't claim to know which approach each one takes.

<ReferenceCard title="References">
  <ReferenceItem
    :id="1"
    author="Paul E. Black (ed.)"
    title="open addressing, Dictionary of Algorithms and Data Structures"
    publisher="NIST"
    :year="2026"
    chapter="Accessed in 2026. Open addressing stores all elements in the table and follows a probe sequence to find an empty slot after a collision. Clustering is one cost of this approach."
    url="https://xlinux.nist.gov/dads/HTML/openAddressing.html"
  />
  <ReferenceItem
    :id="2"
    author="Paul E. Black (ed.)"
    title="separate chaining, Dictionary of Algorithms and Data Structures"
    publisher="NIST"
    :year="2026"
    chapter="Accessed in 2026. Separate chaining handles collisions with a list at each position in the table."
    url="https://xlinux.nist.gov/dads/HTML/separateChaining.html"
  />
  <ReferenceItem
    :id="3"
    author="Paul E. Black (ed.)"
    title="linear probing, Dictionary of Algorithms and Data Structures"
    publisher="NIST"
    :year="2026"
    chapter="Accessed in 2026. Definition of linear probing and an explanation of how primary clustering slows lookups."
    url="https://xlinux.nist.gov/dads/HTML/linearprobng.html"
  />
  <ReferenceItem
    :id="4"
    author="Paul E. Black (ed.)"
    title="quadratic probing, Dictionary of Algorithms and Data Structures"
    publisher="NIST"
    :year="2026"
    chapter="Accessed in 2026. Definition of quadratic probing, in which the gaps between probe positions grow quadratically."
    url="https://xlinux.nist.gov/dads/HTML/quadraticprb.html"
  />
  <ReferenceItem
    :id="5"
    author="Paul E. Black (ed.)"
    title="double hashing, Dictionary of Algorithms and Data Structures"
    publisher="NIST"
    :year="2026"
    chapter="Accessed in 2026. Double hashing uses another hash function to determine the step size and minimizes clustering."
    url="https://xlinux.nist.gov/dads/HTML/doublehashng.html"
  />
  <ReferenceItem
    :id="6"
    author="cppreference.com"
    title="std::unordered_map"
    publisher="cppreference.com"
    chapter="Iterator invalidation table: clear, rehash, reserve, and operator= invalidate all iterators. erase invalidates only those pointing to erased elements. The Notes cover references and pointers to keys and values, which remain valid until the element is erased. Also defines load_factor and max_load_factor. In the standard since C++11."
    url="https://en.cppreference.com/w/cpp/container/unordered_map"
  />
  <ReferenceItem
    :id="7"
    author="GNU libstdc++"
    title="bits/hashtable_policy.h"
    publisher="GNU GCC"
    :year="2026"
    chapter="GCC 16 header: _Hash_node_base at lines 293–300, _Hash_node at lines 361–370, and the bucket element type __node_base_ptr at lines 1512–1517."
    url="https://github.com/gcc-mirror/gcc/blob/master/libstdc++-v3/include/bits/hashtable_policy.h"
  />
  <ReferenceItem
    :id="8"
    author="Python Software Foundation"
    title="Comments in dictobject.c"
    publisher="python/cpython repository"
    :year="2026"
    chapter="The comment at lines 1347–1361 describes how dictionary lookup builds on Knuth's Algorithm D and why the pointer overhead of chaining led to open addressing. The opening comment gives the recurrence for the probe sequence."
    url="https://github.com/python/cpython/blob/main/Objects/dictobject.c"
  />
</ReferenceCard>
