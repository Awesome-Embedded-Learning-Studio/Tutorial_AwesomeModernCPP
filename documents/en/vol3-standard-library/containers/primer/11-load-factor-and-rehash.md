---
title: "Load Factor and Rehash"
description: "Part 11 of the data structures primer. The previous article left chains that only get longer; this one puts the load factor (element count divided by bucket count) in charge of watching them: measured with libstdc++ on this machine, the default limit is 1.0, the insertion that pushes the load factor up to 1.000 swaps the bucket count from 13 to 29, among 100,000 insertions about forty exceed a hundred times the median and several of those land exactly on a rehash boundary, the most expensive is tens of thousands of times the median, and with reserve the total time is about twenty percent faster. Across a rehash, the address of the same element measured unchanged: pointers and references to elements stay valid, while every iterator is invalidated. Every output comes from a real run on this machine with g++ 16.2.1."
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
  source_hash: 722ed5636198660ff7b107295218102db0e1e18dcaf5b806961331b36d022b01
  translated_at: '2026-12-18T08:40:00+00:00'
  engine: deepseek-flash
  token_count: 4083
---

# Load Factor and Rehash

When the previous article, [Collisions: Chaining and Open Addressing](10-hash-collision.md), covered chaining, it left one fact hanging: the longer the chain, the slower the lookup, and finding a key means walking the chain comparing one element at a time, so the hash table slowly loses the edge that made it fast. If you keep stuffing elements in with nobody watching, the chains will sooner or later look no different from a plain linked list. Its closing handed this article two questions: at what load factor the table swaps buckets, and how expensive one swap is.

The hash table has a way of its own. A single number watches the average chain length; once that number climbs past a limit, the table swaps itself a set of more buckets and puts every element back in according to the new bucket count — the move is called a rehash. This article takes the whole thing apart: how the number is set, when it triggers, how expensive one rehash is, and what you are still holding after the expensive part is over.

## One Number Watching How Long Each Chain Is

The load factor is just two numbers divided. The element count `size()` divided by the bucket count `bucket_count()` gives you the average number of elements hanging on each chain; cppreference's `load_factor` page describes it as returning the average number of elements per bucket, so thirteen elements in thirteen buckets come out to a load factor of 1.0.

The load factor alone isn't enough; there has to be a line. cppreference's `max_load_factor` page states that it manages the upper limit on the average number of elements per bucket, and that the container automatically increases the bucket count when the load factor would exceed that threshold. The page doesn't say what the default is; I measured 1.0 on the libstdc++ that ships with g++ 16.2.1 on this machine (GCC's standard library implementation). Keep the distinction straight: the standard doesn't specify this default, 1.0 is libstdc++'s implementation choice, and a different standard library implementation needs to be measured again.

The precise wording for the trigger is on the `insert` page: after an insertion, if the element count is greater than the limit times the bucket count, the rehash happens right there. With a limit of 1.0 that means the element count has to exceed the bucket count before the buckets change, and the experiment below will show the 13, 29, and 59 boundaries hit without a single miss.

## The Insertion That Pushes the Load Factor to the Top

We feed an empty table from 0 to 70 elements, log one line per insertion, and keep only the lines from the first time the load factor climbs past 0.8 up to the next bucket swap, so the screen isn't full of identical numbers. The full program is at `code/examples/vol3/primer_11_rehash.cpp`; on this machine with g++ 16.2.1, compiled with `-std=c++23 -O2`:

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

Since nodes don't move house, the standard's invalidation rules already spell out the result. The Notes on cppreference's `std::unordered_map` page say that references and pointers to a key or to the data inside the container are invalidated only when that element is erased, even if the corresponding iterator has been invalidated. Iterators are not so lucky: in the invalidation table on the same page, `rehash`, `reserve`, `clear`, and `operator=` invalidate all iterators, while `insert` invalidates them only when it causes a rehash. We didn't try using an old iterator after a rehash in the program — that's undefined behavior — and citing the rule is enough.

Open addressing gives elements a different place to live, and one sentence is enough to point at the difference: the cell holds the element itself, growth has to actually move it, and after the move its address is entirely different, leaving any pointer to the element with nowhere to point. The [Collisions: Chaining and Open Addressing](10-hash-collision.md) article mentioned this when it covered open addressing.

## The Expensive Insertion Still Amortizes to a Constant

