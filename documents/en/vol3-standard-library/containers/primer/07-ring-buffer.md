---
title: "Ring Buffer: An Array That Wraps Around"
description: "A plain array used as a queue shifts everything left on each dequeue. Join the ends into a ring and let the head and tail indices wrap around instead, and no element has to move. The output for a buffer of capacity 8 shows 9 wrapping back to the start and 10 being rejected because the buffer is full. We compare vector, std::queue, and a hand-written ring buffer over 100,000 enqueues and dequeues, taking the median of five runs. We cover how indices wrap, two ways to distinguish empty from full, and what we gain by fixing the capacity."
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
  - "mini STL in Action (4): RingBuffer, the Shortest Introduction to a Ring"
cpp_standard: [11]
current_status:
  title: Polishing in progress
  detail: This is an early LLM-written draft, published to gather feedback
  variant: polishing
translation:
  source: documents/vol3-standard-library/containers/primer/07-ring-buffer.md
  source_hash: 6901960181b6bbc5bb4a3624b285058ff67c45df26f7fcb8d81e41d465df8b45
  translated_at: '2026-12-29T06:41:34+00:00'
  engine: anthropic
  token_count: 2574
---

# Ring Buffer: An Array That Wraps Around

The previous article, [Stacks and Queues: Arrays with a Narrowed Interface](06-stack-and-queue.md), ended by leaving a problem on the table. We hold a plain array, but a queue insists on two openings: in at the tail, out at the head; each dequeue shifts everything that's left one cell to the left. An array holding ten elements moves nine on a dequeue, so every dequeue is O(n) — the trouble starts after the removal, when the rest have to step forward to fill the gap at the front.

Wait a moment — does it really need filling? Ask it a different way: after a dequeue, leave the opening at the front empty, let the read position step forward on its own, and let the write position go wherever it was going anyway. Can that work? It can. Only one last step is missing: when the write position reaches the end of the array, it turns around and goes back to the start. Join head to tail and the array is conceptually a ring; the moving cost of dequeue is avoided at the root, and it has a name: a ring buffer.

## How the Indices Wrap: Logical Index Modulo Capacity

The arithmetic inside the ring fits in one line. The position that is logically the i-th has physical index `i % N` (N being the capacity); watching the two indices walk independently is enough:

```cpp
buf[tail] = v;            // Enqueue: write at tail
tail = (tail + 1) % N;    // Advance tail after writing, wrapping from N to 0
v = buf[head];            // Dequeue: read at head
head = (head + 1) % N;    // Advance head after reading
```

Notice the work `%` does: it folds the end of the linear array back to the start. With capacity 8, index 7 takes one more step and lands back at 0; logical index 8 modulo 8 comes out 0. The array is the same block of memory from creation to destruction; all that moves from start to finish is the two integers head and tail.

## Watching It Wrap Around

Let's see the formula in action. We'll set the capacity to 8 and leave one slot unused to distinguish an empty buffer from a full one. The full program is in `code/examples/vol3/primer_07_ring_demo.cpp`. Here are the lines that do the work:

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

<StructureTrace kind="ring" />

## When head and tail Coincide: Empty or Full

Here's the problem. When head equals tail, the buffer is empty. But if tail makes a full lap and catches up with head, the buffer is full. We can't tell the two states apart by looking at those indices alone. One common solution is to leave a slot unused so tail can never catch up with head. That gives us room for N minus 1 elements at the cost of one slot. It's the approach we used above, and it's why the buffer rejected 10. The other common solution is to keep a separate count of the elements in the buffer. We can use every slot, but we have to update one more integer on every push and pop.

## Fixed Capacity, and It Isn't in the Standard Library Either

A ring buffer doesn't grow, so we need to know up front how much space we'll need. A capacity of 8 stays at 8. Once the buffer is full, the policy determines whether a new write fails or overwrites the oldest element. Boost's implementation, Boost.CircularBuffer, documents its choice <RefLink :id="2" preview="Boost, Boost.CircularBuffer documentation, 2013" />: it overwrites. If you need fast operations at both ends and room to grow, use the standard library's `std::deque`. As we saw last time, the complexity table on cppreference's deque page <RefLink :id="1" preview="cppreference, std::deque" /> lists insertion and deletion at either end as constant time, O(1).

