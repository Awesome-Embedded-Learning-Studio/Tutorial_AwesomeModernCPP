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
  source_hash: 7f5eb857a79b1f8e95f42d7d7916a0fffba708b1f07b0007580da23a7a1ed85d
  translated_at: '2026-12-18T08:40:00+00:00'
  engine: deepseek-flash
  token_count: 2636
---

# Nodes and Pointers: Tear Out Contiguity

Last time we left the dynamic array with a nuisance: insert a 99 at the front, and all 8 old elements behind it shift right by one slot — the closer to the front you insert, the more people move.

Back then we traced the root cause to contiguous storage: the slots must line up in a row for `a[i]` to have an address formula to compute, and for the cache to have locality to exploit. But that very lining up is also what saddles it with moving duty: slot 0 has to make room for the newcomer, and everyone behind is in the way. The more insertions you make, the more often the movers run, and all the performance goes to reshuffling seats.

Let's just change our approach and take contiguity out: data no longer crowds onto one street; everyone lives in their own house, and inside each house is a slip of paper that says where the next house is. What the data looks like, how you find the next one, where you enter, and where you stop — those are the questions this article answers. The parts are just a few: a node, `next`, `head`, `nullptr`. Let's stand each one up in turn.

## Breaking the Slots into Nodes and Stringing Them with Pointers

The linked list's building block is called a **node**: a piece of data, plus a pointer pointing forward, living on the heap. That should look familiar — living on the heap carries over from the previous article, since dynamic array elements also live on the heap. The difference is that linked list nodes don't have to sit next to each other; each house has its own address.

We can think of `next` as a slip of paper that says "where the next house is". That slip-of-paper image will run from this article through the next several.

```cpp
struct Node {
    int   val;    // 存的数据
    Node* next;   // 指向下一个节点；链尾这里存 nullptr
};
```

`val` is the person living in this house; `next` is the slip of paper, of type `Node*`. The type carries a star, which means the slip records only the address of the next house — the house next door has not moved in. That's why we call it a slip of paper and not the house next door.

Now that we have the definition, let's string three nodes together by hand to get a feel for it:

```cpp
Node* head = nullptr;             // 入口指针：空链

Node* c = new Node{30, nullptr};  // 链尾：next 存 nullptr
Node* b = new Node{20, c};        // 中间节点：next 指向 c
Node* a = new Node{10, b};        // 头节点：next 指向 b
head = a;                         // 入口指向头节点
```

`new` builds a new house on the heap each time and hands the address back to us. We string from the tail backward: `c` is the first one built, and at that point it has no previous house, so its slip has to hold `nullptr`. When `b` is built, `c`'s address goes onto `b`'s slip; when `a` is built, `b`'s address goes onto `a`'s slip; finally we point the entrance `head` at `a`, and the chain is strung. "Previous" here means previous in the chain, not the order in which the houses were built.

Stringing from front to back works too; it's just that each time we build a new node, we have to go back and write its address onto the previous house's `next`.

Walk the finished chain against the picture: `head` is in our hand, pointing at the head node holding 10; 10's slip points at 20; 20's slip points at 30; 30 is the last house, and its slip reads "no more".

The houses themselves live scattered on the heap. We can't see whether they're adjacent; all we can see is the entrance `head` and the slips along the way.

