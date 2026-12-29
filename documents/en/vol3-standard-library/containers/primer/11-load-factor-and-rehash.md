---
title: "Load Factor and Rehash"
description: "Part 11 of the data structures primer. We track the growing chains from the previous article with the load factor (element count divided by bucket count). We measured a default limit of 1.0 in libstdc++. The insertion that brings the load factor to 1.000 changes the bucket count from 13 to 29. Of 100,000 insertions, about forty took more than a hundred times the median, several right at rehash boundaries. The slowest took tens of thousands of times the median. Using reserve cut total time by about twenty percent. We observed that the same element kept its address across a rehash. Pointers and references to elements remain valid, but all iterators are invalidated."
chapter: 7
order: 11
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
  - "Dynamic Arrays: A Block of Memory That Moves House"
related:
  - "Binary Search Trees: Why Order Has to Live on a Tree"
  - "Deep Dive into unordered_map and unordered_set: Hash Tables, Buckets, and Custom Hashing"
cpp_standard: [11]
current_status:
  title: Polishing in progress
  detail: This is an early LLM-written draft, published to gather feedback
  variant: polishing
translation:
  source: documents/vol3-standard-library/containers/primer/11-load-factor-and-rehash.md
  source_hash: 1a16c745968ac69d25f16ae9bb7f370c6f2ea55b954fcdad0a1bddf26cf3b5be
  translated_at: '2026-12-29T06:41:17+00:00'
  engine: anthropic
  token_count: 3466
---

# Load Factor and Rehash

When the previous article, [Collisions: Chaining and Open Addressing](10-hash-collision.md), covered chaining, it left one fact hanging: the longer the chain, the slower the lookup, and finding a key means walking the chain comparing one element at a time, so the hash table slowly loses the edge that made it fast. If you keep stuffing elements in with nobody watching, the chains will sooner or later look no different from a plain linked list. Its closing handed this article two questions: at what load factor the table swaps buckets, and how expensive one swap is.

The hash table has a way of its own. A single number watches the average chain length; once that number climbs past a limit, the table swaps itself a set of more buckets and puts every element back in according to the new bucket count — the move is called a rehash. This article takes the whole thing apart: how the number is set, when it triggers, how expensive one rehash is, and what you are still holding after the expensive part is over.

## One Number Watching How Long Each Chain Is

To get the load factor, we just divide two numbers. Divide the element count `size()` by the bucket count `bucket_count()` and we have the average number of elements on each chain. That's how cppreference describes the return value of `load_factor` <RefLink :id="1" preview="cppreference, std::unordered_map::load_factor" />: the average number of elements per bucket. Thirteen elements in thirteen buckets give us a load factor of 1.0.

