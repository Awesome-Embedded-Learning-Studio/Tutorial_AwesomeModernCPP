---
title: "deque's Chunked Layout"
description: "Part 8 of the data structures primer. The three requirements left by the previous two articles — constant time at both ends, random access, and room to grow at any time — are all met at once by std::deque: elements are cut into a chain of fixed-size chunks, and a small array records the starting address of each chunk in order. The libstdc++ header defines _GLIBCXX_DEQUE_BUF_SIZE as 512, so 128 ints fit in each chunk. An actual address table from g++ 16.2.1 on this machine shows d[0] through d[127] contiguous and d[128] switching chunks. After a hundred thousand pushes at each end, not one element address changed, while every old address in the vector control group did. A hundred thousand random accesses with shuffled indices still land in tens of microseconds, about twice vector, the slowdown coming from the two dependent memory loads per lookup — read the map, then enter the chunk. The chunk-size definitions in MSVC and libc++ were checked as well."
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
  - "Ring Buffer: An Array That Loops Around"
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
  source_hash: 8a0b40473bda02f7d0f61ed8358a2ca50bd999fbfce11cd0a756ba6e990c00d7
  translated_at: '2026-12-18T08:40:00+00:00'
  engine: deepseek-flash
  token_count: 2937
---

# deque's Chunked Layout

The previous article ended on a problem: the ring buffer makes insertion and deletion at both ends constant time, at the cost of a fixed capacity — you have to know in advance how much it will hold. If you want all three requirements together — fast at both ends, direct access by index, and room to grow at any time — `std::deque` is the standard library's answer. This article lays out its memory to show how it pulls off all three.

## Structure: A Map and a Chain of Fixed-Size Chunks

Let's separate what the standard mandates from what implementations are free to choose: the standard doesn't specify how deque stores its data internally, only its complexities. cppreference's [std::deque](https://en.cppreference.com/w/cpp/container/deque) page states that random access is constant O(1), insertion and deletion at both ends is constant O(1), and insertion and deletion in the middle is linear O(n). The same page adds one description: a typical implementation uses a chain of fixed-size arrays allocated individually. So the chunking we're about to describe is, strictly speaking, how one particular implementation looks.

On this machine, g++ 16.2.1 uses libstdc++, GCC's standard library. Open `/usr/include/c++/16/bits/stl_deque.h` and the header says:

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

Words alone are no substitute for an address table. We put 300 elements into `std::deque<int>`, printed one address line every 16 indices, and appended two more lines for d[127] and d[128], running the next two experiments in the same pass. One run of the program does all three things (g++ 16.2.1, `-std=c++23 -O2`, complete program at `code/examples/vol3/primer_08_deque_blocks.cpp`), and its output matches the following three sections from top to bottom:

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

Chunk sizes vary a good deal between implementations, so we checked the other two as well. Microsoft's MSVC STL in `stl/inc/deque` now uses `_Block_size`: elements up to 1 byte get 16 per chunk, up to 2 bytes get 8, up to 4 bytes get 4, up to 8 bytes get 2, and anything larger gets 1; an `int` gets 4 per chunk. LLVM/Clang's libc++ under default configuration writes `__deque_block_size` in `include/deque`: when an element is smaller than 256 bytes, each chunk holds `4096 / sizeof(T)`; an `int` gets 1024 per chunk. The three sets of numbers don't agree, but the idea is the same: small chunks plus a map.

The program continues printing from that same run. We put 10 elements into `std::deque` and `std::vector` each and record their addresses. Then we push a hundred thousand times at both ends of the deque, while the vector can only push at the back, print the old addresses again, and do the timing for the third output block along the way (same complete program):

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

The three deque addresses are identical, while the vector's old address now points at completely unrelated memory. cppreference's iterator invalidation table agrees: inserting or deleting at either end of a deque invalidates all iterators, but references and pointers to elements stay valid, because the elements themselves never moved.

## Indexing Is Still Constant Time

Random access rests on two pieces of arithmetic. To find d[421], divide 421 by the chunk size 128 to get 3, then fetch the chunk address from slot 3 of the map. Take 421 modulo 128 to get 37, the 37th slot inside that chunk. One division, one modulo, and two dereferences — the count doesn't change with the number of elements, and these two steps are how the implementation delivers the constant the standard promises.

![421 divided by 128 picks the chunk; modulo 128 picks the slot](./asset/08-deque-blocks/index-two-steps.drawio)

The cost is right here too. Addresses within a chunk run consecutively, which the hardware prefetcher can exploit. Reaching the end of a chunk means a jump through the map, and the prefetcher can't guess where the new chunk is. A vector dereferences once and goes straight through. The two lines in the third output block above come from random accesses with the indices 0 through 99,999 shuffled, with both deque and vector timed five times and the median taken.

All five runs trend the same way, so let's speak in ratios: deque is about twice vector, both still in the same order of magnitude of tens of microseconds, with a single access in nanoseconds; the constant class hasn't changed. The gap comes from dependent loads. A deque access performs two memory loads — read the map, then enter the chunk — while a vector performs one. With shuffled indices the hardware prefetcher can't help either access stream, so the cost of those two dependent loads shows itself. Putting the earlier observations together, the full cost of deque is on the table. The object is bigger than vector, holding the map and the two pointers that remember the ends. A sequential traversal jumps between chunks. Insertion or deletion in the middle still has to move half the elements as a block, and the standard's promise for it is only linear O(n).

## Left for the Next Article

deque's subscripting is "work out the position, then jump straight there." On how to choose among vector, list, and deque, this volume's [deque, list, and forward_list: Three Alternatives to vector](../05-deque-list-forward-list.md) has a complete comparison table; look there. Instead of using i to compute a position, we can apply the idea once more, this time to a key: let the key compute its own index, and a lookup drops from two steps to one. That calls for a new character, the hash function. How it folds an arbitrary key into an array index is laid out in the next article, [Hash Functions: Turning a Key into an Index](09-hash-function.md).

## Reference Resources

- [cppreference: std::deque](https://en.cppreference.com/w/cpp/container/deque): the complexity list (random access O(1), insertion and deletion at both ends O(1), insertion and deletion in the middle O(n)), "a typical implementation uses a chain of individually allocated fixed-size arrays", and the iterator invalidation rules
- [cppreference: Containers library](https://en.cppreference.com/w/cpp/container): entry point for the iterator invalidation table
- [MSVC STL: stl/inc/deque](https://github.com/microsoft/STL/blob/main/stl/inc/deque): the definition of `_Block_size` (1 byte 16, 2 bytes 8, 4 bytes 4, 8 bytes 2, larger 1)
- [libc++: include/deque](https://github.com/llvm/llvm-project/blob/main/libcxx/include/deque): the definition of `__deque_block_size` (by default, elements under 256 bytes are split into 4096-byte chunks)
- This volume's [Ring Buffer: An Array That Loops Around](07-ring-buffer.md): the previous article, a fixed capacity traded for constant-time insert and delete
- This volume's [Stacks and Queues: Arrays with a Narrowed Interface](06-stack-and-queue.md): the article before that, both adapters default to deque underneath
