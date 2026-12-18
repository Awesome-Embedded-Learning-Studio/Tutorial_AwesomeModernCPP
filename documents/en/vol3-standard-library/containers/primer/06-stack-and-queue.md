---
title: "Stacks and Queues: Arrays with a Narrowed Interface"
description: "Part 6 of the data structures primer. A stack and a queue are dynamic arrays or linked lists with their interfaces narrowed: the stack treats the tail of the array as its only opening, so push and pop correspond to vector's push_back and pop_back, and a bare vector really prints 4, 3, 2, 1. A queue needs two openings, but std::vector has no pop_front; std::queue<int, std::vector<int>> fails to compile under local g++ 16.2.1 with an error pointing straight at pop_front. Both standard library adapters default to std::deque, sourced from cppreference's stack and queue template parameter tables."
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
  source_hash: 676fb157fe567856792b2ac6acf13679c165e86e475500be17d4e211b686f649
  translated_at: '2026-12-18T08:40:00+00:00'
  engine: deepseek-flash
  token_count: 2737
---

# Stacks and Queues: Arrays with a Narrowed Interface

The previous article wrapped up the four linked-list articles by finishing splice; by now we have the full account of the underlying materials. It ended with a new angle: narrow the interface on top of an array or a linked list. The two things you hear about all the time that come out of that narrowing are the stack and the queue. Wait a moment — do they count as new kinds of storage alongside arrays and linked lists? The judgment this article sets up is: no. A stack and a queue have no memory layout of their own; they still use a dynamic array or a linked list as their base and only cut the operations down to a few — a stack keeps a single opening for both entering and leaving, a queue keeps two. When the interface is narrow, a user can't get it wrong even if they try; that is the benefit narrowing buys.

Where the benefit shows up specifically needs code to see. Let's look at stacks and queues separately, see where their openings sit, then see what base the standard library picks for you. Both experiments were really run locally with g++ 16.2.1 and `-std=c++23 -O2`.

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

The output order is exactly 4, 3, 2, 1. Two seconds of looking and it's clear: the stack's opening and the array's tail are the same position. Treat `push_back` as push and `pop_back` as pop; both actions happen at the tail, so the two ends are twisted into one. In [Dynamic Arrays: A Block of Memory That Moves House](01-dynamic-array.md) we counted that appending at the tail is amortized constant, and cppreference's `std::vector::pop_back` page marks tail deletion as constant: neither direction disturbs other elements, so push is amortized constant and pop is constant. A stack is born on the tail of an array; if all you use is stack semantics, you don't even need to write `std::stack` — one vector is enough.

![A stack: a column of cells with one opening, push and pop both use the top](./asset/06-stack-and-queue/stack-tail.drawio)

## A Queue Needs Two Openings; the Array Only Serves One End

Shift to the queue and trouble appears at once. A queue needs openings at both ends: one end takes new elements, the other releases the oldest, first in first out — in English, FIFO. Let's place things according to the array's temperament: enqueue still lands at the tail, that half is fine, `push_back` is amortized constant. Dequeue, though, has to happen at the head; when a dynamic array removes one element from the head, every element behind it shifts left one cell to fill the hole, a genuine O(n). We measured that front insertion moves everything in [Insertion and Deletion Only Rewire Pointers](03-linked-list-insert-erase.md); front deletion is the same, and [Dynamic Arrays: A Block of Memory That Moves House](01-dynamic-array.md) explained how the elements behind a removal shift left to fill the hole.

![A queue: enqueue at the tail and dequeue from the head; when the head leaves one cell, everything shifts left](./asset/06-stack-and-queue/queue-shift.drawio)

Let's put the cost more precisely. When a queue is busy, dequeues and enqueues come at roughly the same rate, so every dequeue pays an O(n) moving fee, and the whole queue's throughput is dragged down by the head. The base is still a dynamic array; only the openings changed from one end to two, and the array's strength is left at half. If you use an array directly as a queue, the dequeue step is expensive — that judgment stands right here.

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

The compile command and the real error follow; the full error is short, and not one word was cut.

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

The error stops at `pop_front`. Let's check cppreference: the `std::queue::pop` page states that `pop` is equivalent to calling the underlying container's `c.pop_front()`, and `std::vector`'s member list has no `pop_front` from beginning to end — it cannot provide front deletion at all. So a queue's hard requirements on its underlying container are the four, `back()`, `front()`, `push_back()`, and `pop_front()`, none of which may be missing; cppreference's `std::queue` page lists them under the template parameter `Container`. Now look at the stack's requirements, a notch looser: only `back()`, `push_back()`, and `pop_back()`, so `std::vector`, `std::deque`, and `std::list` all qualify as a stack's base.

## The Standard Library Builds Both Adapters on deque

So what is the default? The template parameter declarations on cppreference's `std::stack` and `std::queue` pages look identical: `Container = std::deque<T>`. If you don't specify, the standard library picks `std::deque` for you. Back to the requirement list from the previous section: deque inserts and deletes at both ends in constant time, and the stack's tail plus the queue's head and tail are all covered by it alone. Why deque is fast at both ends and how it divides into chunks inside is left for the article two places later, [deque's Chunked Layout](08-deque-blocks.md); here we look only at the choice itself. The adapters' member function lists and usage details are all collected in this volume's [Container Adapters: How stack, queue, and priority_queue Are "Wrapped"](../09-container-adapters.md); we won't spread them out again here.

## The Question Left for the Next Article

Let's gather this article's evidence. A stack sits at the tail of an array; push is amortized constant, pop is constant, and a bare vector really prints 4, 3, 2, 1. A queue needs two openings; an array's head dequeue shifts everything left and is O(n); `std::vector` has no `pop_front`, so using it as a queue's base fails to compile under g++ 16.2.1. The standard library's default answer for both is `std::deque`.

One trouble is still unresolved. You can't avoid the queue shape — task queues and message buffers are both it — yet the base in your hands happens to be a plain array. Is there a way for it to dequeue without moving everything every time? There is: conceptually join the two ends of the array into a ring and let the pointers walk in circles. The next article, [Ring Buffer: An Array That Wraps Around](07-ring-buffer.md), lays out how the wrapping is written.

## Reference resources

- [cppreference: std::stack](https://en.cppreference.com/w/cpp/container/stack): template parameter `Container = std::deque<T>`; the stack pushes and pops at the back of the underlying container
- [cppreference: std::stack::pop](https://en.cppreference.com/w/cpp/container/stack/pop): `pop` is equivalent to calling `c.pop_back()`
- [cppreference: std::queue](https://en.cppreference.com/w/cpp/container/queue): template parameter `Container = std::deque<T>`; the underlying container must provide `front()`, `back()`, `push_back()`, `pop_front()`
- [cppreference: std::queue::pop](https://en.cppreference.com/w/cpp/container/queue/pop): `pop` is equivalent to calling `c.pop_front()`
- [cppreference: std::vector](https://en.cppreference.com/w/cpp/container/vector): the member function list has no `pop_front`
- [cppreference: std::vector::pop_back](https://en.cppreference.com/w/cpp/container/vector/pop_back): complexity Constant
- This volume, [Ring Buffer: An Array That Wraps Around](07-ring-buffer.md): the next article, using a wrapping array to do away with the dequeue moving cost