The expensive one is hidden among a hundred thousand data points, so we time each insertion separately. Insert 100,000 elements, record how long each insertion takes, and print the median, the maximum, how many exceed a hundred times the median, and how many elements were in the table when those happened (the timing section).

The timing section opens by weighing the timer itself: reading the clock back to back a hundred thousand times, its median essentially coincides with the cheap tier of the insertion timings. Each insertion timing reads the clock twice, so the cheap tier is mostly measuring the timer's overhead and real insertion time is smaller still. The hundred-times-the-median threshold is relative to that timer floor, and it is good enough for pulling out the expensive insertions. Of the forty-odd it picks out, 542, 1110, 2358, 5088, 10274, 20754, 42044, and 85230 fall right on rehash boundaries; the rest don't, so we file them under timing noise. The most expensive is tens of thousands of times the median. The shape is drawn below, and it is the same mold as the amortization chart in [Dynamic Arrays: A Block of Memory That Moves House](01-dynamic-array.md):

![The amortization of rehashing: almost every insertion is cheap, with an occasional tall spike on a bucket-swap boundary and the spikes spaced further and further apart](./asset/11-load-factor-and-rehash/rehash-cost.drawio)

For what the standard promises, we go to cppreference's `insert` page, which gives average O(1) and worst case O(size()), in those words since C++11. Daring to write "average" rests on the same reasoning worked out in [Dynamic Arrays: A Block of Memory That Moves House](01-dynamic-array.md): under a doubling strategy, adding up each move gives 1+2+4+…+N/2, less than N. The hash table is the same: the bucket count roughly doubles each step, the total of all element relinking across rehashes is less than twice the element count, and an occasional O(n) expensive insertion spread over a long run of cheap ones is still constant on average.

## If You Know How Much You'll Hold, Ask for the Buckets Up Front

If you know from the start that the table has to hold a hundred thousand entries, the answer is `reserve(100000)`. cppreference's `reserve` page states that it sets the bucket count so the container can hold at least count elements without exceeding the load factor limit, equivalent to calling `rehash(ceil(count / max_load_factor()))`, the same usage as vector's `reserve`, which [Dynamic Arrays: A Block of Memory That Moves House](01-dynamic-array.md) used to avoid growth.

The reserve section takes the median of five runs for each of the two ways of filling the table; the reserved run is about twenty percent faster, and all five runs I did showed the same direction. The speedup isn't as dramatic as avoiding growth for vector in [Dynamic Arrays: A Block of Memory That Moves House](01-dynamic-array.md); we didn't break down what was saved. One plausible source is that chaining's rehash only relinks nodes rather than moving elements, so a single one is already cheaper than vector's full-block copy, which leaves reserve less to save. No bucket swaps in the middle, no expensive insertions among them — that much reserve does guarantee. As for the complexity of `rehash` and `reserve` themselves, cppreference's respective pages give linear in the element count on average and quadratic in the worst case.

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

## Reference Resources

- [cppreference: std::unordered_map](https://en.cppreference.com/w/cpp/container/unordered_map): the iterator invalidation table (`rehash`, `reserve`, `clear`, and `operator=` invalidate all of them, `insert` only when it causes a rehash), and Notes saying references and pointers to a key or data are invalidated only when that element is erased, in the standard since C++11
- [cppreference: std::unordered_map::load_factor](https://en.cppreference.com/w/cpp/container/unordered_map/load_factor): returns the average number of elements per bucket
- [cppreference: std::unordered_map::max_load_factor](https://en.cppreference.com/w/cpp/container/unordered_map/max_load_factor): manages the upper limit on the average number of elements per bucket; the container adds buckets automatically when the load factor exceeds the threshold; the page doesn't state a default
- [cppreference: std::unordered_map::insert](https://en.cppreference.com/w/cpp/container/unordered_map/insert): after insertion, an element count greater than the limit times the bucket count triggers a rehash; complexity average O(1), worst case O(size())
- [cppreference: std::unordered_map::rehash](https://en.cppreference.com/w/cpp/container/unordered_map/rehash): the lower bound on the bucket count and the reordering semantics; complexity linear on average, quadratic in the worst case
- [cppreference: std::unordered_map::reserve](https://en.cppreference.com/w/cpp/container/unordered_map/reserve): equivalent to `rehash(ceil(count / max_load_factor()))`; complexity linear on average, quadratic in the worst case
- This article's online example: `code/examples/vol3/primer_11_rehash.cpp`, four experiments in one program, with output matching the fences in the text word for word