![The head pointer points to the first node; each node carries val and next, and the last node's next holds nullptr](./asset/02-node-and-pointer/node-chain.drawio)

There's one more restriction hidden in the picture that we need to remember: apart from `head`, nobody else knows where the first house is. `a`, `b`, and `c` are names we left in the example code; outside this code no one knows them. Once the chain is handed over, the only paths left are `head` plus slips. This point will help us later when we talk about insertion and deletion.

## Following the Slips: No Formula, Only a Road

After stringing it, let's compare with the previous article. `head` plays the role of `IntVec::data`: both are entrance handles we hold in our hand.

The difference is that the slots `data` points to are one whole contiguous block of memory, with 8 elements living shoulder to shoulder. The head node `head` points at has no geographic relationship whatsoever with its next house: the three nodes come from three independent `new`s, and they live wherever the allocator puts them. We didn't pick the addresses, and we can't; how far apart the three blocks of memory from the three `new`s are is entirely up to the allocator. Run the program again and the distribution may be different.

Where they live is not our choice, so finding someone has no shortcut either. To reach the 30 in the third node, there's no formula to compute; we have one road: walk from `head` to the first house, read the slip, walk to the second house, read the slip again, and only at the third house do we get the 30.

Last article's one-step arithmetic for `a[i]` becomes legwork here; the cost we pay changes from one address addition to reading slips house by house.

Subscript access on a dynamic array is one-step arithmetic — base address plus offset times slot width — regardless of which slot it is; slot 0 and slot 900,000 are equally fast. The linked list has no equivalent luck: walking two steps and walking 900,000 steps are genuinely two different things.

The farther back the person you're looking for, the more steps we walk. With 3 nodes you can't feel the pain; with 300,000, finding the last one takes 300,000 steps, not one of which can be saved. How painful asking the way is will be made clear with timing data in [Three Costs: No Subscript, Cache, Pointer Overhead](04-linked-list-three-costs.md), two articles later.

With no formula, following the chain is the only way a linked list knows how to walk. We start at `head`, read slips house by house, visit house by house, and stop at `nullptr` — traversal done. The last house's slip reads "no more"; that is the end of the entire chain. Want to skip someone or go back to the previous house? The slip can't help; it only writes down the next house, never the previous one.

Last article's `IntVec` had a `size` to count elements for us; the linked list doesn't count — walk to `nullptr` and you know you've reached the end.

The entrance uses the same trick. `head` holding `nullptr` means the whole chain has nobody at all; that's how an empty chain is represented. In the linked-list code we write from now on, testing empty and testing end-of-chain both use the same marker on the same slip.

The expense of asking the way is something we only need to keep in mind for now; [Three Costs: No Subscript, Cache, Pointer Overhead](04-linked-list-three-costs.md) will come back and account for it clearly. For now let's not rush to a verdict; insertion and deletion are the next article's job.

Think back to the world of vector: traversal, access, and finding a position all use the same formula. Here in the linked list, they've all been swapped for a road of slips.

If a slip is written badly, the chain breaks. We should look at the two ways it breaks separately, because the consequences differ.

Lose one slip and the whole stretch behind it becomes an orphan that can never be found — that's where memory leaks come from. The house is still standing fine on the heap; it's just that nobody can point out the route to it. A block of memory goes unclaimed from then on.

Write a slip wrong and the pointer walks into a house it shouldn't visit — that is undefined behavior. The trouble a dangling pointer caused in the previous article exists here too, under a new coat. So for every slip we must remember who writes it and to whom; most of the craft of writing linked-list code goes into managing the slips.

The nodes are strung together, and the trouble has piled up as well: finding an element means asking the way house by house. Then what about inserting a newcomer at the front? Whose slip has to change, whose house gets disturbed? The next article goes and does that job — see [Insertion and Deletion Only Rewire Pointers](03-linked-list-insert-erase.md).

## Reference Resources

- [cppreference: std::list](https://en.cppreference.com/w/cpp/container/list): the standard library's doubly linked list; the chain we hand-strung here is its simplified version
- [cppreference: std::forward_list](https://en.cppreference.com/w/cpp/container/forward_list): the standard library's singly linked list, carrying only the one `next` slip
- Previous in this series, [Dynamic Arrays: A Block of Memory That Moves House](01-dynamic-array.md): contiguous storage and its moving cost
- Next in this series, [Insertion and Deletion Only Rewire Pointers](03-linked-list-insert-erase.md): who exactly has to move to insert someone at the front
