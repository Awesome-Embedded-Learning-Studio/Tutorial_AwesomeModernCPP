---
title: "Heap: A Complete Binary Tree in an Array"
description: "Part 15 of the data structures primer. The trees in the last two articles maintain a total order. A heap keeps the largest element at the root without sorting the rest. We start with the rule that a parent is at least as large as its children, work out the array indices (left child 2i+1, right child 2i+2, parent (i−1)/2), and implement insertion and removal with about ten lines each for sifting up and down. We then count comparisons while building a heap. On the same ascending input, std::make_heap and repeated push_heap calls differ by a factor of ten. On descending input, repeated insertion actually takes fewer comparisons, while make_heap stays linear throughout."
chapter: 7
order: 15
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
  - "Binary Search Trees: Why Order Has to Live on a Tree"
  - "Dynamic Arrays: A Block of Memory That Moves House"
related:
  - "How to Choose: Wrapping Up with One Table"
  - 'Container Adapters: How stack, queue, and priority_queue Are "Wrapped"'
cpp_standard: [11]
current_status:
  title: Polishing in progress
  detail: This is an early LLM-written draft, published to gather feedback
  variant: polishing
translation:
  source: documents/vol3-standard-library/containers/primer/15-heap.md
  source_hash: 4392b1d71f7583e9ebf994defde5ea0f8c81348d22ac2a05415a9277b2beb7bd
  translated_at: '2026-12-29T06:41:17+00:00'
  engine: anthropic
  token_count: 3382
---

# Heap: A Complete Binary Tree in an Array

The previous article, [Red-Black Tree: Five Properties](14-red-black-tree.md), finished with how color keeps a tree within twice logarithmic height; color and height alike are about ordering the whole tree. Look back at the jobs in front of you and quite a few never need a total order. Task scheduling always takes the task that is currently most urgent, a leaderboard always takes the current highest score, and Top-K always takes the first few; the answer always lands on the same position, the maximum. To fetch it you'd maintain a whole ordered tree, searching for a position on insertion and filling the gap on deletion, spending effort on an order you don't use.

We can think of a heap as a tree stripped down to one job: keep the largest element at the root without sorting the rest. Its shape is a complete binary tree, filled level by level from left to right, so it fits straight into an array without a single pointer. The full program at `code/examples/vol3/primer_15_heap.cpp` combines all three experiments. Here's the complete output. We'll walk through it section by section.

```terminal
$ g++ -std=c++23 -O2 -Wall code/examples/vol3/primer_15_heap.cpp -o /tmp/primer_15_heap && /tmp/primer_15_heap
== 实验一：数组就是树 ==
建堆前: 3 1 4 1 5 9 2 6
建堆后: 9 6 4 1 5 3 2 1
  层 0：[0]9
  层 1：[1]6 [2]4
  层 2：[3]1 [4]5 [5]3 [6]2
  层 3：[7]1
父亲不小于孩子：全部通过
  下标0：父亲无，自己是根（下标0） 左孩子6（下标1） 右孩子4（下标2）
  下标1：父亲9（下标0） 左孩子1（下标3） 右孩子5（下标4）
  下标2：父亲9（下标0） 左孩子3（下标5） 右孩子2（下标6）
  下标3：父亲6（下标1） 左孩子1（下标7） 右孩子无（下标8）
  下标4：父亲6（下标1） 左孩子无（下标9） 右孩子无（下标10）
  下标5：父亲4（下标2） 左孩子无（下标11） 右孩子无（下标12）
  下标6：父亲4（下标2） 左孩子无（下标13） 右孩子无（下标14）
  下标7：父亲1（下标3） 左孩子无（下标15） 右孩子无（下标16）

== 实验二：上浮和下沉 ==
插入 10，放进末尾下标 8，开始上浮
  10(下标8) 比父亲 1(下标3) 大，换上去
  10(下标3) 比父亲 6(下标1) 大，换上去
  10(下标1) 比父亲 9(下标0) 大，换上去
上浮完: 10 9 4 6 5 3 2 1 1
出堆：根拿走，末尾的 1 放到根上，开始下沉
  取走的是根上原来的 10
  1(下标0) 比较大的孩子 9(下标1) 小，换下去
  1(下标1) 比较大的孩子 6(下标3) 小，换下去
下沉完: 9 6 4 1 5 3 2 1
刚才出堆拿到的元素是 10

== 实验三：建堆是线性的 ==
升序 1..100000：make_heap 比较 149988 次，逐个 push_heap 比较 1468946 次
降序 100000..1：make_heap 比较 199983 次，逐个 push_heap 比较 99999 次
```

