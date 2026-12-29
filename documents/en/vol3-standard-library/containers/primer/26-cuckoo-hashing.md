---
title: "Cuckoo Hashing"
description: "Part 26 of the data structures primer. Every key has two candidate positions; if both are full at insertion time, one key gets kicked out and goes to its own other position, continuing down the chain. A lookup checks only two positions, insertion takes expected constant time, and the cost is a load factor stuck around one-half. In the experiment, a 512+512 table stops in a cycle near a load of 0.55, with an average displacement between 0.4 and 0.6."
chapter: 7
order: 26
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
  - "Collisions: Chaining and Open Addressing"
  - "Universal Hashing and Hash DoS"
related:
  - "Why Python Dictionaries Shrink"
  - "Load Factor and Rehash"
cpp_standard: [11]
current_status:
  title: Polishing in progress
  detail: This is an early LLM-written draft, published to gather feedback
  variant: polishing
translation:
  source: documents/vol3-standard-library/containers/primer/26-cuckoo-hashing.md
  source_hash: 0d100a2276fd053c57fdc55a5c64ba5b473948cdaeeea3f64846562d99566944
  translated_at: '2026-12-29T06:35:06+00:00'
  engine: anthropic
  token_count: 1824
---

# Cuckoo Hashing

In [Collisions: Chaining and Open Addressing](10-hash-collision.md) we saw the trouble open addressing runs into: linear probing clumps into long clusters, and as the load factor rises, the number of probe steps rises with it. Is there a way to keep the load factor well below its limit and still give lookups a hard upper bound? The Cuckoo hashing published by Pagh and Rodler in 2001 <RefLink :id="1" preview="Pagh, Rodler, Cuckoo Hashing, ESA 2001" /> gives each key two candidate positions, so a lookup checks only two places, while insertion makes room by kicking out an existing key. This article looks at where the bound comes from and where the cost lands.

## Two candidate positions per key

We give each table two hash functions, `h1` and `h2`. A key goes into position `h1(key)` in table one or position `h2(key)` in table two, one of the two. To look up the key, we check only the two candidate positions, compare once at each, and we have an answer; the worst case is two comparisons. Deletion is simple too: find the key and clear the position it occupies, with no tombstones like linear probing needs.

The insertion rule is the interesting part. If either of the key's two positions is empty, put it there directly. If both are occupied, pick one at random, kick out its current occupant, and take the spot. The kicked key has lost its position, but it still has another candidate position, so the same thing happens there, and if it can't fit, the kicking continues until some empty slot catches it. We call this sequence the displacement chain, and the length of the chain is the number of moves this time.

Let's watch a complete kick on a small table. In the experiment, the two tables have 4 slots each, use two fixed hash functions, and insert 1 through 5 in order:

```terminal
$ g++ -std=c++23 -O2 code/examples/vol3/primer_26_cuckoo.cpp -o /tmp/primer_26_cuckoo && /tmp/primer_26_cuckoo
== 实验一：一次插入的踢人链 ==
插入 1：放下，位移 0 次
插入 2：放下，位移 0 次
插入 3：放下，位移 0 次
插入 4：放下，位移 0 次
插入 5：放下，位移 3 次
表一：  4 -1  5  2
表二：  1 -1 -1  3

== 实验二：装着装着就踢回原形 ==
  表长 512+512，装入 566 个（负载 0.553），平均位移 0.64，总位移 361
  表长 512+512，装入 557 个（负载 0.544），平均位移 0.47，总位移 263
  表长 512+512，装入 570 个（负载 0.557），平均位移 0.43，总位移 246
  表长 512+512，装入 488 个（负载 0.477），平均位移 0.48，总位移 235
  表长 512+512，装入 555 个（负载 0.542），平均位移 0.44，总位移 246
```

Look at the 3 displacements line in experiment one. Insertions 1 through 4 all land in empty slots; when 5 comes, both of its candidate positions are occupied, and the displacement chain takes three steps to stop. Table one ends up holding 4, 5, and 2, and table two holds 1 and 3. Where the keys landed doesn't fully match the call order; that's the trace the kicks leave. Position selection relies on the two functions `h1` and `h2`, and insertion itself doesn't depend on the ordering of the keys.

<StructureTrace kind="cuckoo" />