The load factor alone isn't enough. We also need a threshold. According to cppreference, `max_load_factor` <RefLink :id="2" preview="cppreference, std::unordered_map::max_load_factor" /> manages the upper limit on the average number of elements per bucket. The container automatically increases the bucket count when the load factor would exceed that threshold. The page doesn't give a default value. We measured 1.0 in libstdc++ (GCC's standard library implementation). Keep the distinction in mind: the standard doesn't specify this default. The value 1.0 is libstdc++'s choice, so if you switch to another standard library implementation, measure it again.

The `insert` page <RefLink :id="3" preview="cppreference, std::unordered_map::insert" /> spells out exactly when a rehash happens: right after an insertion that brings the element count above the limit times the bucket count. With a limit of 1.0, the element count has to exceed the bucket count. We'll see that happen at all three boundaries in the experiment below: 13, 29, and 59.

## The Insertion That Pushes the Load Factor to the Top

We start with an empty table and take it from 0 to 70 elements, logging one line per insertion. To avoid a screenful of repetitive numbers, we keep only the lines from when the load factor first exceeds 0.8 through the next rehash. The full program is at `code/examples/vol3/primer_11_rehash.cpp`:

```terminal
$ g++ -std=c++23 -O2 -o primer_11_rehash code/examples/vol3/primer_11_rehash.cpp
$ ./primer_11_rehash
=== exp1: load factor growth, insert 70 elements ===
  size bucket_count load_factor max_load_factor
    11           13       0.846             1.0
    12           13       0.923             1.0
    13           13       1.000             1.0
    14           29       0.483             1.0  <- rehash
    24           29       0.828             1.0
    25           29       0.862             1.0
    26           29       0.897             1.0
    27           29       0.931             1.0
    28           29       0.966             1.0
    29           29       1.000             1.0
    30           59       0.508             1.0  <- rehash
    48           59       0.814             1.0
    49           59       0.831             1.0
    50           59       0.847             1.0
    51           59       0.864             1.0
    52           59       0.881             1.0
    53           59       0.898             1.0
    54           59       0.915             1.0
    55           59       0.932             1.0
    56           59       0.949             1.0
    57           59       0.966             1.0
    58           59       0.983             1.0
    59           59       1.000             1.0
    60          127       0.472             1.0  <- rehash
```

Let's read it section by section. The load factor climbs; at size 13 it is exactly 1.000, the limit has not been exceeded, and the insertion that takes size to 14 swaps the bucket count from 13 to 29, dropping the load factor back to 0.483 and cutting the average chain length in half. Follow it down: twenty-nine buckets hold up to size 29, then thirty moves to fifty-nine, fifty-nine to one hundred twenty-seven, the same rhythm every time. The bucket counts are primes, roughly doubling from one step to the next; we measured that in [Hash Functions: Turning a Key into an Index](09-hash-function.md), and the output here agrees with it, so I won't prove it again. The doubling rhythm is something we will need in the amortized analysis later.

The fence below holds three outputs from the same run, pasted in order: per-insertion timing, the reserve comparison, and the address across a rehash:

```terminal
=== exp2: per-insert timing, insert 100000 elements ===
clock pair overhead median: 21 ns
median insert  : 22 ns
max insert     : 548497 ns
total          : 6280067 ns
inserts > 100x median: 42
sizes at those inserts: 542 1110 2358 4005 5088 9364 10274 13656 16856 16983 16984 19928 20754 28429 31373 31629 34316 35341 37901 41101 42044 56672 57824 60896 61024 64224 65120 66747 66784 67424 69344 73568 73696 76896 77792 80096 83296 84064 84192 85230 85251 97002
final bucket_count: 172933

=== exp3: reserve vs no reserve, 5 runs each ===
with reserve    median: 4270488 ns
without reserve median: 5322303 ns

=== exp3b: address of one element across a rehash ===
before rehash: key=7 value=70 buckets=13 address=0x641386e37cfc
after  rehash: key=7 value=70 buckets=4349 address=0x641386e37cfc
same address: yes
```

## The Buckets Changed, the Elements Didn't Move

The two address lines before and after the rehash are the measurement this article most wants to leave you with: the address you get back for the same element is identical before and after. In a chaining structure each element lives in its own node on the heap, and the buckets store only pointers to nodes (the previous article, [Collisions: Chaining and Open Addressing](10-hash-collision.md), checked this in the libstdc++ headers). A rehash rearranges the bucket array; the nodes stay put, and only which chain they hang on changes.

![Before and after a rehash: the bucket array goes from 13 to 29, the same node keeps its address and only moves to a new bucket's chain](./asset/11-load-factor-and-rehash/rehash-relink.drawio)

With the nodes staying put, the standard's invalidation rules make sense. The Notes on cppreference's `std::unordered_map` page <RefLink :id="4" preview="cppreference, std::unordered_map" /> say that references and pointers to a key or to the data inside the container are invalidated only when that element is erased, even if the corresponding iterator has already been invalidated. Iterators aren't so lucky: in the table on the same page, `rehash`, `reserve`, `clear`, and `operator=` invalidate all iterators, while `insert` invalidates them only when it causes a rehash. We didn't try using an old iterator after a rehash in the program. That's undefined behavior, so we'll stick to the rule.

With open addressing, the slot holds the element itself. Growing the table means moving the elements, so their addresses change and existing pointers no longer point to them. We saw this in the section on open addressing in [Collisions: Chaining and Open Addressing](10-hash-collision.md).

<StructureTrace kind="rehash" />

## The Expensive Insertion Still Amortizes to a Constant

The expensive one is hidden among a hundred thousand data points, so we time each insertion separately. Insert 100,000 elements, record how long each insertion takes, and print the median, the maximum, how many exceed a hundred times the median, and how many elements were in the table when those happened (the timing section).

The timing section opens by weighing the timer itself: reading the clock back to back a hundred thousand times, its median essentially coincides with the cheap tier of the insertion timings. Each insertion timing reads the clock twice, so the cheap tier is mostly measuring the timer's overhead and real insertion time is smaller still. The hundred-times-the-median threshold is relative to that timer floor, and it is good enough for pulling out the expensive insertions. Of the forty-odd it picks out, 542, 1110, 2358, 5088, 10274, 20754, 42044, and 85230 fall right on rehash boundaries; the rest don't, so we file them under timing noise. The most expensive is tens of thousands of times the median. The shape is drawn below, and it is the same mold as the amortization chart in [Dynamic Arrays: A Block of Memory That Moves House](01-dynamic-array.md):

![The amortization of rehashing: almost every insertion is cheap, with an occasional tall spike on a bucket-swap boundary and the spikes spaced further and further apart](./asset/11-load-factor-and-rehash/rehash-cost.drawio)

What does the standard promise? The `insert` page on cppreference <RefLink :id="3" preview="cppreference, std::unordered_map::insert" /> gives O(1) on average and O(size()) in the worst case, going back to C++11. The reasoning behind that average is the same as in [Dynamic Arrays: A Block of Memory That Moves House](01-dynamic-array.md): when capacity doubles, the total number of elements moved is 1+2+4+…+N/2, less than N. In our hash table, the bucket count roughly doubles at each step, and the total number of elements we relink across all rehashes is less than twice the element count. Spread an occasional expensive O(n) insertion over a long run of cheap ones and the average cost is still constant.

## If You Know How Much You'll Hold, Ask for the Buckets Up Front

If you know from the start that the table has to hold a hundred thousand entries, call `reserve(100000)`. As cppreference explains, `reserve` <RefLink :id="5" preview="cppreference, std::unordered_map::reserve" /> sets the bucket count high enough to hold at least `count` elements without exceeding the load factor limit. It's equivalent to calling `rehash(ceil(count / max_load_factor()))`. We use it just like vector's `reserve`, which let us avoid reallocations in [Dynamic Arrays: A Block of Memory That Moves House](01-dynamic-array.md).

In the `reserve` comparison, we filled the table both ways and took the median of five runs each. Using `reserve` was about twenty percent faster. That's a smaller speedup than we saw when we avoided growing a vector in [Dynamic Arrays: A Block of Memory That Moves House](01-dynamic-array.md). We didn't measure the savings separately, but one plausible explanation is that rehashing with chaining just relinks nodes without moving elements. That's already cheaper than copying an entire vector, so there's less for `reserve` to save. What `reserve` does guarantee is that we avoid those expensive mid-run insertions that trigger a rehash. The cppreference pages for `rehash` and `reserve` <RefLink :id="6" preview="cppreference, std::unordered_map::rehash" /> give the same complexity for both operations: linear in the number of elements on average, quadratic in the worst case.

If you want to move the limit itself, `max_load_factor(0.5)` is a way to set it; buckets will swap more often and chains will be shorter, at the cost of memory. Deeper usage is in this volume's [Deep Dive into unordered_map and unordered_set: Hash Tables, Buckets, and Custom Hashing](../07-unordered-map-set-deep-dive.md); this article stops here.

Everything you take away from this article can be rerun by hand online:

<OnlineCompilerDemo
  title="Load factor climb, expensive insertions, reserve comparison"
  source-path="code/examples/vol3/primer_11_rehash.cpp"
  description="Run it online: the insertion after the load factor reaches 1.000 swaps the buckets. The few dozen expensive insertions line up with a series of rehash boundaries. The two address lines for the same element before and after the rehash match. The timing numbers will change on your machine; the shape won't."
  allow-run
/>

## What Comes Next

The hash table gets lookup down to constant on average, at the price of remembering nothing about insertion order; the order you iterate in isn't yours to choose. To walk from smallest to largest you'd have to copy the elements out and sort them, and doing that every time loses you the saving. To have both order and fast lookup you need a different structure that grows order into itself; we'll meet it in [Binary Search Trees: Why Order Has to Live on a Tree](12-binary-search-tree.md).

<ReferenceCard title="References">
  <ReferenceItem
    :id="1"
    author="cppreference.com"
    title="std::unordered_map::load_factor"
    publisher="cppreference.com"
    chapter="Returns the average number of elements per bucket."
    url="https://en.cppreference.com/w/cpp/container/unordered_map/load_factor"
  />
  <ReferenceItem
    :id="2"
    author="cppreference.com"
    title="std::unordered_map::max_load_factor"
    publisher="cppreference.com"
    chapter="Manages the upper limit on the average number of elements per bucket. The container automatically adds buckets when the load factor exceeds the threshold. The page does not specify a default value."
    url="https://en.cppreference.com/w/cpp/container/unordered_map/max_load_factor"
  />
  <ReferenceItem
    :id="3"
    author="cppreference.com"
    title="std::unordered_map::insert"
    publisher="cppreference.com"
    chapter="An insertion triggers a rehash if the resulting element count exceeds the limit times the bucket count. O(1) on average, O(size()) in the worst case."
    url="https://en.cppreference.com/w/cpp/container/unordered_map/insert"
  />
  <ReferenceItem
    :id="4"
    author="cppreference.com"
    title="std::unordered_map"
    publisher="cppreference.com"
    chapter="Iterator invalidation table: rehash, reserve, clear, and operator= invalidate all iterators. insert invalidates them only if it causes a rehash. The Notes explain that references and pointers to keys or data remain valid until the element is erased. In the standard since C++11."
    url="https://en.cppreference.com/w/cpp/container/unordered_map"
  />
  <ReferenceItem
    :id="5"
    author="cppreference.com"
    title="std::unordered_map::reserve"
    publisher="cppreference.com"
    chapter="Equivalent to rehash(ceil(count / max_load_factor())). Linear on average, quadratic in the worst case."
    url="https://en.cppreference.com/w/cpp/container/unordered_map/reserve"
  />
  <ReferenceItem
    :id="6"
    author="cppreference.com"
    title="std::unordered_map::rehash"
    publisher="cppreference.com"
    chapter="Lower bound on the bucket count and how elements are rearranged. Linear on average, quadratic in the worst case."
    url="https://en.cppreference.com/w/cpp/container/unordered_map/rehash"
  />
</ReferenceCard>
