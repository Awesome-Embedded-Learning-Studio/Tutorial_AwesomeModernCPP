---
title: "Why Python Dictionaries Got Smaller"
description: "Data structures primer, article 27. CPython 3.6 split the dict into an index table and an entry table: the index table stores only small integers, the entry table appends in insertion order, and memory use is 20% to 25% lower than 3.5; from 3.7, insertion order is a language guarantee. Collision probing uses a perturb sequence with PERTURB_SHIFT at 5, and the load limit is two-thirds. In the experiment, 2730 keys whose low bits are all identical go into 4096 slots; perturb probing takes 14695 probes while linear probing takes 3727815."
chapter: 7
order: 27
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
  - "Collisions: Chaining and Open Addressing"
  - "Load Factor and Rehash"
related:
  - "Universal Hashing and Hash DoS"
  - "Cuckoo Hashing"
cpp_standard: [11]
current_status:
  title: Polishing in progress
  detail: This is an early LLM-written draft, published to gather feedback
  variant: polishing
translation:
  source: documents/vol3-standard-library/containers/primer/27-python-compact-dict.md
  source_hash: 1563e193d3ab51a56716eec3dc5766bf733d4e1406c1fefd3955a809e74f27db
  translated_at: '2026-12-29T06:35:06+00:00'
  engine: anthropic
  token_count: 2008
---

# Why Python Dictionaries Got Smaller

Back in [Collisions: Chaining and Open Addressing](10-hash-collision.md) we built the skeleton of an open-addressing table, and in [Load Factor and Rehash](11-load-factor-and-rehash.md) we measured the load limit. Python's `dict` uses open addressing too, but it splits one table into two, and its collision probe sequence isn't linear plus one either. This article uses CPython's source and a simulation experiment to see how it saves memory under a two-thirds load limit, and why from 3.7 onward it dares to write insertion order into the language specification.

## One hash table split into two

Look at an older CPython `dict`: it uses one big table, and each slot stores three things — hash value, key pointer, value pointer — for 24 bytes per slot. The table size follows the key count, leaving free slots at a two-thirds load factor; 1500 keys need 2048 slots, and just counting the empty slots we can see four tenths of them sitting empty. Lookup probes the whole big table, and deletion has to leave a dummy entry in the slot; the empty slots neither store data nor save memory.

Look at the 3.6 change: it switched the layout to a different idea. The index table only handles the probe path; its cells are small, storing just one small integer that points at an entry index, sized 1, 2, 4, or 8 bytes according to table size. The entry table only appends; each entry is still 24 bytes, holding the hash, key pointer, and value pointer. Lookup probes the index table with the hash, gets an entry index, then compares the key in the entry table. Python 3.6's What's New <RefLink :id="1" preview="Python Software Foundation, Python 3.6 What's New" /> documents this change: `dict` memory use is 20% to 25% lower than 3.5, and it adopts the compact representation PyPy had validated.

Let's work out where the savings come from. For 1500 keys the index table has 2048 cells at 2 bytes each, about 4 KiB. The entry table is allocated only for the actual entry count, 1500 × 24 bytes, about 35 KiB. The old layout's 2048 cells × 24 bytes is about 48 KiB. The new layout adds an index table, but the entry table drops the empty slots, and the two sides together come out lower. As keys grow, the empty-slot ratio stays the same and the entry table's savings become more visible. Insertion order needs no extra bookkeeping: entries append to the end in write order, and traversing the entry table in order gives insertion order.

<StructureTrace kind="compact" />

## How probing moves on collision

We make both tables powers of two, and the mask `mask` is the table length minus one. Which index cell a hash lands in is decided by `hash & mask`. Once a cell is taken, CPython doesn't add one linearly; it uses a recurrence:

```text
perturb = hash
loop:
    i = hash & mask
    ...
    perturb >>= 5
    i = (5 * i + perturb + 1) & mask
```

In the source `Objects/dictobject.c` <RefLink :id="2" preview="Python Software Foundation, Objects/dictobject.c, 2026" />, `PERTURB_SHIFT` is defined as 5, and the comment makes the intent clear: `perturb` is shifted right 5 bits each time, feeding chunks of the hash's high bits into the probe sequence, while the pseudo-random property of `5*i + 1` magnifies small differences in the low bits. The comment also mentions that Tim Peters experimented on both normal and pathological data and found 5 gave the fewest total collisions, with 4 and 6 not far off.

We wrote a simulation that scales a power-of-two size from 64 to 4096 and inserts up to CPython's two-thirds limit, with the key hashes taken as multiples whose low bits are all zero. Linear probing, facing a distribution with identical low bits, just marches one cell at a time from the initial position; the perturb sequence stirs the high bits in and the probe points jump around:

