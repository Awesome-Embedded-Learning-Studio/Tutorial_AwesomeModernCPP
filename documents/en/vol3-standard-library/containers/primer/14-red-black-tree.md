---
title: "Red-Black Tree: Five Properties"
description: "Part 14 of the data structures primer. AVL stores a height at every node and checks the balance factor at every step, yet std::map has not chosen it; it chose the red-black tree, which only paints nodes a color. This article covers how far the five properties bound the tree height and, after insertion, how the color of the uncle decides between recoloring and rotating. A hand-written red-black tree measured: insert 1 to 1000 in order, height 17, 983 rotations, 978 recolor repairs, a measured maximum of 1 rotation for a single insertion, and three invariants verified one by one; beside the previous article's AVL at height 10 with 990 rotations. All output comes from a real local g++ 16.2.1 run, not a retelling."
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
  source_hash: 07a0fecd0bbcaf2de9e582aaa608354cf572fc6ea6137e3a2bab4377f8120925
  translated_at: '2026-12-18T08:40:00+00:00'
  engine: deepseek-flash
  token_count: 3868
---

# Red-Black Tree: Five Properties

In the previous article, [Rotation: Straightening a Leaning Tree](13-rotation-avl.md), the AVL tree we planted by hand keeps a tight grip: every node carries a height with it, after an insertion we recompute along the path, and the moment the left/right height difference reaches 2 we rotate. A tight grip makes a short tree: a thousand nodes squeezed into 10 levels, at the cost of 990 rotations plus the height field on each node and the recomputation along the way. But open the standard library and you find cppreference's `std::map` page saying it is usually implemented as a red-black tree, and the type name of that tree in the local libstdc++ is literally `_Rb_tree`. The map we use every day did not pick the tightly managed AVL underneath; it picked a structure that stores no height per node and only paints each node a color.

