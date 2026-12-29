---
title: "deque's Chunked Layout"
description: "Part 8 of the data structures primer. The previous two articles left us wanting constant-time operations at both ends, random access, and room to grow. std::deque offers all three by storing elements in fixed-size chunks and keeping their starting addresses in order in a small array. The libstdc++ header defines _GLIBCXX_DEQUE_BUF_SIZE as 512, so each chunk holds 128 ints. Elements d[0] through d[127] are contiguous, and d[128] starts a new chunk. After 100,000 pushes at each end, every element kept its address, while every old address in the control vector changed. With shuffled indices, 100,000 random accesses still take only tens of microseconds, about twice as long as for vector. Each lookup needs two dependent loads: read the map, then access the chunk."
chapter: 7
order: 8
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
  - "Ring Buffer: An Array That Wraps Around"
  - "Stacks and Queues: Arrays with a Narrowed Interface"
related:
  - "deque, list, and forward_list: Three Alternatives to vector"
  - "Hash Functions: Turning a Key into an Index"
cpp_standard: [11]
current_status:
  title: Polishing in progress
  detail: This is an early LLM-written draft, published to gather feedback
  variant: polishing
translation:
  source: documents/vol3-standard-library/containers/primer/08-deque-blocks.md
  source_hash: ef053b63fa170b28ba8038bd3226f1976a2d26261b87fd1ebfaaaea187bb86ca
  translated_at: '2026-12-29T06:41:34+00:00'
  engine: anthropic
  token_count: 2632
---

# deque's Chunked Layout

The previous article ended on a problem: the ring buffer makes insertion and deletion at both ends constant time, at the cost of a fixed capacity — you have to know in advance how much it will hold. If you want all three requirements together — fast at both ends, direct access by index, and room to grow at any time — `std::deque` is the standard library's answer. This article lays out its memory to show how it pulls off all three.

## Structure: A Map and a Chain of Fixed-Size Chunks

Let's distinguish what the standard requires from what each implementation gets to choose. The standard specifies complexity, but leaves the internal layout of a deque open. The `std::deque` page on cppreference <RefLink :id="1" preview="cppreference, std::deque" /> lists constant time, O(1), for random access and for insertion and deletion at either end. Insertion and deletion in the middle take linear time, O(n). The same page describes a typical implementation as a sequence of separately allocated, fixed-size arrays. The chunked layout we'll look at below is one particular implementation's choice.

We're using libstdc++, GCC's standard library. Here's what we find in the `bits/stl_deque.h` header:

```cpp
#ifndef _GLIBCXX_DEQUE_BUF_SIZE
#define _GLIBCXX_DEQUE_BUF_SIZE 512
#endif

_GLIBCXX_CONSTEXPR inline size_t
__deque_buf_size(size_t __size)
{ return (__size < _GLIBCXX_DEQUE_BUF_SIZE
	  ? size_t(_GLIBCXX_DEQUE_BUF_SIZE / __size) : size_t(1)); }
```

What that says: when an element is smaller than 512 bytes, each chunk holds `512 / sizeof(T)` of them, otherwise a chunk holds 1. An `int` is 4 bytes, so each chunk gets 128 of them. The data doesn't live in one long contiguous run of memory; it's cut into many small arrays of 128 `int`s, and a separate small array records the starting address of each chunk in order. We'll call that array the map from here on.

We put 300 elements into a `std::deque<int>`, print the address of every 16th element starting at index 0, then add two lines for d[127] and d[128]. The same program runs the next two experiments as well. One run covers all three sections in order (full program in `code/examples/vol3/primer_08_deque_blocks.cpp`):