## Only one constraint: a parent is not smaller than its child

Let's state the constraint as briefly as possible: in a max-heap every node is at least as large as its two children; siblings are not compared, and neither are the left and right subtrees. Apply it twice and you reach the root. Any node is at least as large as every element in its subtree; the root has no parent, so it is at least as large as the entire array, and the maximum always lives at index 0. Reading one slot gets it, with no comparison at all. The cost moves elsewhere: finding the second largest or an arbitrary element gives no shortcut, and the in-order traversal of an ordered tree has no counterpart on a heap. As long as your problem is always "give me the current largest", the total order you dropped is a free win.

## The array is the tree: indices act as pointers

A complete binary tree is the most disciplined shape there is. The level above is full before the next one gets new nodes, and nodes are only added from left to right. Number the nodes in level order starting at 0; once the numbering is fixed, family relations become arithmetic: the left child of index i is 2i+1, the right child is 2i+2, and the parent is (i−1)/2. Experiment 1 in the terminal builds a heap from the eight-element `{3,1,4,1,5,9,2,6}`, then lays the array out as a tree by level, checks the constraint pair by pair, and prints each index's relatives; let's draw a diagram from that output.

![An eight-slot array represents a four-level complete binary tree. Index 7 is the left child of index 3.](./asset/15-heap/array-as-tree.drawio)

The program checks every parent-child pair before reporting that all parents are at least as large as their children. Compare the parent and child indices it prints with the formulas. They match at every position. With contiguous storage and fixed formulas, finding a relative takes just a multiply and an add. A linked list has to follow pointers to find an element, as we saw in [Insertion and Deletion Only Rewire Pointers](03-linked-list-insert-erase.md). The array version skips that step.

## Sifting up and sifting down: both walk the height of the tree

Insertion and removal are exact mirror images of each other. Insertion puts the new element at the end, compares it with its parent, swaps when it is larger, and keeps going up; we call this sifting up. Removal takes the root out, puts the last element at the root, compares it with the larger child, swaps when it is smaller, and keeps going down; that is sifting down. The tree height is log n, and sifting up and down each take at most the height of the tree in steps, so both operations are O(log n). The sift-up code fits in under ten lines and compares nothing but the current node with its parent (the full program has a few extra lines logging the path; those are omitted here).

```cpp
void sift_up(std::vector<int>& v, std::size_t i) {
    while (i > 0) {
        std::size_t p = (i - 1) / 2;
        if (v[p] < v[i]) { std::swap(v[i], v[p]); i = p; }
        else break;
    }
}
```

Sifting down costs one extra step to pick the child: we have to swap with the larger one. Swap with the smaller one and the heap constraint is immediately broken on the other side.

```cpp
void sift_down(std::vector<int>& v, std::size_t i) {
    const std::size_t n = v.size();
    while (true) {
        std::size_t l = 2 * i + 1, r = 2 * i + 2;
        if (l >= n) break;
        std::size_t big = l;
        if (r < n && v[l] < v[r]) big = r;
        if (v[i] < v[big]) { std::swap(v[i], v[big]); i = big; }
        else break;
    }
}
```

Experiment 2 in the terminal runs each operation once; follow along in the output. Inserting 10 into the heap built in experiment 1, it starts at index 8 at the end and floats to the root in three swaps, passing its parents 1, 6, and 9 on the way. Removal goes the other direction: 10 is taken out, the 1 at the end moves up to the root, and after two swaps it settles at index 3, stopping because it is already at least as large as its children there.

![Inserting 10, swapping all the way up (left); removing, with the 1 at the end moved to the root and then sifted down (right)](./asset/15-heap/up-and-down.drawio)

<StructureTrace kind="heap" />

## Building a heap: all at once versus one insertion at a time

We won't guess how many comparisons building a heap takes; we'll measure with a counting comparator. For the same ascending batch from 1 to 100000, one copy is built in one go with `std::make_heap`, another is inserted one at a time with `push_heap`, and the two counts in the terminal differ by a factor of ten. Descending input is more interesting: one-at-a-time insertion costs only a fraction of the ascending case, and the reason lies in the input itself. A descending array is already a valid max-heap, every new element is the current smallest, and inserting it can't even take one sift-up step. `make_heap` is indifferent to the input's disposition; it measures as linear on both orders. The cost of one-at-a-time insertion depends on what the input looks like, so if your maximum-fetching task starts from a batch of data you already have, building in one go is far cheaper.

