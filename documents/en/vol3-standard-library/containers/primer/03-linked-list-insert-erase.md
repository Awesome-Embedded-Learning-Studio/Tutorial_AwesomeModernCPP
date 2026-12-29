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
  source_hash: ba6d482b9bae9ded310e8828d5cc880ee366ea448278acd49ba0fbf5b9b0cfe6
  translated_at: '2026-12-29T06:41:34+00:00'
  engine: anthropic
  token_count: 1914
---

# Insertion and Deletion Only Rewire Pointers

Last time we took away the dynamic array's contiguous slots and let data live in nodes scattered across the heap: `next` is the slip of paper that says where the next one lives, and `head` is the entrance you hold in your hand. The chain is built; now we come back to the moving problem the previous article left behind: insert an element at the front and vector has to shift all the old elements one slot to the right — the nearer the front, the more moves. On the linked-list side the answer is two lines of code, and we start with that.

For context, `std::list` is the standard library's doubly linked list <RefLink :id="1" preview="cppreference, std::list" />. We'll cover how to use it and how to choose between containers later in this volume, in [deque, list, and forward_list](../05-deque-list-forward-list.md). For now, we'll use a list we built ourselves to see exactly how insertion and deletion work, then time `std::list` at the end.

## Front insertion: change two slips, nobody moves

Insert a 99 at the front of the linked list: who has to move? We take out the chain we built last time and write a `push_front`:

```cpp
void push_front(Node*& head, int x) {
    Node* n = new Node{x, head};  // The new node's next points to the old head node
    head = n;                     // Point head at the new node
}
```

Two lines and it's done. The new node has its slip written the moment it moves in: it says the address of the old first house. Then the entrance `head` changes its answer and points at the new node. What about the old nodes? We ask each in turn and the answer is the same: don't know, don't care, not budging. Not a single address on the slips in their hands has changed. The diagram below draws the two steps: step one, the new slip points to the old head node; step two, `head` points at the new home. The green 10, 20, and 30 are never touched from start to finish.

![Front insertion of 99: the new node writes its slip to the old head node, then head points at the new home; no old node moves](./asset/03-linked-list-insert-erase/front-insert.drawio)

Deletion is the same thing done backwards. To take out a node in the middle of the chain, all we need is for the node before it to rewrite its slip, from pointing at it to pointing at the next one, and then `delete` it. The two neighbors hold hands again, the house in the middle is given up, and the rest go on as usual. Writing it out is just as short: `erase_after` takes the predecessor `prev` and removes the node after it; the opening checks for an empty chain:

```cpp
void erase_after(Node* prev) {
    if (prev == nullptr || prev->next == nullptr) {
        return;  // Empty list or prev is the last node: nothing to erase
    }
    Node* victim = prev->next;
    prev->next = victim->next;  // Link the predecessor to the successor
    delete victim;
}
```

Let's link three nodes holding 10, 20, and 30, remove 20, then pass in a null pointer to confirm the null check works. We've shown just the function above. The full program is in `code/examples/vol3/primer_03_erase_after.cpp`:

```terminal
$ g++ -std=c++23 -O2 primer_03_erase_after.cpp -o erase_after_demo
$ ./erase_after_demo
10
30
10
30
```

We've read off the four output lines: the first two are the traversal after removing 20, leaving only 10 and 30; the middle house has moved out, and the chain isn't broken. The last two are the traversal after passing in a null pointer; the same output comes back unchanged, and the null check stops the null pointer and the "nothing to delete" case at the door of the function.

<StructureTrace kind="front" />

## Try it yourself

Try the front insertion in the online compiler. The example links three nodes by hand, inserts 99 with `push_front`, walks the list to print the values, then frees each node in turn. Try adding an insertion in the middle to see how little you need to change besides the pointers:

<OnlineCompilerDemo
  title="Linking nodes by hand and inserting at the front"
  source-path="code/examples/vol3/primer_02_node_chain.cpp"
  description="Link three nodes by hand, insert 99 with push_front, walk the list to print the values, then free the nodes one by one. Try adding an insertion in the middle in the editor to see how it works just by rewiring pointers."
  allow-run
/>

## Timing front insertion: O(n) vs O(1)

How much time do those slips save us? Let's time `std::list` and `std::vector` over three runs, inserting 100,000 elements at the front of each container per run:

```text
run 1: front-insert 100000 elems | vector =   317366 us | list =   2783 us
run 2: front-insert 100000 elems | vector =   316133 us | list =   2785 us
run 3: front-insert 100000 elems | vector =   317236 us | list =   2546 us
```

All three runs tell the same story: vector takes roughly a hundred times as long as list. We saw why in the previous article. Each time we insert at the front of a vector, we shift every existing element. The more elements we have, the more we move. Each insertion takes O(n) time, and 100,000 of them add up to about 5 billion element moves. In a list, each front insertion allocates one node and updates two slips. That's a constant amount of work regardless of how many nodes are already in the list: O(1) <RefLink :id="1" preview="cppreference, std::list" />.

## What O(1) applies to

We need to be precise about what takes O(1) time. The claim “insertion and deletion in a linked list take O(1) time” leaves something out: it applies to insertion and deletion at a **known position**. Why is front insertion fast? Because we already have `head`. The same goes for deletion: `erase_after` above does so little work because we already have the predecessor pointing to the node we want to erase.

A linked list has no subscript; any position in the middle has to be walked to from the first node, one after another. Walking i steps takes i steps, and that journey itself is O(n). So in the linked-list world a position costs O(n) to buy: once bought, insertion and deletion at it really do cost a constant number of actions, but not one bit of the cost of buying the position is saved. From now on, when you read any claim that "linked-list insertion and deletion is faster than arrays", we suggest you add one question: is the position ready-made, or was it walked to?

⚠️ Putting the linked list's O(1) insertion and deletion next to vector's O(1) subscript access compares two different things. The former is about insertion and deletion once you are standing at the position; the latter is about not having to walk to the position at all. We need to separate them before comparing.

## Where this article stops

This article compared front insertion — each structure's expensive operation against the other's cheap operation: vector's front insertion moves everyone, list's front insertion only writes two slips. So it cannot settle the overall contest; list still has three costs of its own left out of the count: no subscript, the cache penalty, and the extra pointer each node carries. We work through them one by one in the next article, [Three Costs: No Subscript, Cache, Pointer Overhead](04-linked-list-three-costs.md).

If you missed the earlier articles, [Dynamic Arrays: A Block of Memory That Moves House](01-dynamic-array.md) explains why contiguous storage forces us to move elements in the comparison above, and [Nodes and Pointers: Tear Out Contiguity](02-node-and-pointer.md) introduces the nodes and slips of paper.

<ReferenceCard title="References">
  <ReferenceItem
    :id="1"
    author="cppreference.com"
    title="std::list"
    publisher="cppreference.com"
    chapter="Complexity guarantees and the semantics of push_front and erase"
    url="https://en.cppreference.com/w/cpp/container/list"
  />
</ReferenceCard>