```terminal
$ g++ -std=c++23 -O2 primer_08_deque_blocks.cpp -o deque_blocks && ./deque_blocks 16
== experiment 1: block layout of std::deque<int> ==
element addresses, stride 16, plus d[127] and d[128]:
d[0] = 0x56cb84d87080
d[16] = 0x56cb84d870c0
d[32] = 0x56cb84d87100
d[48] = 0x56cb84d87140
d[64] = 0x56cb84d87180
d[80] = 0x56cb84d871c0
d[96] = 0x56cb84d87200
d[112] = 0x56cb84d87240
d[128] = 0x56cb84d87290
d[127] = 0x56cb84d8727c
d[128] = 0x56cb84d87290
sizeof(std::deque<int>) = 80
sizeof(std::vector<int>) = 24
```

Let's count through it. From d[0] to d[112] the addresses differ by a fixed 64 bytes between adjacent lines, 16 `int`s; keep counting and d[127] is exactly d[0] plus 508 bytes, still inside the same chunk. For d[128], if the memory were still contiguous, the address should be d[127] plus 4 bytes, but it jumps further: element 128 lives in another, newly allocated piece of memory. Chunks of 128 with addresses breaking between chunks matches the formula we worked out from the header. The last two lines are worth a look as well: the deque object itself is 80 bytes while vector is 24, and the extra is the map plus the two pointers that remember where the two ends are.

![The map records the starting address of each chunk; memory is contiguous inside a chunk and breaks between chunks, with the two ends at opposite sides](./asset/08-deque-blocks/deque-blocks.drawio)

## Why Both Ends Are Fast

Once chunking clicks, the secret of the two ends reveals itself. When appending at the back, if the last chunk isn't full, write into its next slot; if it is full, ask for a new chunk and record its address at the end of the map. The front is symmetric, recording at the start of the map. Existing elements are never moved. The map is what moves, and occasionally the map itself has to move to a bigger allocation, while the elements still stay put.

Chunk sizes vary considerably. Let's look at two more implementations. Microsoft's MSVC STL defines `_Block_size` in `stl/inc/deque`: a chunk holds 16 elements for sizes up to 1 byte, 8 for up to 2 bytes, 4 for up to 4 bytes, 2 for up to 8 bytes, and 1 for anything larger. That gives us 4 `int`s per chunk <RefLink :id="2" preview="Microsoft STL Team, stl/inc/deque in microsoft/STL" />. In the default configuration of libc++, the library used with LLVM and Clang, `__deque_block_size` in `include/deque` gives us `4096 / sizeof(T)` elements per chunk when an element is smaller than 256 bytes. That's 1024 `int`s per chunk <RefLink :id="3" preview="LLVM libc++, libcxx/include/deque in llvm/llvm-project" />. The numbers differ across all three libraries, but the idea is the same: small chunks plus a map.

Here's the rest of the output from the same run. We put 10 elements each into a `std::deque` and a `std::vector` and record their addresses. Then we push 100,000 times at each end of the deque and 100,000 times at the back of the vector, the only end where it supports a push. The same program prints the addresses of the original elements again and runs the timing test shown in the third block:

```terminal
== experiment 2: push at both ends, old addresses intact ==
deque before: [0]=0x56cb84d87700 [5]=0x56cb84d87714 [9]=0x56cb84d87724
deque after : [0]=0x56cb84d87700 [5]=0x56cb84d87714 [9]=0x56cb84d87724
vector before: [0]=0x56cb84d876b0
vector after : [0]=0x787444d3e010 (was 0x56cb84d876b0)

== experiment 3: random access (shuffled indices), 100000 lookups, 5 runs (microseconds) ==
deque : runs = 114.458 72.523 64.347 63.472 63.967, median = 64.347
vector: runs = 83.986 31.979 30.883 30.662 30.935, median = 30.935
```

All three deque addresses are unchanged, while the old vector address now points to unrelated memory. This matches the iterator invalidation table on cppreference <RefLink :id="4" preview="cppreference, Containers library" />: inserting or deleting at either end of a deque invalidates all iterators, but references and pointers to elements stay valid because the elements themselves haven't moved.

## Indexing Is Still Constant Time

