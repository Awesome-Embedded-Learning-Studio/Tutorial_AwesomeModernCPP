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
  source_hash: c8a1ceac0493874afce1a96f9c7101f5220e4eb4d367a15b1bd7cf5b0898c2bf
  translated_at: '2026-12-29T06:41:17+00:00'
  engine: anthropic
  token_count: 2955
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
    AvlNode* x = y->l;  // x is y's left child, about to move up
    y->l = x->r;        // Attach x's right subtree to the left of y
    x->r = y;           // Move y down to become x's right child
    pull(y);            // Recompute y's height now that it's lower
    pull(x);            // Then recompute x's height using y's new height
    ++spins;            // Count this rotation for experiment 2
    return x;           // Return x to the caller as the new root in place of y
}
```

Let's walk through the right rotation line by line. The first line grabs the node that's coming up. The second line is the delicate step in the whole piece: the right subtree of x is exactly the keys caught in the middle that we talked about above, and detaching it from the right of x and hanging it off the left of y is what keeps the order intact. The third line completes the demotion: y accepts x as its root. The two `pull` lines recompute the heights from the bottom up, and their order matters — x's height has to stand on y's new height. The last line hands the new root back so the caller can plug it back into its tree.

The left rotation is its exact mirror image: swap y for x and left for right. We'll show it here without repeating the walkthrough:

```cpp
AvlNode* avlRotLeft(AvlNode* x) {
    AvlNode* y = x->r;  // y is x's right child, about to move up
    x->r = y->l;        // Attach y's left subtree to the right of x
    y->l = x;           // Move x down to become y's left child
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

![After the right rotation, 3's left pointer is null, 2's right pointer points to 3, and the root pointer points to 2. The in-order traversal is still 1 2 3.](./asset/13-rotation-avl/single-rotation.drawio)

## Outside Insertions Take One Rotation, Inside Insertions Take Two

Three nodes demonstrate only half of it; the other half lives in where the insertion lands, so let's fill in the remaining ways a tree can lean. AVL groups them into four shapes: left-left, right-right, left-right, and right-left. The first two letters describe where the new node landed relative to the unbalanced node. Left-left and right-right are outside cases, where the unbalanced node and its child lean toward the same side; one rotation straightens it, and we call that a single rotation. The rotation in experiment 1 above is a left-left single rotation.

The four double-rotation lines in the output are the other half. With the three keys 3, 1, and 2, the 2 is inserted to the right of 1, on the inside, which makes it a left-right case. Try a right rotation on 3 directly and you'll see it can't save the tree: after the rotation 2 is still hanging out on the outside and the tree still leans. The fix is to rotate twice. The first cut lands on the child 1: rotate it left, and 2 rises into the child's spot while 1 drops down to be 2's left child. The second cut belongs to 3 itself: after a right rotation, 2 is the root with 1 and 3 on either side. Right-left is the exact mirror: rotate the child right, then rotate the node itself left. In both outputs the in-order traversal is 1 2 3 and the pre-order lands on 2 1 3.

![Double rotation in three panels: 3, 1, 2 go through a left rotation of the child into an intermediate state, then a right rotation on 3, ending with 2 as the root](./asset/13-rotation-avl/double-rotation.drawio)

<StructureTrace kind="avl">

![The pre-order traversal changes from 3 1 2 to 2 1 3 after the double rotation. The in-order traversal stays 1 2 3.](./asset/13-rotation-avl/trace.png)

</StructureTrace>

## The AVL Tree: Height Difference at Most 1

The NIST Dictionary of Algorithms and Data Structures <RefLink :id="1" preview="NIST Dictionary, AVL tree" /> gives a straightforward definition of the AVL tree, named for its two inventors. It's a balanced binary search tree in which the heights of the left and right subtrees of any node differ by at most one. Search, insertion, and deletion all take logarithmic time. After an insertion or deletion, rotations restore balance as needed. The inventors were Adelson-Velskii and Landis. Their original paper appeared in 1962 in Doklady Akademii Nauk SSSR, volume 146, pages 263–266. We'll tell the story in a later article, [Binary Search Trees and AVL: Three Papers and Two Trees](21-history-bst-avl.md).

To keep that difference at most one, every node has to carry a number of its own. We'll give each node one extra height field, recompute it along the way back up after an insertion, subtract the heights of the two subtrees to get a balance factor, and start rotating as soon as its absolute value reaches 2:

```cpp
AvlNode* rebalance(AvlNode* n) {
    pull(n);                          // Recompute heights on the way up from the insertion point
    int bf = h(n->l) - h(n->r);       // Balance factor: left height minus right height
    if (bf > 1) {                     // Left-heavy
        if (h(n->l->l) < h(n->l->r)) {    // Inside insertion (left-right): double rotation
            n->l = avlRotLeft(n->l);
            ++doubles;
        }
        return avlRotRight(n);            // Outside insertion (left-left): a single rotation suffices
    }
    if (bf < -1) {                    // Right-heavy: mirror the left-heavy case
        if (h(n->r->r) < h(n->r->l)) {    // Right-left: double rotation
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

AVL trees aren't the only ones that use rotations. Red-black trees compare colors rather than heights. Each node stores an extra color bit, and a few rules about colors keep the tree from leaning too far. When the tree does need straightening, it uses exactly the same two rotations we've just seen. The difference is how strictly the trees enforce balance. An AVL tree stores a height at each node and keeps the height difference at most 1 at every step, so it stays shorter. A red-black tree allows more leeway. Inserting 1 through 1000 in order gives an AVL tree of height 10 and a red-black tree of height 17. The rotation counts are close, 990 against 983. When a red-black tree gets out of balance, it can often fix the problem just by recoloring nodes.

We'll look at that trade-off in the next article. As cppreference notes, `std::map` <RefLink :id="2" preview="cppreference, std::map" /> is usually implemented as a red-black tree. The `map` you use every day relies on these same rotations. [Red-Black Tree: Five Properties](14-red-black-tree.md) explains how five color rules keep the tree in check and why the standard library chose the more relaxed red-black tree. For how to use `map` itself, see [Deep Dive into map and set: Red-Black Trees, Heterogeneous Lookup, and Node Handles](../06-map-set-deep-dive.md) in this volume.

<ReferenceCard title="References">
  <ReferenceItem
    :id="1"
    author="Paul E. Black (ed.)"
    title="AVL tree, Dictionary of Algorithms and Data Structures"
    publisher="NIST"
    :year="2026"
    chapter="Accessed in 2026. Definition (left and right subtree heights differ by at most one), inventors, and citation for the original 1962 paper."
    url="https://xlinux.nist.gov/dads/HTML/avltree.html"
  />
  <ReferenceItem
    :id="2"
    author="cppreference.com"
    title="std::map"
    publisher="cppreference.com"
    chapter="The page notes that map is usually implemented as a red-black tree."
    url="https://en.cppreference.com/w/cpp/container/map"
  />
</ReferenceCard>
