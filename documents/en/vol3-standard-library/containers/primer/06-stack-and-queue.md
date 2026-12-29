---
title: "Stacks and Queues: Arrays with a Narrowed Interface"
description: "Part 6 of the data structures primer. We build stacks and queues by narrowing the interface of a dynamic array or linked list. A stack uses only the back of the array, so push and pop correspond to vector's push_back and pop_back. A plain vector prints 4, 3, 2, 1. A queue needs both ends, but std::vector lacks pop_front. Our std::queue<int, std::vector<int>> example fails to compile, and the error points straight to pop_front. The template parameter tables for stack and queue on cppreference show that both adapters default to std::deque."
chapter: 7
order: 6
tags:
  - host
  - cpp-modern
  - 容器
  - 基础
  - 入门
  - beginner
difficulty: beginner
platform: host
reading_time_minutes: 7
prerequisites:
  - "Dynamic Arrays: A Block of Memory That Moves House"
  - "Insertion and Deletion Only Rewire Pointers"
related:
  - "Ring Buffer: An Array That Wraps Around"
  - 'Container Adapters: How stack, queue, and priority_queue Are "Wrapped"'
cpp_standard: [11]
current_status:
  title: Polishing in progress
  detail: This is an early LLM-written draft, published to gather feedback
  variant: polishing
translation:
  source: documents/vol3-standard-library/containers/primer/06-stack-and-queue.md
  source_hash: 2e28dae5f6bf26f4602d44798f2c550c1711806bc40af1f833d651bd8f6d208f
  translated_at: '2026-12-29T06:41:34+00:00'
  engine: anthropic
  token_count: 2741
---

# Stacks and Queues: Arrays with a Narrowed Interface

The previous article wrapped up the four linked-list articles by finishing splice; by now we have the full account of the underlying materials. It ended with a new angle: narrow the interface on top of an array or a linked list. The two things you hear about all the time that come out of that narrowing are the stack and the queue. Wait a moment — do they count as new kinds of storage alongside arrays and linked lists? The judgment this article sets up is: no. A stack and a queue have no memory layout of their own; they still use a dynamic array or a linked list as their base and only cut the operations down to a few — a stack keeps a single opening for both entering and leaving, a queue keeps two. When the interface is narrow, a user can't get it wrong even if they try; that is the benefit narrowing buys.

Let's look at some code to see how this helps. We'll look at stacks and queues in turn, see which ends each uses, then check which underlying container the standard library picks for us.

## A Stack Is the Tail of an Array

The stack goes first. It allows entering and leaving only at one end, so the last one pushed is the first one out — in English, LIFO. This article does not bring `std::stack` on stage; we use a bare `std::vector<int>` directly as a stack: push with `push_back`, pop with `pop_back`, push in four numbers and pop them out one by one, and check the order.

```cpp
#include <iostream>
#include <vector>

int main() {
    std::vector<int> s;
    for (int x : {1, 2, 3, 4}) {
        s.push_back(x);
        std::cout << "push_back " << x << "  之后尾部是 " << s.back() << "\n";
    }
    std::cout << "逐个 pop_back：" << "\n";
    while (!s.empty()) {
        std::cout << "  出来 " << s.back() << "\n";
        s.pop_back();
    }
    return 0;
}
```

```terminal
$ g++ -std=c++23 -O2 exp1_lifo.cpp -o exp1
$ ./exp1
push_back 1  之后尾部是 1
push_back 2  之后尾部是 2
push_back 3  之后尾部是 3
push_back 4  之后尾部是 4
逐个 pop_back：
  出来 4
  出来 3
  出来 2
  出来 1
```

The values come out in exactly the order 4, 3, 2, 1. It's easy to see why: the top of the stack is the back of the array. We push with `push_back` and pop with `pop_back`, so both operations use the same end. We saw in [Dynamic Arrays: A Block of Memory That Moves House](01-dynamic-array.md) that appending takes amortized constant time. The `std::vector::pop_back` page on cppreference <RefLink :id="1" preview="cppreference, std::vector::pop_back" /> lists removal from the back as constant time. Neither operation has to shift the other elements, so pushing takes amortized constant time and popping takes constant time. The back of an array is a natural fit for a stack. If all you need is stack behavior, you can even skip `std::stack` and use a vector on its own.

![A stack: a column of cells with one opening, push and pop both use the top](./asset/06-stack-and-queue/stack-tail.drawio)

## A Queue Needs Both Ends, but an Array Is Fast at Only One

Shift to the queue and trouble appears at once. A queue needs openings at both ends: one end takes new elements, the other releases the oldest, first in first out — in English, FIFO. Let's place things according to the array's temperament: enqueue still lands at the tail, that half is fine, `push_back` is amortized constant. Dequeue, though, has to happen at the head; when a dynamic array removes one element from the head, every element behind it shifts left one cell to fill the hole, a genuine O(n). We measured that front insertion moves everything in [Insertion and Deletion Only Rewire Pointers](03-linked-list-insert-erase.md); front deletion is the same, and [Dynamic Arrays: A Block of Memory That Moves House](01-dynamic-array.md) explained how the elements behind a removal shift left to fill the hole.

![A queue: enqueue at the tail and dequeue from the head; when the head leaves one cell, everything shifts left](./asset/06-stack-and-queue/queue-shift.drawio)

