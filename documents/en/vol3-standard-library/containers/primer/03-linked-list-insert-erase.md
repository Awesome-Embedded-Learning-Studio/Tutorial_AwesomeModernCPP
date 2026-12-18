---
title: "Insertion and Deletion Only Rewire Pointers"
description: "Part 3 of the data structures primer. The previous part built the nodes and the slips; this part answers who has to move on insertion and deletion: front insertion changes only two slips and moves no old node, and a real timed run of 100,000 front insertions puts vector and list about a hundred times apart. It also states one limit: O(1) refers to insertion and deletion once you are already standing at that position; a linked list has no subscript, so walking there itself costs O(n)."
chapter: 7
order: 3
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
  - "Nodes and Pointers: Tear Out Contiguity"
related:
  - "Three Costs: No Subscript, Cache, Pointer Overhead"
  - "deque, list, and forward_list: Three Alternatives to vector"
cpp_standard: [11]
current_status:
  title: Polishing in progress
  detail: This is an early LLM-written draft, published to gather feedback
  variant: polishing
translation:
  source: documents/vol3-standard-library/containers/primer/03-linked-list-insert-erase.md
  source_hash: 4751e6bf7ec206e12f6365daf83d4b99f55a5afb2cc9b6b6e1a0928ff07e9f31
  translated_at: '2026-12-18T08:40:00+00:00'
  engine: deepseek-flash
  token_count: 2301
---

# Insertion and Deletion Only Rewire Pointers

Last time we took away the dynamic array's contiguous slots and let data live in nodes scattered across the heap: `next` is the slip of paper that says where the next one lives, and `head` is the entrance you hold in your hand. The chain is built; now we come back to the moving problem the previous article left behind: insert an element at the front and vector has to shift all the old elements one slot to the right — the nearer the front, the more moves. On the linked-list side the answer is two lines of code, and we start with that.

A bit of backstory: `std::list` is the doubly linked list the standard library provides. The formal usage and the trade-offs between containers we postpone, expanding on them in this volume's [deque, list, and forward_list](../05-deque-list-forward-list.md). This article uses a hand-built linked list to see the actions of insertion and deletion clearly, then runs a real timing round with `std::list` at the end.

## Front insertion: change two slips, nobody moves

Insert a 99 at the front of the linked list: who has to move? We take out the chain we built last time and write a `push_front`:

```cpp
void push_front(Node*& head, int x) {
    Node* n = new Node{x, head};  // 新节点的 next 指向原来的头节点
    head = n;                     // head 改指新节点
}
```

Two lines and it's done. The new node has its slip written the moment it moves in: it says the address of the old first house. Then the entrance `head` changes its answer and points at the new node. What about the old nodes? We ask each in turn and the answer is the same: don't know, don't care, not budging. Not a single address on the slips in their hands has changed. The diagram below draws the two steps: step one, the new slip points to the old head node; step two, `head` points at the new home. The green 10, 20, and 30 are never touched from start to finish.

![Front insertion of 99: the new node writes its slip to the old head node, then head points at the new home; no old node moves](./asset/03-linked-list-insert-erase/front-insert.drawio)

Deletion is the same thing done backwards. To take out a node in the middle of the chain, all we need is for the node before it to rewrite its slip, from pointing at it to pointing at the next one, and then `delete` it. The two neighbors hold hands again, the house in the middle is given up, and the rest go on as usual. Writing it out is just as short: `erase_after` takes the predecessor `prev` and removes the node after it; the opening checks for an empty chain:

```cpp
void erase_after(Node* prev) {
    if (prev == nullptr || prev->next == nullptr) {
        return;  // 空链，或者 prev 已经是最后一个节点，没有可删的
    }
    Node* victim = prev->next;
    prev->next = victim->next;  // 前一家把纸条改写给下一家
    delete victim;
}
```

We actually ran it locally: string three nodes 10, 20, 30 together, remove 20, then pass in a null pointer to confirm the null check works (g++ 16.2.1, `-std=c++23`). The full program is at `code/examples/vol3/primer_03_erase_after.cpp`; above we list only the function bodies:

```terminal
$ g++ -std=c++23 -O2 primer_03_erase_after.cpp -o erase_after_demo
$ ./erase_after_demo
10
30
10
30
```

We've read off the four output lines: the first two are the traversal after removing 20, leaving only 10 and 30; the middle house has moved out, and the chain isn't broken. The last two are the traversal after passing in a null pointer; the same output comes back unchanged, and the null check stops the null pointer and the "nothing to delete" case at the door of the function.

## Try it yourself

You can run the front-insertion motion yourself. We've put it in the online compiler, with the steps of hand-stringing three nodes, `push_front` inserting a 99, traversing and printing, and freeing them one by one. You can also add code for middle insertion in the editor yourself and feel the insertion that only rewires pointers:

<OnlineCompilerDemo
  title="Hand-stringing a chain and front insertion"
  source-path="code/examples/vol3/primer_02_node_chain.cpp"
  description="Three nodes strung together by hand, push_front inserting a 99, traversal and printing, then freeing them one by one. You can also add code for middle insertion in the editor yourself and feel the insertion that only rewires pointers."
  allow-run
/>

## Timing front insertion: O(n) vs O(1)

How big is the gap the slips buy? We run `std::list` against `std::vector`, each inserting 100,000 elements at the front over three timed runs (real runs on MSVC x64 `/O2`):

```text
run 1: front-insert 100000 elems | vector =   317366 us | list =   2783 us
run 2: front-insert 100000 elems | vector =   316133 us | list =   2785 us
run 3: front-insert 100000 elems | vector =   317236 us | list =   2546 us
```

Looking at the three runs, the trend is steady: vector is about a hundred times list. The gap has a source, and we already took it apart in the previous article. vector moves every element present at the time on each front insertion; the more there are, the more each one moves, so a single insertion is O(n), and 100,000 of them total about 5 billion element moves. list allocates a node and rewires two slips per front insertion, a constant number of actions, unrelated to how many are already on the chain. That is O(1).

## What is the subject of O(1)?

But we need to say this more precisely. "Linked-list insertion and deletion is O(1)" omits the subject; the full statement is: insertion and deletion at a **known position** are O(1). Why is front insertion fast enough? Because `head` is in our hands; the position is ready-made. Deletion works the same way: in the `erase_after` snippet above, the deletion is so light because we hold the predecessor that points to it.

A linked list has no subscript; any position in the middle has to be walked to from the first node, one after another. Walking i steps takes i steps, and that journey itself is O(n). So in the linked-list world a position costs O(n) to buy: once bought, insertion and deletion at it really do cost a constant number of actions, but not one bit of the cost of buying the position is saved. From now on, when you read any claim that "linked-list insertion and deletion is faster than arrays", we suggest you add one question: is the position ready-made, or was it walked to?

⚠️ Putting the linked list's O(1) insertion and deletion next to vector's O(1) subscript access compares two different things. The former is about insertion and deletion once you are standing at the position; the latter is about not having to walk to the position at all. We need to separate them before comparing.

## Where this article stops

This article compared front insertion — each structure's expensive operation against the other's cheap operation: vector's front insertion moves everyone, list's front insertion only writes two slips. So it cannot settle the overall contest; list still has three costs of its own left out of the count: no subscript, the cache penalty, and the extra pointer each node carries. We work through them one by one in the next article, [Three Costs: No Subscript, Cache, Pointer Overhead](04-linked-list-three-costs.md).

## Further Resources

- [cppreference: std::list](https://en.cppreference.com/w/cpp/container/list): complexity guarantees and the semantics of `push_front` and `erase`
- This volume's [Dynamic Arrays: A Block of Memory That Moves House](01-dynamic-array.md): the moving obligation of contiguous storage, this article's control group
- This volume's [Nodes and Pointers: Tear Out Contiguity](02-node-and-pointer.md): where nodes, the `next` slip, and the `head` entrance come from
- This volume's [Three Costs: No Subscript, Cache, Pointer Overhead](04-linked-list-three-costs.md): the next article
