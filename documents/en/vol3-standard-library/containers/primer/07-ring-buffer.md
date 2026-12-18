---
title: "Ring Buffer: An Array That Wraps Around"
description: "An array used as a queue has to shift everything left on each dequeue; join its two ends into a ring and let head and tail walk around, and no element has to move a single step. A real run in a buffer of capacity 8 wraps 9 back to the start and rejects 10 because the buffer is full, and a timing comparison of 100,000 enqueue/dequeue pairs pits vector, std::queue, and a hand-written ring buffer against each other, median of five runs. What you take away: how the indices wrap, where the two common solutions to the empty/full ambiguity go, and what a fixed capacity buys you."
chapter: 7
order: 7
tags:
  - host
  - cpp-modern
  - 容器
  - 基础
  - 入门
  - beginner
  - 循环缓冲区
difficulty: beginner
platform: host
reading_time_minutes: 8
prerequisites:
  - "Stacks and Queues: Arrays with a Narrowed Interface"
  - "Dynamic Arrays: A Block of Memory That Moves House"
related:
  - "deque's Chunked Layout"
  - "mini STL in Practice (Part 4): RingBuffer — the Shortest Introduction to Ring Buffers"
cpp_standard: [11]
current_status:
  title: Polishing in progress
  detail: This is an early LLM-written draft, published to gather feedback
  variant: polishing
translation:
  source: documents/vol3-standard-library/containers/primer/07-ring-buffer.md
  source_hash: 00d7d78c9c0bfc44bc8a2cee0073cdd9363fedd5c4dec89821700290b4abe1fe
  translated_at: '2026-12-18T08:40:00+00:00'
  engine: deepseek-flash
  token_count: 2848
---

# Ring Buffer: An Array That Wraps Around

The previous article, [Stacks and Queues: Arrays with a Narrowed Interface](06-stack-and-queue.md), ended by leaving a problem on the table. We hold a plain array, but a queue insists on two openings: in at the tail, out at the head; each dequeue shifts everything that's left one cell to the left. An array holding ten elements moves nine on a dequeue, so every dequeue is O(n) — the trouble starts after the removal, when the rest have to step forward to fill the gap at the front.

Wait a moment — does it really need filling? Ask it a different way: after a dequeue, leave the opening at the front empty, let the read position step forward on its own, and let the write position go wherever it was going anyway. Can that work? It can. Only one last step is missing: when the write position reaches the end of the array, it turns around and goes back to the start. Join head to tail and the array is conceptually a ring; the moving cost of dequeue is avoided at the root, and it has a name: a ring buffer.

## How the Indices Wrap: Logical Index Modulo Capacity

The arithmetic inside the ring fits in one line. The position that is logically the i-th has physical index `i % N` (N being the capacity); watching the two indices walk independently is enough:

```cpp
buf[tail] = v;            // 入队：写在 tail
tail = (tail + 1) % N;    // 写完 tail 前移，走到 N 就绕回 0
v = buf[head];            // 出队：从 head 读
head = (head + 1) % N;    // 读完 head 前移
```

Notice the work `%` does: it folds the end of the linear array back to the start. With capacity 8, index 7 takes one more step and lands back at 0; logical index 8 modulo 8 comes out 0. The array is the same block of memory from creation to destruction; all that moves from start to finish is the two integers head and tail.

## Watching It Wrap Around

The formula alone doesn't feel solid, so let's run it for real. With capacity set to 8 and the empty/full distinction made by sacrificing one cell, the full program is at `code/examples/vol3/primer_07_ring_demo.cpp`; only the core lines are listed below (g++ 16.2.1, compiled with `-std=c++23 -O2`):

```cpp
constexpr int N = 8;
int buf[N];
int head = 0, tail = 0;

bool full() { return (tail + 1) % N == head; }
bool push(int v) { if (full()) return false; buf[tail] = v; tail = (tail + 1) % N; return true; }
void pop() { head = (head + 1) % N; }
```

We have the program enqueue 1 through 6, dequeue twice, then enqueue 7 through 10. Each push prints one line, the two pops merge into one snapshot, and an empty cell prints as a dot:

```terminal
$ g++ -std=c++23 -O2 primer_07_ring_demo.cpp -o ring_demo && ./ring_demo
push  1            head=0 tail=1  [ 1 . . . . . . . ]
push  2            head=0 tail=2  [ 1 2 . . . . . . ]
push  3            head=0 tail=3  [ 1 2 3 . . . . . ]
push  4            head=0 tail=4  [ 1 2 3 4 . . . . ]
push  5            head=0 tail=5  [ 1 2 3 4 5 . . . ]
push  6            head=0 tail=6  [ 1 2 3 4 5 6 . . ]
pop x2
after pop head=2 tail=6  [ . . 3 4 5 6 . . ]
push  7            head=2 tail=7  [ . . 3 4 5 6 7 . ]
push  8            head=2 tail=0  [ . . 3 4 5 6 7 8 ]
push  9            head=2 tail=1  [ 9 . 3 4 5 6 7 8 ]
push 10            head=2 tail=1  [ 9 . 3 4 5 6 7 8 ]
```

Let's read it line by line. Enqueue 1 through 6, and tail walks from 0 to 6 with the elements all housed on the right half. After two dequeues head walks to 2; the old values of 1 and 2 stay in place unerased and print as dots. At push 8, tail moves past 7 and wraps back to 0 modulo 8, so 9 gets written at index 0 and the whole array has wrapped around. At push 10, `(tail + 1) % N` comes out exactly equal to head, `full()` decides the buffer is full, 10 is rejected, and the array's last line doesn't move an inch.

