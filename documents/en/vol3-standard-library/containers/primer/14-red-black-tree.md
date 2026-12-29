---
title: "Red-Black Tree: Five Properties"
description: "Part 14 of the data structures primer. An AVL tree stores a height at each node and checks the balance factor at every step. Instead, std::map uses a red-black tree, which tracks only the color of each node. We see how five properties bound the tree's height and how the uncle's color determines whether to recolor or rotate after an insertion. Inserting 1 through 1000 in order into our hand-written red-black tree gave a height of 17, 983 rotations, and 978 fixes by recoloring. We observed at most 1 rotation per insertion, and all three invariants passed our checks. The previous article's AVL tree reached height 10 with 990 rotations."
chapter: 7
order: 14
tags:
  - host
  - cpp-modern
  - 容器
  - 基础
  - 入门
  - intermediate
difficulty: intermediate
platform: host
reading_time_minutes: 10
prerequisites:
  - "Rotation: Straightening a Leaning Tree"
related:
  - "AVL or Red-Black Tree"
  - "Deep Dive into map and set: Red-Black Trees, Heterogeneous Lookup, and Node Handles"
cpp_standard: [11]
current_status:
  title: Polishing in progress
  detail: This is an early LLM-written draft, published to gather feedback
  variant: polishing
translation:
  source: documents/vol3-standard-library/containers/primer/14-red-black-tree.md
  source_hash: 11f5ce692e6013aaaf4551f1b58025205eea3f675db8ffe696c49a5adedce9b6
  translated_at: '2026-12-29T06:41:17+00:00'
  engine: anthropic
  token_count: 3531
---

# Red-Black Tree: Five Properties

In [Rotation: Straightening a Leaning Tree](13-rotation-avl.md), the AVL tree we built enforced a strict rule. Every node stored its height. After each insertion, we recomputed the heights along the path and rotated as soon as the difference between the left and right subtree heights reached 2. That kept a thousand nodes down to 10 levels, at the cost of 990 rotations, an extra height field per node, and all those recalculations. Yet cppreference's `std::map` page <RefLink :id="1" preview="cppreference, std::map" /> says it's usually implemented as a red-black tree. In libstdc++ the type is literally called `_Rb_tree`. Instead of a strictly balanced AVL tree, the `map` we use every day relies on a structure that stores a color for each node and no height at all.

How can colors keep a tree in check? To answer that, we'll see how five properties bound the tree's height, how to restore them after an insertion, and how much work each of the two fixes takes. NIST's Dictionary of Algorithms and Data Structures <RefLink :id="2" preview="NIST Dictionary, red-black tree" /> gives a short definition: a nearly balanced tree that maintains its balance with one extra bit per node. That bit colors the node red or black, hence the name. Guibas and Sedgewick gave the tree its name and interpretation. Its predecessor was Rudolf Bayer's symmetric binary B-tree of 1972. We'll cover the history later in [Red-Black Trees and B-Trees: Bayer's Two Papers](22-history-red-black-b-tree.md). Here we'll focus on how it works.

## All Five Properties Count Color

AVL's constraint lives in height; the red-black tree moves the constraint to color. Let's lay out the textbook conditions, five in all: every node is red or black; the root is black; every leaf (that is, every null pointer) counts as black; both children of a red node are black (two reds cannot be adjacent); and from any node down to each of its leaves, the paths hold the same number of black nodes. We give the last one a handy name, consistent black height; together with no red-red adjacency, it is where the whole tree's constraints come from.

Let's work out why those five properties bound the height. Every path has the same number of black nodes. Since red nodes can't be adjacent, a path can have at most as many red nodes as black ones. The longest path is therefore at most twice the black height. The shortest path consists entirely of black nodes, so its length equals the black height. That makes the longest path at most twice as long as the shortest, and the tree's height at most twice the base-2 logarithm of the number of nodes plus one. The dictionary gives the formal bound <RefLink :id="2" preview="NIST Dictionary, red-black tree: height bound" />: a red-black tree with n internal nodes has height at most 2log2(n+1). For n = 1000, that's about 20 levels. The looser rules allow a taller tree: 17 levels for the red-black tree where the AVL tree took just 10. The dictionary also notes <RefLink :id="2" preview="NIST Dictionary, red-black tree: AVL trees are at least as balanced" /> that an AVL tree is at least as balanced as a red-black tree.

To see what color looks like on a tree, let's look at a real one. The tree in the figure is the actual object from experiment 1 below after inserting 1 through 7. Each of the five properties checks out, the in-order traversal still reads 1 through 7, and since color does not touch order, the binary search tree constraint is still in place.

![A valid red-black tree; every path from the root to a null position has three black nodes](./asset/14-red-black-tree/properties.drawio)

## New Nodes Go In Red; the Uncle's Color Decides Whether to Repair

Let's start the repair logic with the coloring. A new node goes in red: painting it black would necessarily break consistent black height, because null positions count as black and the new black node would add one to the black height of the path it sits on. Painting it red can only break no-red-red, a lighter fault to fix. The insertion walk in the code goes down the tree the same way as the plain tree in [Binary Search Trees: Why Order Has to Live on a Tree](12-binary-search-tree.md); after the new node is linked in, it is handed to the repair function. In the code, `z` is the newly inserted node, and `recolors` counts recolors, which experiment 2 reports:

