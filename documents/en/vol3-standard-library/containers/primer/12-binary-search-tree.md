---
title: "Binary Search Trees: Why Order Has to Live on a Tree"
description: "Part 12 of the data structures primer. Hash tables are fast to look up in, but the price is that they remember no order at all; to walk from smallest to largest, the order has to grow on the structure itself. One constraint, smaller on the left and larger on the right, stands up a binary search tree, and an in-order traversal comes out naturally ascending. A hand-written minimal tree is actually run with insertion order 50, 30, 70, 20, 40, 60, 80; the in-order walk gives 20 to 80; searching for 60 compares 3 times along the way. Inserting 1 to 1000 in order degenerates into a chain of height 1000, with 500500 comparisons in total; after shuffling (mt19937, seed 42) the height is 22 and the total is 12099, a gap of about 41 times. std::map still traverses in ascending order after shuffled insertion, lookup is logarithmic, and the type name inside libstdc++ is literally _Rb_tree. All output comes from a real run with g++ 16.2.1 on this machine, not from a retelling."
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
  source_hash: 94117f3266cea6ac5f2d2ce3e363b64cbf2386f950774aa7b7970eeda0c4750d
  translated_at: '2026-12-18T08:40:00+00:00'
  engine: deepseek-flash
  token_count: 2848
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
    ++cmp;                      // 每层记一次比较
    parent = cur;
    if (key < cur->key) { cur = cur->left;  left = true;  }
    else                { cur = cur->right; left = false; }
}
++cmp;  // 决定新节点挂在哪个空位，同样是一次大小判断
```

Once the constraint holds, order shows up in the traversal order. Walk in order — left subtree, root, right subtree — applied recursively. Everything in the left subtree is smaller than the root and everything in the right subtree is larger, so one pass comes out exactly ascending. Let's verify with seven nodes in a real run (g++ 16.2.1 on this machine, `-std=c++23 -O2`; the full program is at `code/examples/vol3/primer_12_bst.cpp`, with all three experiments compiled into the same program):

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

## Insertion Order Decides the Shape

Slowness depends on the tree being balanced; let's make it unbalanced for you right away. Experiment 2 takes the same thousand keys and the same insertion code and changes only the insertion order: the first tree is planted straight through from 1 to 1000, the second is shuffled with `std::mt19937` fixed at seed 42 before planting. It is the standard library's pseudo-random engine; with the seed fixed, the shuffled order comes out the same every time, so a reader can rerun and match it. The output is those two lines of experiment 2 in the fence above.

What happens with the in-order planting you can imagine: every new key is larger than the ones before, every step goes right, and what grows is a chain hanging off the right, height 1000, where looking up the last key takes 1000 comparisons. The tree planted after shuffling has height 22; looking up the last inserted key takes only 14 comparisons; total comparisons for a thousand inserts drop from 500500 to 12099, a gap of about 41 times. The height differs by about 45 times, and total cost follows the height.

![The same thousand keys inserted in different orders: a chain and a short tree differ in shape and cost by tens of times](./asset/12-binary-search-tree/insert-order-shapes.drawio)

Set the two trees side by side and the trouble is plain: the structure itself changed not at all, only the order the keys walked in through the door, and the cost differs by tens of times. Whether the tree leans is held in the hand of the insertion order; no one can guarantee that the data the user feeds in happens to be shuffled. To be reliably fast, the tree has to manage its own shape. The way to straighten it is what the next two articles cover.

## The Standard Library Builds the Fixing into map

When our hand-written tree leans, no one fixes it for us; the standard library can't be that lax. cppreference's `std::map` page states that it is an ordered associative container, with keys sorted by the comparator, lookup, deletion, and insertion logarithmic, and iterators walking in ascending key order (smallest to largest under the default comparison). The page has one more implementation-related sentence: map is usually implemented as a red-black tree. We found the actual thing in libstdc++ on this machine: `bits/stl_map.h` line 158 is `typedef _Rb_tree<key_type, value_type, _Select1st<value_type>, ...`, so the type name of the tree under map is literally `_Rb_tree`, with Rb standing for red-black. The node's base class is at lines 105 to 114 of `bits/stl_tree.h`; the enum `_Rb_tree_color` defines `_S_red = false, _S_black = true`, and `_Rb_tree_node_base` has, besides the left and right from this article, a color bit `_M_color` and a parent pointer `_M_parent`. The type name and the node structure both tell us that what sits under std::map is a tree with colors. Rotations are the next article's business; how the colors are used is the one after that.

Experiment 3 verifies the page's promise that iterators follow ascending key order. We shuffle 1 to 1000 (the same seed 42, the same shuffle result) into `std::map<int, int>`; the first ten traversed out are 1 to 10, the last ten are 991 to 1000. The insertion order isn't remembered at all; the traversal order is the map's to decide. Usage of map and set is collected in this volume's [Deep Dive into map and set: Red-Black Trees, Heterogeneous Lookup, and Node Handles](../06-map-set-deep-dive.md); this article touches only the layer underneath.

One more thing to note: tree nodes, like linked-list nodes, are scattered on the heap, and asking directions level by level means touching memory one node at a time. The cache cost was already counted for linked lists in [Three Costs: No Subscript, Cache, Pointer Overhead](04-linked-list-three-costs.md); tree nodes pay it too.

## What the Next Article Picks Up

Experiment 2 put the trouble out in the open: whether the tree leans is up to the insertion order, worst case it degenerates into a chain, and logarithmic lookup exists in name only. Straightening needs a basic move: rotate the tree half a turn in place, swap parent and child, and the height gives back one level. That move is called a rotation, and we meet it in [Rotation: Straightening a Leaning Tree](13-rotation-avl.md).

## Reference Resources

- [cppreference: std::map](https://en.cppreference.com/w/cpp/container/map): an ordered associative container, keys sorted by the comparator, lookup, deletion, and insertion logarithmic, iterators in ascending key order; the page states that map is usually implemented as a red-black tree
- [cppreference: std::map::find](https://en.cppreference.com/w/cpp/container/map/find): lookup complexity is logarithmic in the size of the container
- This article's online example: `code/examples/vol3/primer_12_bst.cpp`, all three experiments in one program, with output matching the fences in the text word for word
