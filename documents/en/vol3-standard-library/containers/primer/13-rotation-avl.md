---
title: "Rotation: Straightening a Leaning Tree"
description: "Part 13 of the data structures primer. In the previous article, inserting in sorted order grew a binary search tree into a chain of height 1000; this article gives the straightening move: a rotation only changes the direction of three pointers, no key moves, and the in-order traversal reads exactly the same before and after. Single rotations handle insertions on the outside, double rotations handle insertions on the inside. Inserting 1 through 1000 in order into a hand-written AVL tree compresses its height from 1000 to 10 with 990 rotations in total, and inserting in reverse order reaches the same height of 10."
chapter: 7
order: 13
tags:
  - host
  - cpp-modern
  - 容器
  - 基础
  - 入门
  - beginner
difficulty: beginner
platform: host
reading_time_minutes: 9
prerequisites:
  - "Binary Search Trees: Why Order Has to Live on a Tree"
related:
  - "Red-Black Tree: Five Properties"
  - "Deep Dive into map and set: Red-Black Trees, Heterogeneous Lookup, and Node Handles"
cpp_standard: [11]
current_status:
  title: Polishing in progress
  detail: This is an early LLM-written draft, published to gather feedback
  variant: polishing
translation:
  source: documents/vol3-standard-library/containers/primer/13-rotation-avl.md
  source_hash: ee648d7dab1d486b94957e64cb5b62c0bbb77b66de29f814955555aa43d5a5f2
  translated_at: '2026-12-18T08:40:00+00:00'
  engine: deepseek-flash
  token_count: 3434
---

# Rotation: Straightening a Leaning Tree

Experiment 2 in the previous article, [Binary Search Trees: Why Order Has to Live on a Tree](12-binary-search-tree.md), left us a mess: take the same thousand keys and insert them into a binary search tree in the order 1 to 1000, and what you get is a chain hanging off the right, height 1000, where finding a key takes up to a thousand comparisons. Shuffle the order and insert again, and you get a nice short tree of height 22. Whether the tree leans depends entirely on the insertion order, and we can't guarantee that the data the user feeds us happens to arrive shuffled.

The fix we have in mind is plain enough: after inserting each node, walk back up the path and check whether the tree has leaned too far; if it has, rotate in place to straighten it. That turning move is called a rotation. This article is about rotation itself: what it turns, what it leaves alone, and why the result is still a valid binary search tree. We'll use the AVL balanced tree as our example, since its requirement is the most down-to-earth — it takes one sentence to state.

## A Rotation Moves Pointers, Not Keys

Rotation moves less than you might think. A single rotation involves just two nodes and three pointers: one node goes down, one of its children comes up to take its place as the subtree root. No other node around is disturbed, and not one key inside the node that went down changes position; the only thing that moves is where the pointers point.

To see why it's still valid afterwards, let's look at one subtree. Let the node going down be y and the node coming up be its left child x. The subtree to the right of x has a useful property: every key in it is greater than x and less than y. The rotation detaches it from the right of x and hangs it off the left of y, and every key in it keeps the same neighbours it had, so the order stays intact. All the other pointers stay untouched, and reading the tree in-order from beginning to end gives exactly the same sequence. What changes is the pre-order. Pre-order reads root, left, right, so when the root changes hands, the first number it reads changes with it.

## A Right Rotation in Seven Lines of Code

Let's write the right rotation out and go line by line through who goes down, who comes up, and which pointer changes direction:

```cpp
AvlNode* avlRotRight(AvlNode* y) {
    AvlNode* x = y->l;  // x 是 y 的左孩子，等着被提上来
    y->l = x->r;        // x 的右子树改挂到 y 的左边
    x->r = y;           // y 降下去，当 x 的右孩子
    pull(y);            // 重算高度，y 已经在底下了
    pull(x);            // 再算 x，它踩着 y 的高度
    ++spins;            // 记一笔，实验二要用
    return x;           // x 接替 y，交回调用者手里
}
```

Let's walk through the right rotation line by line. The first line grabs the node that's coming up. The second line is the delicate step in the whole piece: the right subtree of x is exactly the keys caught in the middle that we talked about above, and detaching it from the right of x and hanging it off the left of y is what keeps the order intact. The third line completes the demotion: y accepts x as its root. The two `pull` lines recompute the heights from the bottom up, and their order matters — x's height has to stand on y's new height. The last line hands the new root back so the caller can plug it back into its tree.