The figure shows the state after push 8, with head and tail drawn separately and arrows marking where the next dequeue and enqueue will land:

![A ring buffer mid-wrap: head points at the dequeue position, tail points at the enqueue position](./asset/07-ring-buffer/ring-loop.drawio)

## When head and tail Coincide: Empty or Full?

Here comes the trouble. When head equals tail the array is empty, but when tail has gone a full lap and caught up with head the array is full; empty and full look exactly the same in those two integers, so from head and tail alone we can't tell them apart. There are two common roads. One sacrifices a cell so tail can never catch head: it holds N minus 1 elements at the price of one wasted cell, and it's what this article's experiment uses — push 10 being rejected is that rule in action. The other keeps a separate counter recording how many are in right now: no cell wasted, at the price of maintaining one more integer on every push and pop. More ways to tell empty from full and a complete implementation are in vol8's [mini STL in Practice (Part 4): RingBuffer — the Shortest Introduction to Ring Buffers](../../../vol8-domains/data-structure/04-ring-buffer.md); this article only touches on it.

## Fixed Capacity, and It Isn't in the Standard Library Either

A ring buffer doesn't grow, and the cost has to be laid out. You have to know how much you'll hold in advance: capacity 8 means 8, and a write when it's full is either rejected or overwrites the oldest element according to policy. The Boost library's ring buffer implementation is called Boost.CircularBuffer, and its documentation states that the choice once full is to overwrite. For a container that is fast at both ends and can grow at any time, switch to the standard library's `std::deque`; cppreference's deque page lists insertion and deletion at both ends as constant O(1) in its complexity table — the previous article noted that, and this one just points back.

One more fact we checked on its own: the standard library's container list has no ring buffer. cppreference's containers page lays out five categories clearly — sequence containers, associative containers, unordered associative containers, container adaptors, and views — and none of them carries its name. In industry, ring buffers live in libraries and kernels: Boost.CircularBuffer is a fixed-length sequence container in Boost supporting random-access iterators, constant-time insertion and deletion at both ends, and overwriting the oldest element when full. The Linux kernel has a kfifo interface; looking through the kernel API documentation, the kfifo interface section lists enqueue, dequeue, empty, and full interfaces one by one, all clearly laid out.

## Timing: Three Queues Doing the Same Job

With the complexity done, we put three contestants on the same workload: enqueue N, then dequeue N, with N at a hundred thousand. The first contestant uses `std::vector` as a queue: enqueue with `push_back`, dequeue with `erase(begin())`. Next up is `std::queue<int>`, defaulting to `deque` underneath. The finale is the hand-written ring buffer from the wrap demo above, with physical capacity N plus 1 so it holds N. Both vector and the ring buffer reserve capacity in advance so growth doesn't muddy things; each runs five times and we take the median (g++ 16.2.1, `-std=c++23 -O2`, full program at `code/examples/vol3/primer_07_ring_bench.cpp`):

```terminal
$ g++ -std=c++23 -O2 primer_07_ring_bench.cpp -o ring_bench && ./ring_bench
enqueue N + dequeue N, N = 100000, 5 runs each (microseconds):
vector erase(begin()): runs = 108701 110320 114746 119098 127165, median = 114746
std::queue<int>      : runs = 72 85 113 144 219, median = 113
ring buffer          : runs = 334 336 344 397 578, median = 344
```

All five runs point the same way, so we'll only talk multiples. Vector shifts everything left on every dequeue; a hundred thousand enqueues plus a hundred thousand dequeues move roughly five billion integers, three orders of magnitude slower than `std::queue` and more than two orders slower than the ring buffer. `std::queue` and the hand-written ring buffer sit in the same order of magnitude, both managing to never move an element a step. We didn't dig into the causes; one visible source is that the hand-written version does a division and modulo on every step, while deque's operations at both ends are polished constants.

## Saved for the Next Article

A new question follows. A ring buffer's capacity is fixed, but if you want constant-time insertion and deletion at both ends, random access, and growth at any time, you need a different structure. `std::queue` defaults to sitting on `std::deque`; how deque stitches fixed-length arrays into a queue with two openings that can still grow is laid out in the next article, [deque's Chunked Layout](08-deque-blocks.md).

## Reference Resources

- [cppreference: Containers library](https://en.cppreference.com/w/cpp/container): the complete list of the five container categories — sequence, associative, unordered associative, adaptors, and views — contains no ring buffer
- [cppreference: std::deque](https://en.cppreference.com/w/cpp/container/deque): the complexity table lists insertion and deletion at both ends as constant O(1)
- [Boost.CircularBuffer](https://www.boost.org/doc/libs/latest/doc/html/circular_buffer.html): a fixed-length sequence container; when capacity is exhausted, new writes overwrite the oldest elements; constant-time insertion and deletion at both ends
- [Linux kernel API: kfifo interface](https://docs.kernel.org/6.8/core-api/kernel-api.html): the kernel FIFO interface section, a list of enqueue, dequeue, empty, and full interfaces
- This volume's [Stacks and Queues: Arrays with a Narrowed Interface](06-stack-and-queue.md): the previous article, an array as a queue shifts everything left on dequeue
- vol8 [mini STL in Practice (Part 4): RingBuffer — the Shortest Introduction to Ring Buffers](../../../vol8-domains/data-structure/04-ring-buffer.md): solutions for telling empty from full, and a complete ring buffer implementation