One more thing: the standard library's list of containers doesn't include a ring buffer. The Containers library page on cppreference <RefLink :id="3" preview="cppreference, Containers library" /> lists five categories: sequence containers, associative containers, unordered associative containers, container adapters, and views. None includes a ring buffer. In practice, you'll find ring buffers in libraries and kernels. Boost.CircularBuffer is a fixed-capacity sequence container in Boost. It supports random-access iterators, offers constant-time insertion and removal at both ends, and overwrites the oldest element when full <RefLink :id="2" preview="Boost, Boost.CircularBuffer documentation, 2013" />. The Linux kernel provides a kfifo interface. The “kfifo interface” section of the kernel API documentation lists the functions for enqueueing, dequeueing, and checking whether the buffer is empty or full <RefLink :id="4" preview="Linux kernel documentation, kfifo interface" />.

## Timing: Three Queues Doing the Same Job

Now that we've looked at complexity, let's time three implementations on the same workload: enqueue N elements, then dequeue N, with N set to 100,000. First we use `std::vector` as a queue, enqueueing with `push_back` and dequeueing with `erase(begin())`. Next comes `std::queue<int>` with its default underlying `deque`. Finally, we'll use the ring buffer from the wraparound demo, giving it N plus 1 physical slots so it can hold N elements. We reserve space for both the vector and the ring buffer in advance to keep reallocation out of the timings. We take the median of five runs for each implementation (full program in `code/examples/vol3/primer_07_ring_bench.cpp`):

```terminal
$ g++ -std=c++23 -O2 primer_07_ring_bench.cpp -o ring_bench && ./ring_bench
enqueue N + dequeue N, N = 100000, 5 runs each (microseconds):
vector erase(begin()): runs = 108701 110320 114746 119098 127165, median = 114746
std::queue<int>      : runs = 72 85 113 144 219, median = 113
ring buffer          : runs = 334 336 344 397 578, median = 344
```

All five runs show the same pattern, so let's compare ratios. The vector shifts every remaining element left on each dequeue. Across 100,000 enqueues and 100,000 dequeues, it moves roughly five billion integers and takes three orders of magnitude longer than `std::queue` and more than two orders of magnitude longer than the ring buffer. The timings for `std::queue` and our hand-written ring buffer are in the same order of magnitude, and neither has to shift any elements. We didn't dig further into the difference, but one thing stands out: our implementation takes a remainder by division at every step, while `deque` has well-optimized constant-time operations at both ends.

## Saved for the Next Article

A new question follows. A ring buffer's capacity is fixed, but if you want constant-time insertion and deletion at both ends, random access, and growth at any time, you need a different structure. `std::queue` defaults to sitting on `std::deque`; how deque stitches fixed-length arrays into a queue with two openings that can still grow is laid out in the next article, [deque's Chunked Layout](08-deque-blocks.md).

<ReferenceCard title="References">
  <ReferenceItem
    :id="1"
    author="cppreference.com"
    title="std::deque"
    publisher="cppreference.com"
    chapter="The complexity table lists insertion and deletion at both ends as constant time, O(1)"
    url="https://en.cppreference.com/w/cpp/container/deque"
  />
  <ReferenceItem
    :id="2"
    author="Boost"
    title="Boost.CircularBuffer"
    publisher="boost.org"
    :year="2013"
    chapter="A fixed-capacity sequence container with constant-time insertion and deletion at both ends. New writes overwrite the oldest element when full. Page copyright 2003–2013"
    url="https://www.boost.org/doc/libs/latest/doc/html/circular_buffer.html"
  />
  <ReferenceItem
    :id="3"
    author="cppreference.com"
    title="Containers library"
    publisher="cppreference.com"
    chapter="The full list of sequence containers, associative containers, unordered associative containers, adapters, and views includes no ring buffer"
    url="https://en.cppreference.com/w/cpp/container"
  />
  <ReferenceItem
    :id="4"
    author="Linux kernel documentation"
    title="kfifo interface, The Linux Kernel API"
    publisher="docs.kernel.org"
    chapter="The kernel FIFO section lists functions for enqueueing, dequeueing, and testing for empty and full buffers. Documentation version 6.8.0"
    url="https://docs.kernel.org/6.8/core-api/kernel-api.html"
  />
</ReferenceCard>
