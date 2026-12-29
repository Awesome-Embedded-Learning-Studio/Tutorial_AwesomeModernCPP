---
title: "Nodes and Pointers: Tear Out Contiguity"
description: "Part 2 of the data structures primer. Last time, inserting a 99 at the front of a dynamic array shifted all 8 older elements right by one slot; the root cause was contiguous storage. This article removes contiguity: data goes into nodes, and next pointers string them into a chain. We hand-string three nodes and compare the head pointer with the previous article's data handle. Nodes are scattered across the heap, with no address formula; to reach any one of them you can only follow next, and the chain ends at nullptr. Lose one slip and it leaks; write one wrong and it is undefined behavior. By the end you hold the parts of a linked list; why insertion and deletion are cheap is left for the next article."
chapter: 7
order: 2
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
related:
  - "Insertion and Deletion Only Rewire Pointers"
  - "Deep Dive into vector: Three Pointers, Reallocation, and Iterator Invalidation"
cpp_standard: [11]
current_status:
  title: Polishing in progress
  detail: This is an early LLM-written draft, published to gather feedback
  variant: polishing
translation:
  source: documents/vol3-standard-library/containers/primer/02-node-and-pointer.md
  source_hash: 28b1655bd3ead99ae6a30bc974e726fa13924c0bb69ebe5321c5c6632b022c2b
  translated_at: '2026-12-29T06:41:34+00:00'
  engine: anthropic
  token_count: 1682
---

# Nodes and Pointers: Tear Out Contiguity

On we go! Last time we looked at one of the simplest data structures we could possibly start with, the dynamic array, and saw what it can do. Remember the downside? If we're constantly inserting and removing elements, we spend a lot of time shifting them around. No matter what clever tricks we use, we still have to move all the elements before or after the one in question. That's `O(n)` work!

Back then we traced the root cause to contiguous storage: the slots must line up in a row for `a[i]` to have an address formula to compute, and for the cache to have locality to exploit. But that very lining up is also what saddles it with moving duty: slot 0 has to make room for the newcomer, and everyone behind is in the way. The more insertions you make, the more often the movers run, and all the performance goes to reshuffling seats.

Let's just change our approach and take contiguity out: data no longer crowds onto one street; everyone lives in their own house, and inside each house is a slip of paper that says where the next house is. What the data looks like, how you find the next one, where you enter, and where you stop — those are the questions this article answers. The parts are just a few: a node, `next`, `head`, `nullptr`. Let's stand each one up in turn.

## Breaking the Slots into Nodes and Stringing Them with Pointers

A linked list was the first data structure I ever built from scratch. I was thrilled! It was also my first step beyond the built-in data types.

The linked list's building block is called a **node**: a piece of data, plus a pointer pointing forward, living on the heap. That should look familiar — living on the heap carries over from the previous article, since dynamic array elements also live on the heap. The difference is that linked list nodes don't have to sit next to each other; each house has its own address.

Think of `next` as a slip of paper with the address of the next house on it:

```cpp
struct Node {
    int   val;    // The stored value
    Node* next;   // Points to the next node, or holds nullptr at the tail
};
```

`val` is the person living in this house; `next` is the slip of paper, of type `Node*`. The type carries a star, which means the slip records only the address of the next house — the house next door has not moved in. That's why we call it a slip of paper and not the house next door.

Now that we have the definition, let's string three nodes together by hand to get a feel for it:

```cpp
Node* head = nullptr;             // Entry point: an empty list

Node* c = new Node{30, nullptr};  // Tail: next holds nullptr
Node* b = new Node{20, c};        // Middle node: next points to c
Node* a = new Node{10, b};        // First node: next points to b
head = a;                         // Point the entry pointer at the first node
```

`new` builds a new house on the heap each time and hands the address back to us. We string from the tail backward: `c` is the first one built, and at that point it has no previous house, so its slip has to hold `nullptr`. When `b` is built, `c`'s address goes onto `b`'s slip; when `a` is built, `b`'s address goes onto `a`'s slip; finally we point the entrance `head` at `a`, and the chain is strung. "Previous" here means previous in the chain, not the order in which the houses were built.

Stringing from front to back works too; it's just that each time we build a new node, we have to go back and write its address onto the previous house's `next`.

Walk the finished chain against the picture: `head` is in our hand, pointing at the head node holding 10; 10's slip points at 20; 20's slip points at 30; 30 is the last house, and its slip reads "no more".

The houses themselves live scattered on the heap. We can't see whether they're adjacent; all we can see is the entrance `head` and the slips along the way.

![The head pointer points to the first node; each node carries val and next, and the last node's next holds nullptr](./asset/02-node-and-pointer/node-chain.drawio)

There's one more restriction hidden in the picture that we need to remember: apart from `head`, nobody else knows where the first house is. `a`, `b`, and `c` are names we left in the example code; outside this code no one knows them. Once the chain is handed over, the only paths left are `head` plus slips. This point will help us later when we talk about insertion and deletion.

<StructureTrace kind="next" />

## Following the Slips: No Formula, Only a Road

After stringing it, let's compare with the previous article. `head` plays the role of `IntVec::data`: both are entrance handles we hold in our hand.

The difference is that the slots `data` points to are one whole contiguous block of memory, with 8 elements living shoulder to shoulder. The head node `head` points at has no geographic relationship whatsoever with its next house: the three nodes come from three independent `new`s, and they live wherever the allocator puts them. We didn't pick the addresses, and we can't; how far apart the three blocks of memory from the three `new`s are is entirely up to the allocator. Run the program again and the distribution may be different.

We don't get to pick the addresses, so there's no shortcut to finding a node. No formula will take us straight to the 30 in the third node. **There's only one route: follow `head` to the first house, read the slip, walk to the second house, read its slip, and only then do we reach the third house and find 30.**

> Feels a bit silly, doesn't it? This is where a dynamic array's contiguous layout pays off. Last time, `a[i]` took one calculation, perhaps just a single CPU instruction using an address offset. Here we've traded that one addition for a lot of legwork, reading slips house by house. The farther down the list someone lives, the more steps we have to take. We barely notice with 3 nodes, but with 300,000 nodes it takes 300,000 steps to reach the last one. We can't skip a single step.

With no formula, following the chain is the only way a linked list knows how to walk. We start at `head`, read slips house by house, visit house by house, and stop at `nullptr` — traversal done. The last house's slip reads "no more"; that is the end of the entire chain. Want to skip someone or go back to the previous house? The slip can't help; it only writes down the next house, never the previous one.

That one-way link raises an important question about linked lists. We'll take a closer look in the next article.