```terminal
$ g++ -std=c++23 -O2 code/examples/vol3/primer_27_pydict_probe.cpp -o /tmp/primer_27_pydict_probe && /tmp/primer_27_pydict_probe
表长   64，插入   42 个低位全同的 key：perturb     92 次探测，线性    903 次
表长  256，插入  170 个低位全同的 key：perturb    517 次探测，线性  14535 次
表长 1024，插入  682 个低位全同的 key：perturb   2112 次探测，线性 232903 次
表长 4096，插入 2730 个低位全同的 key：perturb  14695 次探测，线性 3727815 次
```

Look at the last line: a 4096-cell table filled with 2730 keys, exactly two-thirds. Linear probing took more than 3.7 million probes, perturb only about 14,000, two orders of magnitude less. In real Python, `hash(integer)` is the integer itself, and consecutive integers get different initial positions under `hash & mask`, so the extreme distribution from the experiment doesn't occur. The experiment lays out the worst case to show why CPython chose a probe sequence that stirs in the high bits rather than settling for evenly computed initial positions for each key.

## Versions, the limit, and insertion order

On the load limit: in the source <RefLink :id="2" preview="Python Software Foundation, Objects/dictobject.c, 2026" />, `USABLE_FRACTION(n)` is defined as `((n) << 1) / 3`, that is, two-thirds. Reaching the limit triggers a resize, doubling the table length and placing all index cells again under the new mask. The entry table doesn't need to be re-sorted; its relative order is preserved across a resize, which is why insertion order survives resizes.

Let's record the versions clearly. The 3.6 change was submitted by INADA Naoki in issue 27350, and the release notes <RefLink :id="1" preview="Python Software Foundation, Python 3.6 What's New" /> describe it as an implementation detail — the documentation didn't guarantee the order. Python 3.7's What's New <RefLink :id="3" preview="Python Software Foundation, Python 3.7 What's New" /> explicitly says that `dict` maintaining insertion order has been declared part of the Python language specification. If you update upward, changing the value of an existing key doesn't change its order, and deleting then reinserting the same key puts it at the end <RefLink :id="4" preview="Python Software Foundation, dict, Python Standard Library documentation" />.

PEP 412 has another memory-saving approach, where instances' `__dict__` share one key table and each instance stores only values. That's what the key-sharing dict you usually read about refers to, and it's not the same thing as the compact layout in this article. The two can be used together; it's an optimization for instance objects. I'll just point at it here and not expand.

## What's next

The dict collision strategy is wrapped up; let's get back to trees. Earlier, [Red-Black Trees: Five Properties](14-red-black-tree.md) and [Rotations: Straightening a Lopsided Tree](13-rotation-avl.md) each built a tree, one pressed tight, one with looser color control. The standard library favors the latter and the Linux kernel picked it too, but the widely repeated claim that "red-black trees need fewer rotations than AVL" doesn't hold up under measurement. The next article, [AVL or Red-Black Trees?](28-avl-vs-red-black.md), puts the two side by side on the same table and looks at what height, rotations, and recoloring each cost.

<OnlineCompilerDemo
  title="CPython's dict probe sequence compared with linear probing"
  source-path="code/examples/vol3/primer_27_pydict_probe.cpp"
  description="On tables from 64 to 4096 cells, compares the cumulative probe counts of perturb probing and linear probing using keys with identical initial positions. Table size and key count can be checked in the source."
  allow-run
/>

<ReferenceCard title="References">
  <ReferenceItem
    :id="1"
    author="Python Software Foundation"
    title="Python 3.6 What's New"
    publisher="Python Software Foundation"
    chapter="Introduction of the compact dict and a comparison of memory use"
    url="https://docs.python.org/3/whatsnew/3.6.html"
  />
  <ReferenceItem
    :id="2"
    author="Python Software Foundation"
    title="Objects/dictobject.c"
    publisher="python/cpython repository"
    :year="2026"
    chapter="Implementation of PERTURB_SHIFT, USABLE_FRACTION, and the probe sequence"
    url="https://github.com/python/cpython/blob/main/Objects/dictobject.c"
  />
  <ReferenceItem
    :id="3"
    author="Python Software Foundation"
    title="Python 3.7 What's New"
    publisher="Python Software Foundation"
    chapter="Insertion order as part of the language specification"
    url="https://docs.python.org/3/whatsnew/3.7.html"
  />
  <ReferenceItem
    :id="4"
    author="Python Software Foundation"
    title="dict, Python Standard Library documentation"
    publisher="Python Software Foundation"
    chapter="How dictionaries preserve insertion order"
    url="https://docs.python.org/3/library/stdtypes.html#dict"
  />
</ReferenceCard>
