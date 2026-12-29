---
title: "Binary Search Trees: Why Order Has to Live on a Tree"
description: "Part 12 of the data structures primer. Hash tables offer fast lookup but don't keep keys in order. A binary search tree builds order into the structure itself: smaller keys go on the left, larger ones on the right, so an in-order traversal visits keys in ascending order. We insert 50, 30, 70, 20, 40, 60, 80 into a minimal hand-written tree. Traversal gives us 20 through 80, and finding 60 takes 3 comparisons. Inserting 1 through 1000 in order produces a chain of height 1000 and takes 500500 comparisons. After shuffling (mt19937, seed 42), the height is 22 and the comparison count drops to 12099, a factor of about 41. Even after shuffled insertions, std::map iterates in ascending order. Lookup is logarithmic, and the underlying type in libstdc++ is called _Rb_tree."
chapter: 7
order: 12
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
  - "Load Factor and Rehash"
  - "Nodes and Pointers: Tear Out Contiguity"
related:
  - "Rotation: Straightening a Leaning Tree"
  - "Deep Dive into map and set: Red-Black Trees, Heterogeneous Lookup, and Node Handles"
cpp_standard: [11]
current_status:
  title: Polishing in progress
  detail: This is an early LLM-written draft, published to gather feedback
  variant: polishing
translation:
  source: documents/vol3-standard-library/containers/primer/12-binary-search-tree.md
  source_hash: 40634f622138d66b2c6e8f3f894580e98fc54bb2462e1e74e8717073ce127cb2
  translated_at: '2026-12-29T06:41:17+00:00'
  engine: anthropic
  token_count: 2346
---

# Binary Search Trees: Why Order Has to Live on a Tree

The end of the previous article left us with a lingering annoyance: hash tables get lookup down to average constant time, but they run the key through a hash function and call it done — the index that comes out has nothing to do with the key's magnitude. If you want to traverse from smallest to largest, std::unordered_map can't help; you have to copy the elements out one by one and sort them once to get an ascending sequence.

So here's the question: lookups should be fast, and order should follow the key — can we have both at the same time? Sorting can't be patched in after the fact; the order has to grow on the structure itself when the key is inserted. A binary search tree does exactly that: it hands each node two slips of paper, one leading to keys smaller than it and one to keys larger than it. This article stands the tree's constraint up, runs three experiments to see where it is fast and when it gets slow, and ends by looking at how the standard library's std::map catches this problem.

## Smaller Left, Larger Right: One Constraint Stands Up a Tree

Let's lay out the tree's parts: a piece of data plus pointers, living on the heap.

```cpp
struct Node {
    int   key;
    Node* left  = nullptr;
    Node* right = nullptr;
};
```

The whole tree rests on one constraint: at any node, every key in its left subtree is smaller than it, and every key in its right subtree is larger than it. Let's compare it with the linked-list node from [Nodes and Pointers: Tear Out Contiguity](02-node-and-pointer.md): the parts are the same family, only `next`'s one slip of paper becomes two, one leading to the smaller keys and one to the larger ones.

Inserting a new key follows naturally: start at the root; if the key is smaller than the node, go left; if larger, go right; walk to an empty spot and hang the new node there. Our hand-written insert looks like this:

```cpp
Node* cur = root_;
Node* parent = nullptr;
bool  left = false;
while (cur != nullptr) {
    ++cmp;                      // Count one comparison per level
    parent = cur;
    if (key < cur->key) { cur = cur->left;  left = true;  }
    else                { cur = cur->right; left = false; }
}
++cmp;  // Choosing the empty slot for the new node also counts as a comparison
```

Once that constraint holds, we can read the keys in order just by traversing the tree. An in-order traversal visits the left subtree, then the root, then the right subtree, applying the same rule recursively. Every key on the left is smaller than the root's key and every key on the right is larger, so one pass gives us the keys in ascending order. Let's check with seven nodes (the full program at `code/examples/vol3/primer_12_bst.cpp` includes all three experiments):

```terminal
$ g++ -std=c++23 -O2 code/examples/vol3/primer_12_bst.cpp -o /tmp/primer_12_bst
$ /tmp/primer_12_bst
== 实验一：左小右大与中序 ==
插入顺序: 50 30 70 20 40 60 80
中序遍历: 20 30 40 50 60 70 80
比 50，60 大，走右边
比 70，60 小，走左边
找到 60，共比 3 次

== 实验二：插入顺序决定形状 ==
按顺序插入 1..1000: 高度=1000 插入总比较=500500 最后一个key比较=1000
洗乱后插入(种子42):  高度=22 插入总比较=12099 最后一个key比较=14

== 实验三：std::map 的顺序与插入顺序无关 ==
洗乱插入 1000 个 key 后遍历
前十个: 1 2 3 4 5 6 7 8 9 10
后十个: 991 992 993 994 995 996 997 998 999 1000
```

We plant the tree in insertion order 50, 30, 70, 20, 40, 60, 80, and the in-order traversal gives 20 30 40 50 60 70 80. Not a single number was sorted; the order is read out of the tree's shape. The walk along the way is printed too: larger than 50 goes right, smaller than 70 goes left, and three comparisons reach 60.