The cppreference page for `std::make_heap` <RefLink :id="1" preview="cppreference, std::make_heap" /> says it “Constructs a heap out of the target range [first, last)” and gives the complexity as “At most 3N comparisons using operator<”, where N = std::distance(first, last). Our comparison counts fall well below that linear upper bound of 3N. For `std::push_heap` <RefLink :id="2" preview="cppreference, std::push_heap" />, the description is “Inserts the element at the position last - 1 into the heap [first, last - 1)” with “At most log(N) comparisons”. With N insertions at a cost of at most log N each, the N log N pattern fits the gap we measured. The `std::pop_heap` page <RefLink :id="3" preview="cppreference, std::pop_heap" /> describes swapping the root with the last element: “Removes the first element from the non-empty heap … by swapping the value at first and the value at last - 1”. After the swap, “The heap after the removal will be [first, last - 1)”. The bound of “At most 2log(N) comparisons” matches the steps in our hand-written sift-down. All three algorithms live in `<algorithm>` and have been in the standard since C++98. We're using them as of C++11 here.

## priority_queue is these operations wrapped in a shell

The standard library wraps these operations in a container adaptor. As cppreference explains, `std::priority_queue` <RefLink :id="4" preview="cppreference, std::priority_queue" /> gives us constant-time access to the largest element at the cost of logarithmic insertion and removal. The defaults are `Container = std::vector<T>` and `std::less` for the comparator. The member functions map directly to the heap algorithms: `push` is equivalent to `c.push_back(value); std::push_heap(c.begin(), c.end(), comp);`, and `pop` to `std::pop_heap(c.begin(), c.end(), comp); c.pop_back();`. Calling `push` and `pop` puts the same sift-up and sift-down operations we just wrote to work. For usage details, how to change the underlying container, and `push_range` added in C++23, see [Container Adapters: stack, queue, and priority_queue](../09-container-adapters.md) in this volume.

To flatten a heap into an ascending sequence, `<algorithm>` also has `std::sort_heap`, and the name is the answer. Behind it is heap sort; the 1964 Williams paper, and where all this came from, is covered in [Heap: Williams and Floyd's 1964](23-history-heap.md). Variants such as leftist heaps, binomial heaps, and Fibonacci heaps are out of scope here.

You can run all three experiments online in a single program. Take a close look at the two lines of comparison counts in experiment 3.

<OnlineCompilerDemo
  title="Three heap experiments: array as tree, sift up and down, heap-building comparison counts"
  source-path="code/examples/vol3/primer_15_heap.cpp"
  description="Run it online: all three experiments in the article are in this one program. Other standard library implementations may give different comparison counts, but the relative relationship between the two ways of building a heap does not change."
  allow-run
/>

## What comes next

We've now seen arrays, linked lists, stacks and queues, ring buffers, deque, hash tables, search trees, red-black trees, and heaps. Each has its own job. Which one to pick depends on the queries you need to run. In [How to Choose: Wrapping Up with One Table](16-how-to-choose.md), we'll put the structures side by side and work through some examples.

<ReferenceCard title="References">
  <ReferenceItem
    :id="1"
    author="cppreference.com"
    title="std::make_heap"
    publisher="cppreference.com"
    chapter="“Constructs a heap out of the target range [first, last)”. Complexity: “At most 3N comparisons using operator<”."
    url="https://en.cppreference.com/w/cpp/algorithm/make_heap"
  />
  <ReferenceItem
    :id="2"
    author="cppreference.com"
    title="std::push_heap"
    publisher="cppreference.com"
    chapter="“Inserts the element at the position last - 1 into the heap [first, last - 1)”. Complexity: “At most log(N) comparisons”."
    url="https://en.cppreference.com/w/cpp/algorithm/push_heap"
  />
  <ReferenceItem
    :id="3"
    author="cppreference.com"
    title="std::pop_heap"
    publisher="cppreference.com"
    chapter="Description of swapping the root and sifting down. Complexity: “At most 2log(N) comparisons”."
    url="https://en.cppreference.com/w/cpp/algorithm/pop_heap"
  />
  <ReferenceItem
    :id="4"
    author="cppreference.com"
    title="std::priority_queue"
    publisher="cppreference.com"
    chapter="A container adaptor with constant-time access to the largest element and logarithmic insertion and removal. The default underlying container is std::vector. The equivalent operations for push and pop use push_heap and pop_heap."
    url="https://en.cppreference.com/w/cpp/container/priority_queue"
  />
</ReferenceCard>