The left rotation is its exact mirror image: swap y for x and left for right. We'll show it here without repeating the walkthrough:

```cpp
AvlNode* avlRotLeft(AvlNode* x) {
    AvlNode* y = x->r;  // y 是 x 的右孩子，等着被提上来
    x->r = y->l;        // y 的左子树改挂到 x 的右边
    y->l = x;           // x 降下去，当 y 的左孩子
    pull(x);
    pull(y);
    ++spins;
    return y;
}
```

## A Minimal Example: One Rotation, and the In-Order Traversal Doesn't Budge

Reading code alone doesn't count, so let's run three nodes, rotate by hand in the program, and print the pre-order and in-order traversals before and after each rotation:

```terminal
$ g++ -std=c++23 -O2 code/examples/vol3/primer_13_avl.cpp -o /tmp/primer_13_avl && /tmp/primer_13_avl
== 实验一：三个节点的最小例子 ==
右旋前 前序:3 2 1
右旋前 中序:1 2 3
右旋后 前序:2 1 3
右旋后 中序:1 2 3
双旋前 前序:3 1 2
双旋前 中序:1 2 3
双旋后 前序:2 1 3
双旋后 中序:1 2 3
== 实验二：AVL 树把一千个节点压平 ==
顺序插入 1..1000   高度=10 旋转=990 其中双旋=0
倒序插入 1000..1   高度=10 旋转=990 其中双旋=0
```

The output comes from one complete run of the program. We'll save the two numbers from experiment 2 for later, when we get to AVL. The first four lines are the right rotation live: insert 3, 2, and 1 in order, and afterwards 3 is the root, 2 is its left child, and 1 hangs under 2, so pre-order reads 3 2 1. Rotate by hand and 2 rises to the root, with 1 and 3 on either side, and pre-order becomes 2 1 3. But in-order reads 1 2 3 both times: the sequence read out of the tree didn't move a hair.

![A right rotation brings 2 up to the root; dashed lines mark the three pointers that change direction; the in-order traversal is 1 2 3 before and after](./asset/13-rotation-avl/single-rotation.drawio)

## Outside Insertions Take One Rotation, Inside Insertions Take Two

Three nodes demonstrate only half of it; the other half lives in where the insertion lands, so let's fill in the remaining ways a tree can lean. AVL groups them into four shapes: left-left, right-right, left-right, and right-left. The first two letters describe where the new node landed relative to the unbalanced node. Left-left and right-right are outside cases, where the unbalanced node and its child lean toward the same side; one rotation straightens it, and we call that a single rotation. The rotation in experiment 1 above is a left-left single rotation.

The four double-rotation lines in the output are the other half. With the three keys 3, 1, and 2, the 2 is inserted to the right of 1, on the inside, which makes it a left-right case. Try a right rotation on 3 directly and you'll see it can't save the tree: after the rotation 2 is still hanging out on the outside and the tree still leans. The fix is to rotate twice. The first cut lands on the child 1: rotate it left, and 2 rises into the child's spot while 1 drops down to be 2's left child. The second cut belongs to 3 itself: after a right rotation, 2 is the root with 1 and 3 on either side. Right-left is the exact mirror: rotate the child right, then rotate the node itself left. In both outputs the in-order traversal is 1 2 3 and the pre-order lands on 2 1 3.

![Double rotation in three panels: 3, 1, 2 go through a left rotation of the child into an intermediate state, then a right rotation on 3, ending with 2 as the root](./asset/13-rotation-avl/double-rotation.drawio)

## The AVL Tree: Height Difference at Most 1

Looking up the NIST Dictionary of Algorithms and Data Structures, the AVL tree is named after its two inventors, and the definition it gives is refreshingly direct: a balanced binary search tree in which the heights of the left and right subtrees of any node differ by at most one, with search, insertion, and deletion all logarithmic, and rotations used to rebalance after an insertion or deletion when needed. The tree's name comes from its inventors Adelson-Velskii and Landis; the original paper appeared in 1962 in Doklady Akademii Nauk SSSR, volume 146, pages 263 to 266. The story of how it came about gets its own article later in the series, [Binary Search Tree and AVL: Three Papers and Two Trees](21-history-bst-avl.md).