```cpp
void fix_after_insert(Node*& root, Node* z) {
    while (z->parent && z->parent->color == RED) {
        Node* g = z->parent->parent;                       // A red parent guarantees a grandparent
        Node* u = (g->left == z->parent) ? g->right : g->left;  // Uncle
        if (u && u->color == RED) {
            // Red uncle: color parent and uncle black, grandparent red, and move the problem up two levels
            z->parent->color = BLACK;
            u->color         = BLACK;
            g->color         = RED;
            ++recolors;
            z = g;
        } else {
            // Black uncle (null counts as black): use a single or double rotation as in AVL
            if (g->left == z->parent) {
                if (z == z->parent->right) { z = z->parent; rotate_left(root, z); }   // Left-right: rotate the child left
                z->parent->color = BLACK;
                g->color         = RED;
                rotate_right(root, g);                                                // Rotate the grandparent right
            } else {
                if (z == z->parent->left) { z = z->parent; rotate_right(root, z); }   // Right-left: rotate the child right
                z->parent->color = BLACK;
                g->color         = RED;
                rotate_left(root, g);                                                 // Rotate the grandparent left
            }
        }
    }
    root->color = BLACK;   // Finish by making the root black again
}
```

The loop condition is clear once you read it: we only act when the parent is red too; if the parent is black we are done, and a new red node under a black parent needs nothing. A red parent breaks no-red-red. Before acting, we look at the uncle, the parent's sibling on the same level, and the repair splits into two cases. If the uncle is red, we take the recolor case: parent and uncle go black, grandfather goes red. The parent is settled, but the grandfather is now red, so the conflict moves up two levels and `z` becomes the grandfather to continue the loop. The recolor case changes three color bits in one pass and touches not a single pointer.

![Before and after a recolor when the uncle is red: parent and uncle go black, grandfather goes red, and the conflict moves up](./asset/14-red-black-tree/uncle-red.drawio)

If the uncle is black, we take the rotation case, and the rotations are the two we practiced in the previous article, not a single motion different: if the insertion lands on the outside, one rotation; on the inside, rotate the child once and the grandfather once, matching AVL's single and double rotations. After rotating we paint the node that moved up black and the one that moved down red; the black height does not change across the rotation. The rotation case has a nice property readable straight from the code structure: once the rotation case runs, the loop always ends, and the case uses at most two rotations, so a single insertion rotates at most 2 times, and all remaining repair work is shouldered by the recolor case.

![Before and after a rotation when the uncle is black: one left rotation, 2 moves up and 1 moves down, the new root goes black](./asset/14-red-black-tree/uncle-black.drawio)

<StructureTrace kind="rb">

![The red-black tree printed level by level as we insert 1 through 7. Inserting 3, 5, and 7 takes one left rotation each. Inserting 4 and 6 calls for recoloring.](./asset/14-red-black-tree/trace.png)

</StructureTrace>

## Two Experiments Make the Repairs Visible, with AVL's Numbers Beside Them

It's hard to tell just from the code whether we'll see both cases. Let's run it and find out. The full program is at `code/examples/vol3/primer_14_rbtree.cpp`. Experiment 1 inserts 1 through 7 in order. After each insertion, it prints the tree level by level, marking red nodes with r and black ones with b, and reports which fix it used. Experiment 2 uses the same insertion code to measure a tree with a thousand nodes, then checks three invariants one by one. Here's the output when we compile and run it:

```terminal
$ g++ -std=c++23 -O2 code/examples/vol3/primer_14_rbtree.cpp -o /tmp/primer_14_rbtree && /tmp/primer_14_rbtree
== 实验一：插入 1 到 7，逐个看修法 ==
插入 1 之后（本步旋转 0 次，变色 0 次）
1b
插入 2 之后（本步旋转 0 次，变色 0 次）
1b | 2r
插入 3 之后（本步旋转 1 次，变色 0 次）
2b | 1r 3r
插入 4 之后（本步旋转 0 次，变色 1 次）
2b | 1b 3b | 4r
插入 5 之后（本步旋转 1 次，变色 0 次）
2b | 1b 4b | 3r 5r
插入 6 之后（本步旋转 0 次，变色 1 次）
2b | 1b 4r | 3b 5b | 6r
插入 7 之后（本步旋转 1 次，变色 0 次）
2b | 1b 4r | 3b 6b | 5r 7r

== 实验二：一千个节点，红黑树自己量 ==
顺序插入 1..1000  高度=17 旋转=983 变色=978 单次插入旋转最大=1
  根是黑的=是 没有红红相邻=是 各路径黑节点一样多=是（黑高 10）
倒序插入 1000..1  高度=17 旋转=983 变色=978 单次插入旋转最大=1
  根是黑的=是 没有红红相邻=是 各路径黑节点一样多=是（黑高 10）
性质的上限 2*log2(n+1)，n=1000 时是 19.9
```