Random access rests on two pieces of arithmetic. To find d[421], divide 421 by the chunk size 128 to get 3, then fetch the chunk address from slot 3 of the map. Take 421 modulo 128 to get 37, the 37th slot inside that chunk. One division, one modulo, and two dereferences — the count doesn't change with the number of elements, and these two steps are how the implementation delivers the constant the standard promises.

![421 divided by 128 picks the chunk; modulo 128 picks the slot](./asset/08-deque-blocks/index-two-steps.drawio)

The cost is right here too. Addresses within a chunk run consecutively, which the hardware prefetcher can exploit. Reaching the end of a chunk means a jump through the map, and the prefetcher can't guess where the new chunk is. A vector dereferences once and goes straight through. The two lines in the third output block above come from random accesses with the indices 0 through 99,999 shuffled, with both deque and vector timed five times and the median taken.

All five runs trend the same way, so let's speak in ratios: deque is about twice vector, both still in the same order of magnitude of tens of microseconds, with a single access in nanoseconds; the constant class hasn't changed. The gap comes from dependent loads. A deque access performs two memory loads — read the map, then enter the chunk — while a vector performs one. With shuffled indices the hardware prefetcher can't help either access stream, so the cost of those two dependent loads shows itself. Putting the earlier observations together, the full cost of deque is on the table. The object is bigger than vector, holding the map and the two pointers that remember the ends. A sequential traversal jumps between chunks. Insertion or deletion in the middle still has to move half the elements as a block, and the standard's promise for it is only linear O(n).

<StructureTrace kind="blocks" />

## Left for the Next Article

deque's subscripting is "work out the position, then jump straight there." On how to choose among vector, list, and deque, this volume's [deque, list, and forward_list: Three Alternatives to vector](../05-deque-list-forward-list.md) has a complete comparison table; look there. Instead of using i to compute a position, we can apply the idea once more, this time to a key: let the key compute its own index, and a lookup drops from two steps to one. That calls for a new character, the hash function. How it folds an arbitrary key into an array index is laid out in the next article, [Hash Functions: Turning a Key into an Index](09-hash-function.md).

For comparison, revisit the previous article, [Ring Buffer: An Array That Wraps Around](07-ring-buffer.md), where we traded fixed capacity for constant-time enqueue and dequeue. The article before that, [Stacks and Queues: Arrays with a Narrowed Interface](06-stack-and-queue.md), showed that both adapters use deque by default.

<ReferenceCard title="References">
  <ReferenceItem
    :id="1"
    author="cppreference.com"
    title="std::deque"
    publisher="cppreference.com"
    chapter="Complexity (O(1) random access, O(1) insertion and deletion at either end, O(n) insertion and deletion in the middle), typical storage in separately allocated fixed-size arrays, and iterator invalidation rules"
    url="https://en.cppreference.com/w/cpp/container/deque"
  />
  <ReferenceItem
    :id="2"
    author="Microsoft STL Team"
    title="_Block_size in the stl/inc/deque header"
    publisher="microsoft/STL repository"
    :year="2026"
    chapter="Definition of _Block_size on the main branch: 16 elements for 1 byte, 8 for 2 bytes, 4 for 4 bytes, 2 for 8 bytes, and 1 for larger elements"
    url="https://github.com/microsoft/STL/blob/main/stl/inc/deque"
  />
  <ReferenceItem
    :id="3"
    author="LLVM libc++"
    title="__deque_block_size in the include/deque header"
    publisher="llvm/llvm-project repository"
    :year="2026"
    chapter="Definition of __deque_block_size on the main branch: by default, elements smaller than 256 bytes use 4096-byte chunks"
    url="https://github.com/llvm/llvm-project/blob/main/libcxx/include/deque"
  />
  <ReferenceItem
    :id="4"
    author="cppreference.com"
    title="Containers library"
    publisher="cppreference.com"
    chapter="Overview of iterator invalidation across containers"
    url="https://en.cppreference.com/w/cpp/container"
  />
</ReferenceCard>