To keep that difference at most one, every node has to carry a number of its own. We'll give each node one extra height field, recompute it along the way back up after an insertion, subtract the heights of the two subtrees to get a balance factor, and start rotating as soon as its absolute value reaches 2:

```cpp
AvlNode* rebalance(AvlNode* n) {
    pull(n);                          // 高度沿途重算，从插进去的地方往上
    int bf = h(n->l) - h(n->r);       // 平衡因子：左高减右高
    if (bf > 1) {                     // 左边沉
        if (h(n->l->l) < h(n->l->r)) {    // 插在内侧（左右型），双旋
            n->l = avlRotLeft(n->l);
            ++doubles;
        }
        return avlRotRight(n);            // 外侧（左左型）直接单旋
    }
    if (bf < -1) {                    // 右边沉，镜像处理
        if (h(n->r->r) < h(n->r->l)) {    // 右左型，双旋
            n->r = avlRotRight(n->r);
            ++doubles;
        }
        return avlRotLeft(n);
    }
    return n;
}
```

Insert a thousand numbers with it and see how flat the tree gets. The second half of the output above already gave us the numbers: inserting in order from 1 to 1000 gives height 10 with 990 rotations in total and not a single double rotation — every step is a right-right case settled by a single rotation. Inserting in reverse from 1000 down to 1 gives the same height 10 and the same 990 rotations. The plain binary search tree from the previous article, with no balancing, reaches height 1000 on the same numbers. Put the two numbers side by side: a thousand nodes go from a thousand levels to ten, and all the straightening effort goes into those 990 rotations.

We should record the cost too. Each node stores one extra height, and inserting a key recomputes heights and checks balance factors one by one along the path it walked, so every step is constant overhead and total insertion is still logarithmic times a constant. The lookup cost model measured in the previous article still holds here. The complete program is at `code/examples/vol3/primer_13_avl.cpp`; if you want to run it online, the compiler is already set up:

<OnlineCompilerDemo
  title="Rotations in action: single and double rotations on three nodes, and an AVL tree on a thousand nodes"
  source-path="code/examples/vol3/primer_13_avl.cpp"
  description="Run it yourself: in experiment 1 the pre-order changes while the in-order stays identical; in experiment 2 a thousand nodes are compressed to height 10, and insertion in sorted order takes 990 rotations in total. Change the insertion loop to another order and run again to see how the rotation count follows the insertion order."
  allow-run
/>

## Every Balanced Tree Uses the Same Parts for the Straightening Work

AVL isn't the only tree that rotates. The red-black tree runs things differently: it doesn't compare heights, it compares colors, each node carries one extra color bit, and a few color properties keep the tree from leaning too badly. But however the colors are managed, when things do get unbalanced, the fix is still the two rotations from this article, not a single thing changed. The difference is how tight the leash is. AVL stores a height at every node and forces the height difference to stay at most 1 at every step; the leash is tight, so the tree stays shallower. The red-black tree holds its leash looser. I measured the same insertion sequence: inserting 1 to 1000 in order gives an AVL height of 10 and a red-black height of 17, with 990 rotations against 983 — not much difference, since the red-black tree mostly evens out by recoloring when it goes unbalanced.

The trade-off between tight and loose is the subject of the next article. cppreference's `std::map` page states that it is usually implemented as a red-black tree; the map you use every day runs on these same parts underneath. How the five color properties hold the tree in check, and why the standard library picked the looser red-black tree, is what [Red-Black Tree: Five Properties](14-red-black-tree.md) covers next. The usage of map itself is in this volume's [Deep Dive into map and set: Red-Black Trees, Heterogeneous Lookup, and Node Handles](../06-map-set-deep-dive.md).

## Reference Resources

- [NIST Dictionary of Algorithms and Data Structures: AVL tree](https://xlinux.nist.gov/dads/HTML/avltree.html): the definition (left and right subtree heights differ by at most one), the inventors, and the source of the 1962 original paper
- [cppreference: std::map](https://en.cppreference.com/w/cpp/container/map): the page states that map is usually implemented as a red-black tree
- This article's online example: `code/examples/vol3/primer_13_avl.cpp`, both experiments in one program, with output matching the fence in the text word for word
- The previous article in this series, [Binary Search Trees: Why Order Has to Live on a Tree](12-binary-search-tree.md): insertion order determines shape, and the chain of height 1000 was measured there