## Cycles and changing the hash functions

We have to admit the displacement chain isn't guaranteed to stop every time. A key is kicked out, the position it wants is occupied by another key, that key is kicked somewhere else, and the chain circles back to the start; that means this pair of hash functions doesn't leave a path to an empty position. A typical implementation puts an upper bound on the number of displacements: if it reaches the bound without finding a place, that round is considered a failure, and a new pair of hash functions is chosen to reinsert the whole table.

Changing the functions and starting over sounds like gambling, but it guarantees the lookup bound. If the load factor is too high, the probability of a cycle climbs fast, the number of retries climbs with it, and the expected insertion time stops holding. Pagh and Rodler's analysis <RefLink :id="1" preview="Pagh, Rodler, Cuckoo Hashing, ESA 2001" /><RefLink :id="2" preview="Pagh, Rodler, Cuckoo hashing, 2004" /> gives the condition of keeping the load below one-half of total capacity: at that point insertion takes expected constant time, and lookup and deletion are worst-case O(1). In experiment two we fill a table of 512 plus 512 slots, and the five insertion rounds stop at loads from 0.477 to 0.557. Pushing a bit past one-half works only because these two random hash sets happen not to form a cycle; after the next pair is swapped in, it may start spinning right away.

## Trading space for time

Let's compare with an ordinary open-addressing table, which can fill to around 2/3. The Cuckoo hashing table sits around 1/2, so its load density is lower and the same number of keys takes more memory. In exchange we get a hard upper bound on lookup steps, independent of the load factor and dependent only on the number of candidate positions. The paper's abstract gives its space usage <RefLink :id="1" preview="Pagh, Rodler, Cuckoo Hashing, ESA 2001" /> at about three words per key, the same order as a binary search tree.

There's an engineering tradeoff here we should lay out. Cuckoo hashing suits read-heavy, write-light scenarios where lookups far outnumber insertions, such as routing tables, static dictionaries, and cache indexes. If writes are very frequent, the overhead of kick chains and function changes gets triggered often, and a regular separate-chaining or open-addressing implementation is often less trouble. There are other roads to a higher load factor too: with three hash functions, experimental implementations get to around 0.91, lookups start at three comparisons, and the tradeoff on both sides has to be recalculated.

## A word about squeezing into a duck's nest

The name comes from the cuckoo's habit: its chick pushes the other eggs out of the nest and takes the spot itself. The keys in our displacement chain do the same thing, kicking the occupant to its other candidate position. The name is just a convenient label; the mechanism itself is an analyzable random graph: keys and positions form vertices, an edge represents the two candidate positions of a key, and a failed insertion corresponds to a cycle in the graph.

## What the next piece picks up

The two-candidate-position approach runs smoothly under random hashing; a real language's dictionary calls for a different arrangement. [Why Python Dictionaries Shrink](27-python-compact-dict.md) discusses how CPython saves memory with an index table plus an entry table, and how it spreads keys out with a perturb sequence on collision. There we look at another engineering tradeoff.

<OnlineCompilerDemo
  title="Cuckoo Hashing: Kick Chains and the Load Failure Point"
  source-path="code/examples/vol3/primer_26_cuckoo.cpp"
  description="Print a complete kick process on a small table, and in the second part record the insertion count, load, and average displacement over five rounds of a 512+512 table. The hash functions and table size are fixed, so the output is repeatable."
  allow-run
/>

If you haven’t read [Universal Hashing and Hash DoS](25-universal-hashing-and-dos.md) yet, start there. We cover where randomized hashing comes from and why deterministic hashes can be targeted.

<ReferenceCard title="References">
  <ReferenceItem
    :id="1"
    author="Pagh, Rodler"
    title="Cuckoo Hashing"
    publisher="Algorithms — ESA 2001, Lecture Notes in Computer Science"
    :year="2001"
    chapter="121–133"
    url="https://doi.org/10.1007/3-540-44676-1_10"
  />
  <ReferenceItem
    :id="2"
    author="Pagh, Rodler"
    title="Cuckoo hashing"
    publisher="Journal of Algorithms"
    :year="2004"
    chapter="51(2):122–144"
    url="https://doi.org/10.1016/j.jalgor.2003.12.002"
  />
</ReferenceCard>