Let's walk through experiment 1 as it happened. Inserting 1 and 2 needs no repair; 2 lands to the right of its black parent 1, and painting it red is all it takes. Inserting 3 brings trouble: 3 goes in red under its red parent 2, two reds are adjacent, the uncle's position is a null pointer and counts as black, so we take the rotation case — one left rotation on 1, 2 rises to be the root and goes black, 1 drops and goes red, and the tree is legal again. Inserting 4 is the reverse: its parent 3 is red and its uncle 1 is red too, so we take the recolor case — parent and uncle go black, the grandfather goes red, and the root is fixed up afterwards; no pointer moved. The rotation case came up three times and the recolor case twice. Of the two before-and-after figures, the recolor one corresponds to inserting 4 and the rotation one to inserting 3.

Let's read experiment 2's numbers next to the previous article's AVL: with the same increasing insertion of 1 to 1000, AVL is 10 high with 990 rotations and the red-black tree is 17 high with 983 rotations; the rotation counts are close, the tree is a little taller, and looking up a key takes a few more steps. Where the saved effort goes, the output gives the answer: 978 recolor repairs, each changing three color bits and touching no pointer at all — by the code, less movement than a rotation. Inserting in reverse order gives the same four numbers as increasing order, and the number of rotations for a single insertion never exceeded 1; the upper bound of at most 2 that the code structure allows was never reached in practice. All three invariants verify under both orders, and the black height is 10; the 17-level tree still has room under the dictionary's 20-level bound. We'll leave the question of how much less it rotates for the sequel; the full trade-off between the red-black tree and AVL has its evidence laid out in a later article in this series, [AVL or Red-Black Tree](28-avl-vs-red-black.md).

## This Is What Sits Under map

We found all these pieces in libstdc++. Line 105 of `bits/stl_tree.h` <RefLink :id="3" preview="GNU libstdc++, stl_tree.h, 2026" /> reads `enum _Rb_tree_color { _S_red = false, _S_black = true }`, so a single boolean bit stores the color. Lines 107–114 define the node base class `_Rb_tree_node_base`. Alongside the left and right child pointers we saw in [Binary Search Trees: Why Order Has to Live on a Tree](12-binary-search-tree.md), it has a color bit, `_M_color`, and a pointer back to the parent, `_M_parent`. The repair loop follows that pointer up the tree to check the uncle. The function that fixes the tree after insertion, `_Rb_tree_insert_and_rebalance`, is declared on line 524. It takes the insertion position, the new node, the parent node, and a reference to the tree header. That header is a sentinel node that libstdc++ places above the tree. It holds no element of its own but keeps track of the root and the leftmost and rightmost nodes. You'll find `struct _Rb_tree_header` at line 166 and its member `_M_header` at line 168. The function body is compiled into libstdc++ itself, so you won't find it in the installed headers. We've focused on the implementation here. For how to use `map` and `set`, see [Deep Dive into map and set: Red-Black Trees, Heterogeneous Lookup, and Node Handles](../06-map-set-deep-dive.md) in this volume.

Why the standard picked the red-black tree, this article notes only one point: the experiment here measured insertion only, and the rotation counts are about the same as AVL's; the extra work is recoloring. Which tree repairs for less on deletion was not measured here; the full evidence is laid out in the later article [AVL or Red-Black Tree](28-avl-vs-red-black.md). If you're in a hurry to judge, hold on to the four numbers from experiment 2 first.

## What the Next Article Takes Up

That finishes the ordered trees; color or height, both manage the order of the whole tree. Next we switch to a structure that only manages who is largest and who is smallest: it presses a complete binary tree straight into an array and even saves the pointers. We'll meet it in [Heap: A Complete Binary Tree in an Array](15-heap.md).

<ReferenceCard title="References">
  <ReferenceItem
    :id="1"
    author="cppreference.com"
    title="std::map"
    publisher="cppreference.com"
    chapter="The page notes that map is usually implemented as a red-black tree."
    url="https://en.cppreference.com/w/cpp/container/map"
  />
  <ReferenceItem
    :id="2"
    author="Paul E. Black (ed.)"
    title="red-black tree, Dictionary of Algorithms and Data Structures"
    publisher="NIST"
    :year="2026"
    chapter="Accessed in 2026. Definition (one extra bit per node for color), height bound 2log2(n+1), and alternative name, symmetric binary B-tree. Guibas and Sedgewick named the tree. Its predecessor was Rudolf Bayer's symmetric binary B-tree of 1972. The entry notes that AVL trees are at least as balanced."
    url="https://xlinux.nist.gov/dads/HTML/redblack.html"
  />
  <ReferenceItem
    :id="3"
    author="GNU libstdc++"
    title="stl_tree.h"
    publisher="GNU GCC"
    :year="2026"
    chapter="GCC 16 header: color enum at line 105, node base class _Rb_tree_node_base at lines 107–114, and declaration of _Rb_tree_insert_and_rebalance at line 524."
    url="https://github.com/gcc-mirror/gcc/blob/master/libstdc++-v3/include/bits/stl_tree.h"
  />
</ReferenceCard>