How can color hold a tree in check? This article answers one question: what range the five properties bound the tree height to, how an insertion repairs the property it violated, and how much work each of the two repair methods costs. NIST's algorithm dictionary defines the red-black tree briefly: it is a nearly balanced tree kept balanced by one extra bit per node, which paints the node red or black and gives the tree its name. The naming and the explanation come from Guibas and Sedgewick; the predecessor is Rudolf Bayer's symmetric binary B-tree from 1972, and the history has its own article later in the series, [Red-Black Trees and B-Trees: Bayer's Two Papers](22-history-red-black-b-tree.md). We only look at how it works.

## All Five Properties Count Color

AVL's constraint lives in height; the red-black tree moves the constraint to color. Let's lay out the textbook conditions, five in all: every node is red or black; the root is black; every leaf (that is, every null pointer) counts as black; both children of a red node are black (two reds cannot be adjacent); and from any node down to each of its leaves, the paths hold the same number of black nodes. We give the last one a handy name, consistent black height; together with no red-red adjacency, it is where the whole tree's constraints come from.

Why the five properties bound the height, let's work through slowly. On a path the number of black nodes is fixed, and red nodes cannot sit next to each other, so a path holds at most as many red nodes as black; the longest path is therefore at most twice the black height. The shortest path is all black nodes, its length is the black height, so the longest path is at most twice the shortest, and the tree height is at most twice the base-2 logarithm of the node count plus one. That is exactly what the dictionary's formal definition says: a red-black tree with n internal nodes has height at most 2log2(n+1); for n = 1000 the bound is about 20 levels. Looser constraints, a looser bound: the AVL tree squeezed to 10 levels, while the red-black tree stands at 17; the dictionary also has a ready comment that the AVL tree is at least as balanced as the red-black tree.

To see what color looks like on a tree, let's look at a real one. The tree in the figure is the actual object from experiment 1 below after inserting 1 through 7. Each of the five properties checks out, the in-order traversal still reads 1 through 7, and since color does not touch order, the binary search tree constraint is still in place.

![A valid red-black tree; every path from the root to a null position has three black nodes](./asset/14-red-black-tree/properties.drawio)

## New Nodes Go In Red; the Uncle's Color Decides Whether to Repair

Let's start the repair logic with the coloring. A new node goes in red: painting it black would necessarily break consistent black height, because null positions count as black and the new black node would add one to the black height of the path it sits on. Painting it red can only break no-red-red, a lighter fault to fix. The insertion walk in the code goes down the tree the same way as the plain tree in [Binary Search Trees: Why Order Has to Live on a Tree](12-binary-search-tree.md); after the new node is linked in, it is handed to the repair function. In the code, `z` is the newly inserted node, and `recolors` counts recolors, which experiment 2 reports:

```cpp
void fix_after_insert(Node*& root, Node* z) {
    while (z->parent && z->parent->color == RED) {
        Node* g = z->parent->parent;                       // 爷爷一定在：红父亲意味着爷爷存在
        Node* u = (g->left == z->parent) ? g->right : g->left;  // 叔叔
        if (u && u->color == RED) {
            // 叔叔是红的：变色案，父、叔涂黑，爷爷涂红，问题往上推两层
            z->parent->color = BLACK;
            u->color         = BLACK;
            g->color         = RED;
            ++recolors;
            z = g;
        } else {
            // 叔叔是黑的（空指针同样算黑）：旋转案，转法同 AVL 的单旋双旋
            if (g->left == z->parent) {
                if (z == z->parent->right) { z = z->parent; rotate_left(root, z); }   // 左右型，对孩子左旋
                z->parent->color = BLACK;
                g->color         = RED;
                rotate_right(root, g);                                                // 对爷爷右旋
            } else {
                if (z == z->parent->left) { z = z->parent; rotate_right(root, z); }   // 右左型，对孩子右旋
                z->parent->color = BLACK;
                g->color         = RED;
                rotate_left(root, g);                                                 // 对爷爷左旋
            }
        }
    }
    root->color = BLACK;   // 收尾：根补回黑色
}
```

The loop condition is clear once you read it: we only act when the parent is red too; if the parent is black we are done, and a new red node under a black parent needs nothing. A red parent breaks no-red-red. Before acting, we look at the uncle, the parent's sibling on the same level, and the repair splits into two cases. If the uncle is red, we take the recolor case: parent and uncle go black, grandfather goes red. The parent is settled, but the grandfather is now red, so the conflict moves up two levels and `z` becomes the grandfather to continue the loop. The recolor case changes three color bits in one pass and touches not a single pointer.

![Before and after a recolor when the uncle is red: parent and uncle go black, grandfather goes red, and the conflict moves up](./asset/14-red-black-tree/uncle-red.drawio)

If the uncle is black, we take the rotation case, and the rotations are the two we practiced in the previous article, not a single motion different: if the insertion lands on the outside, one rotation; on the inside, rotate the child once and the grandfather once, matching AVL's single and double rotations. After rotating we paint the node that moved up black and the one that moved down red; the black height does not change across the rotation. The rotation case has a nice property readable straight from the code structure: once the rotation case runs, the loop always ends, and the case uses at most two rotations, so a single insertion rotates at most 2 times, and all remaining repair work is shouldered by the recolor case.

![Before and after a rotation when the uncle is black: one left rotation, 2 moves up and 1 moves down, the new root goes black](./asset/14-red-black-tree/uncle-black.drawio)

## Two Experiments Make the Repairs Visible, with AVL's Numbers Beside Them

Reading the code alone you might not believe both cases ever show up; let's let them stand up and prove it. The full program is at `code/examples/vol3/primer_14_rbtree.cpp`. Experiment 1 inserts 1 through 7 in order, prints the tree level by level after each insertion with red marked r and black marked b, and reports which case this round used. Experiment 2 runs the same insertion code over a thousand nodes and then verifies three invariants one by one. Compile and run, output below (local g++ 16.2.1, `-std=c++23 -O2`):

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

The standard library has all these parts; we dug into the local libstdc++ and found the actual thing. Line 105 of `bits/stl_tree.h` is `enum _Rb_tree_color { _S_red = false, _S_black = true }`, so color is stored in one boolean bit. Lines 107 to 114 hold the node base class `_Rb_tree_node_base`; beyond the left and right children that a plain tree node already has in [Binary Search Trees: Why Order Has to Live on a Tree](12-binary-search-tree.md), what is added is exactly one color bit, `_M_color`, and one pointer back to the parent, `_M_parent`; that parent pointer is what the repair loop uses to climb up to the uncle. The function that repairs the tree after insertion is `_Rb_tree_insert_and_rebalance`, declared on line 524, with a signature of insertion position, new node, parent node, and a tree-header reference. The tree header is a sentinel node libstdc++ hangs above the tree: it stores no element itself and remembers the root and the leftmost and rightmost nodes. In the header, `struct _Rb_tree_header` is at line 166 and its member `_M_header` at line 168; we checked. The function body is not in the installed headers; it is compiled into the libstdc++ library itself. The usage of map and set is collected in this volume's [Deep Dive into map and set: Red-Black Trees, Heterogeneous Lookup, and Node Handles](../06-map-set-deep-dive.md); what this article touches is only the implementation underneath.

Why the standard picked the red-black tree, this article notes only one point: the experiment here measured insertion only, and the rotation counts are about the same as AVL's; the extra work is recoloring. Which tree repairs for less on deletion was not measured here; the full evidence is laid out in the later article [AVL or Red-Black Tree](28-avl-vs-red-black.md). If you're in a hurry to judge, hold on to the four numbers from experiment 2 first.

## What the Next Article Takes Up

That finishes the ordered trees; color or height, both manage the order of the whole tree. Next we switch to a structure that only manages who is largest and who is smallest: it presses a complete binary tree straight into an array and even saves the pointers. We'll meet it in [Heap: A Complete Binary Tree in an Array](15-heap.md).

## Reference resources

- [NIST Dictionary of Algorithms and Data Structures: red-black tree](https://xlinux.nist.gov/dads/HTML/redblack.html): the definition (one extra bit per node for color), the height bound 2log2(n+1), the alias symmetric binary B-tree, the naming from Guibas and Sedgewick, the predecessor Rudolf Bayer's symmetric binary B-tree of 1972, and the comment that AVL is at least as balanced
- [cppreference: std::map](https://en.cppreference.com/w/cpp/container/map): the page states that map is usually implemented as a red-black tree
- Local libstdc++ header `/usr/include/c++/16/bits/stl_tree.h`: the color enum is on line 105, the node base class `_Rb_tree_node_base` on lines 107 to 114, and the declaration of `_Rb_tree_insert_and_rebalance` on line 524
- This article's online example: `code/examples/vol3/primer_14_rbtree.cpp`; both experiments live in one program, and its output matches the fences in the article word for word
- Previous article in this series, [Rotation: Straightening a Leaning Tree](13-rotation-avl.md): the two rotation motions and AVL's height 10 with 990 rotations were measured there