Let's put the cost more precisely. When a queue is busy, dequeues and enqueues come at roughly the same rate, so every dequeue pays an O(n) moving fee, and the whole queue's throughput is dragged down by the head. The base is still a dynamic array; only the openings changed from one end to two, and the array's strength is left at half. If you use an array directly as a queue, the dequeue step is expensive — that judgment stands right here.

<StructureTrace kind="ends" />

## vector Cannot Be the Underlying Container of queue

A good argument isn't hard enough; let's let the compiler speak for itself. The standard library calls shells like `std::stack` and `std::queue` that wrap another container and expose only a few operations container adapters. An adapter lets you replace the base it wraps, which the standard library calls the underlying container. Let's deliberately specify `std::vector` for `std::queue`, push one number and dequeue once, and see whether the compiler lets it through.

```cpp
#include <queue>
#include <vector>

int main() {
    std::queue<int, std::vector<int>> q;
    q.push(1);
    q.pop();
    return 0;
}
```

Here's the compile command and the resulting error. The whole message is short:

```terminal
$ g++ -std=c++23 -O2 exp2_queue_vector.cpp -o exp2
In file included from /usr/include/c++/16/queue:72,
                 from exp2_queue_vector.cpp:1:
/usr/include/c++/16/bits/stl_queue.h: In instantiation of ‘void std::queue<_Tp, _Sequence>::pop() [with _Tp = int; _Sequence = std::vector<int>]’:
exp2_queue_vector.cpp:7:10:   required from here
    7 |     q.pop();
      |     ~~~~~^~
/usr/include/c++/16/bits/stl_queue.h:360:11: error: ‘class std::vector<int>’ has no member named ‘pop_front’
  360 |         c.pop_front();
      |         ~~^~~~~~~~~
```

The compiler stops at `pop_front`. Let's check cppreference. The `std::queue::pop` page <RefLink :id="2" preview="cppreference, std::queue::pop" /> says that `pop` is equivalent to calling `c.pop_front()` on the underlying container. But `pop_front` is missing from the list of `std::vector` members <RefLink :id="3" preview="cppreference, std::vector" />, so a vector can't provide that front-removal operation. A queue requires all four operations: `back()`, `front()`, `push_back()`, and `pop_front()`. The `std::queue` page on cppreference <RefLink :id="4" preview="cppreference, std::queue" /> lists them under the template parameter `Container`. A stack needs only `back()`, `push_back()`, and `pop_back()`, so `std::vector`, `std::deque`, and `std::list` can all serve as its underlying container.

## The Standard Library Builds Both Adapters on deque

So what's the default? On cppreference, the `std::stack` page <RefLink :id="5" preview="cppreference, std::stack" /> and the `std::queue` page <RefLink :id="4" preview="cppreference, std::queue" /> declare the same template parameter: `Container = std::deque<T>`. Unless you specify otherwise, the standard library chooses `std::deque`. Look back at the requirements in the previous section. A deque supports constant-time insertion and removal at both ends, so it covers the back for a stack and both the front and back for a queue. In two articles' time, [deque's Chunked Layout](08-deque-blocks.md) will show how deque divides its storage into chunks and why both ends are fast. For now we'll leave it at the choice of container. For a full list of member functions and examples of how to use the adapters, see [Container Adapters: stack, queue, and priority_queue](../09-container-adapters.md) in this volume.

## The Question Left for the Next Article

Here's what we saw. A stack uses the back of an array. Pushing takes amortized constant time, popping takes constant time, and a plain vector prints 4, 3, 2, 1. A queue needs both ends. Removing an element from the front of an array shifts everything else left, which takes O(n) time. Because `std::vector` has no `pop_front`, our example using it as the underlying container for a queue fails to compile. The standard library defaults to `std::deque` for both adapters.

One trouble is still unresolved. You can't avoid the queue shape — task queues and message buffers are both it — yet the base in your hands happens to be a plain array. Is there a way for it to dequeue without moving everything every time? There is: conceptually join the two ends of the array into a ring and let the pointers walk in circles. The next article, [Ring Buffer: An Array That Wraps Around](07-ring-buffer.md), lays out how the wrapping is written.

<ReferenceCard title="References">
  <ReferenceItem
    :id="1"
    author="cppreference.com"
    title="std::vector::pop_back"
    publisher="cppreference.com"
    chapter="Complexity: constant time"
    url="https://en.cppreference.com/w/cpp/container/vector/pop_back"
  />
  <ReferenceItem
    :id="2"
    author="cppreference.com"
    title="std::queue::pop"
    publisher="cppreference.com"
    chapter="pop is equivalent to calling c.pop_front()"
    url="https://en.cppreference.com/w/cpp/container/queue/pop"
  />
  <ReferenceItem
    :id="3"
    author="cppreference.com"
    title="std::vector"
    publisher="cppreference.com"
    chapter="The list of member functions does not include pop_front"
    url="https://en.cppreference.com/w/cpp/container/vector"
  />
  <ReferenceItem
    :id="4"
    author="cppreference.com"
    title="std::queue"
    publisher="cppreference.com"
    chapter="Template parameter Container = std::deque<T>. The underlying container must provide front(), back(), push_back(), and pop_front()"
    url="https://en.cppreference.com/w/cpp/container/queue"
  />
  <ReferenceItem
    :id="5"
    author="cppreference.com"
    title="std::stack"
    publisher="cppreference.com"
    chapter="Template parameter Container = std::deque<T>. The stack pushes and pops at the back of the underlying container"
    url="https://en.cppreference.com/w/cpp/container/stack"
  />
</ReferenceCard>