![Smaller on the left, larger on the right stands up a binary search tree, and the in-order traversal comes out exactly ascending](./asset/12-binary-search-tree/bst-inorder.drawio)

## How Expensive a Lookup Is: Look at the Tree's Height

Read those three lines of output for the search for 60 again and you'll find the comparison count is exactly the number of levels walked. That is the whole cost model for tree lookup: each comparison moves down one level, so walking from the root to the target, the comparison count is the tree's depth, and the farther the deepest node in the whole tree is from the root, the taller the tree.

We call this the height. A full tree of seven nodes has height 3, and any key is compared at most three times. A hash table runs the hash function once and is there; a tree has to ask directions level by level. That looks like a loss, but it buys order, and as long as the tree doesn't grow too lopsided, a thousand nodes stand only about twenty levels tall, so the cost grows very slowly.

<StructureTrace kind="bst" />

## Insertion Order Decides the Shape

The cost grows slowly only if the tree stays balanced. Let's see what happens when it doesn't. Experiment 2 uses the same thousand keys and the same insertion code, changing only the order. For the first tree we insert 1 through 1000 in order. For the second, we shuffle them first using `std::mt19937`, a pseudorandom number engine from the standard library. Fixing the seed at 42 gives us the same shuffle each time, so you can reproduce the two lines of output under experiment 2 above.

What happens with the in-order planting you can imagine: every new key is larger than the ones before, every step goes right, and what grows is a chain hanging off the right, height 1000, where looking up the last key takes 1000 comparisons. The tree planted after shuffling has height 22; looking up the last inserted key takes only 14 comparisons; total comparisons for a thousand inserts drop from 500500 to 12099, a gap of about 41 times. The height differs by about 45 times, and total cost follows the height.

![The same thousand keys inserted in different orders: a chain and a short tree differ in shape and cost by tens of times](./asset/12-binary-search-tree/insert-order-shapes.drawio)

Set the two trees side by side and the trouble is plain: the structure itself changed not at all, only the order the keys walked in through the door, and the cost differs by tens of times. Whether the tree leans is held in the hand of the insertion order; no one can guarantee that the data the user feeds in happens to be shuffled. To be reliably fast, the tree has to manage its own shape. The way to straighten it is what the next two articles cover.

## The Standard Library Builds the Fixing into map

Our hand-written tree does nothing to correct a lean. The standard library can't leave it at that. As cppreference explains, `std::map` <RefLink :id="1" preview="cppreference, std::map" /> is an ordered associative container whose comparator determines the order of the keys. Lookup, deletion, and insertion take logarithmic time. Iterators visit keys in ascending order (smallest to largest with the default comparison). The page also notes that `map` is usually implemented as a red-black tree. We found one in libstdc++: line 158 of `bits/stl_map.h` reads `typedef _Rb_tree<key_type, value_type, _Select1st<value_type>, ...`. The tree behind `map` is literally called `_Rb_tree`, where Rb stands for red-black. The node's base class is at lines 105–114 of `bits/stl_tree.h`. The enum `_Rb_tree_color` defines `_S_red = false, _S_black = true`. In addition to the left and right pointers we've seen here, `_Rb_tree_node_base` has a color bit `_M_color` and a pointer back to the parent, `_M_parent`. Both the type name and the node layout tell us that the tree behind `std::map` has colors. We'll cover rotations in the next article and how to use the colors in the one after that.

Experiment 3 tests the guarantee that iterators visit keys in ascending order <RefLink :id="1" preview="cppreference, std::map" />. We shuffle 1 through 1000 (the same seed 42, the same shuffle) and insert them into `std::map<int, int>`. When we iterate, the first ten keys are 1 through 10 and the last ten are 991 through 1000. The map determines the traversal order regardless of insertion order. For how to use `map` and `set`, see [Deep Dive into map and set: Red-Black Trees, Heterogeneous Lookup, and Node Handles](../06-map-set-deep-dive.md) in this volume. Here we're just looking at the underlying structure.

One more thing to note: tree nodes, like linked-list nodes, are scattered on the heap, and asking directions level by level means touching memory one node at a time. The cache cost was already counted for linked lists in [Three Costs: No Subscript, Cache, Pointer Overhead](04-linked-list-three-costs.md); tree nodes pay it too.

## What the Next Article Picks Up

Experiment 2 put the trouble out in the open: whether the tree leans is up to the insertion order, worst case it degenerates into a chain, and logarithmic lookup exists in name only. Straightening needs a basic move: rotate the tree half a turn in place, swap parent and child, and the height gives back one level. That move is called a rotation, and we meet it in [Rotation: Straightening a Leaning Tree](13-rotation-avl.md).

<ReferenceCard title="References">
  <ReferenceItem
    :id="1"
    author="cppreference.com"
    title="std::map"
    publisher="cppreference.com"
    chapter="An ordered associative container with keys sorted by the comparator. Lookup, deletion, and insertion take logarithmic time. Iterators visit keys in ascending order. The page notes that map is usually implemented as a red-black tree."
    url="https://en.cppreference.com/w/cpp/container/map"
  />
</ReferenceCard>
