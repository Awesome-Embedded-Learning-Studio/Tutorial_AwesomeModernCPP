---
title: "Heap: A Complete Binary Tree in an Array"
description: "Part 15 of the data structures primer. The last two tree articles kept the whole tree ordered; a heap narrows the order down to one thing, the largest element is always at the root, and the remaining elements are not sorted among themselves. This article goes from the constraint that a parent is not smaller than its children to array index arithmetic (left child 2i+1, right child 2i+2, parent (i−1)/2), walks through insertion and removal with ten-line sift-up and sift-down routines, and then measures heap building with a counting comparator: on the same ascending input, std::make_heap and repeated push_heap differ by a factor of ten in comparison count; on descending input, repeated insertion actually costs less; and make_heap is always linear. All output comes from a real local run of g++ 16.2.1, not a retelling."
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
  - "How to Choose: One Table to Finish"
  - 'Container Adapters: How stack, queue, and priority_queue Are "Wrapped"'
cpp_standard: [11]
translation:
  source: documents/vol3-standard-library/containers/primer/15-heap.md
  source_hash: 16940c7d9d30e98baacf04dd6b8bced64ad265f6b8cbf9b744d987f336ef808b
  translated_at: '2026-12-18T08:40:00+00:00'
  engine: deepseek-flash
  token_count: 3501
current_status:
  title: Polishing in progress
  detail: This is an early LLM-written draft, published to gather feedback
  variant: polishing
---

# Heap: A Complete Binary Tree in an Array

The previous article, [Red-Black Tree: Five Properties](14-red-black-tree.md), finished with how color keeps a tree within twice logarithmic height; color and height alike are about ordering the whole tree. Look back at the jobs in front of you and quite a few never need a total order. Task scheduling always takes the task that is currently most urgent, a leaderboard always takes the current highest score, and Top-K always takes the first few; the answer always lands on the same position, the maximum. To fetch it you'd maintain a whole ordered tree, searching for a position on insertion and filling the gap on deletion, spending effort on an order you don't use.

I think of a heap as a tree that only subtracts. It narrows the scope of the ordering down to one thing: the largest element is always at the root, and the heap doesn't care at all how the remaining elements compare among themselves. For its shape it chooses a complete binary tree, filled level by level from left to right, which fits straight into an array without a single pointer. The full program is `code/examples/vol3/primer_15_heap.cpp`; it ran on this machine with g++ 16.2.1 and `-std=c++23 -O2`, all three experiments in one program, and the output as a whole is below. We'll walk through it section by section.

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

![An eight-slot array and its three-level tree, with dashed lines linking each index to the same circle in the tree](./asset/15-heap/array-as-tree.drawio)

The line in the output, "父亲不小于孩子：全部通过", was computed pair by pair by the program. We checked the printed parent and child indices of every index against the formulas, and every one matched. Contiguous storage plus fixed formulas means finding any relative is one multiply and one add. A linked list has to follow pointers to find an element, the way it works in [Insertion and Deletion Only Rewire Pointers](03-linked-list-insert-erase.md); the array version skips even that.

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

## Building a heap: all at once versus one insertion at a time

We won't guess how many comparisons building a heap takes; we'll measure with a counting comparator. For the same ascending batch from 1 to 100000, one copy is built in one go with `std::make_heap`, another is inserted one at a time with `push_heap`, and the two counts in the terminal differ by a factor of ten. Descending input is more interesting: one-at-a-time insertion costs only a fraction of the ascending case, and the reason lies in the input itself. A descending array is already a valid max-heap, every new element is the current smallest, and inserting it can't even take one sift-up step. `make_heap` is indifferent to the input's disposition; it measures as linear on both orders. The cost of one-at-a-time insertion depends on what the input looks like, so if your maximum-fetching task starts from a batch of data you already have, building in one go is far cheaper.

cppreference's `std::make_heap` page says it "Constructs a heap out of the target range [first, last)", and the complexity line is "At most 3N comparisons using operator<", where N = std::distance(first, last). 3N is an upper bound; the comparison counts we measured are far below it, so the linear bound is concrete. The `std::push_heap` page writes "Inserts the element at the position last - 1 into the heap [first, last - 1)" with complexity "At most log(N) comparisons"; inserting N times at an upper bound of log N each gives an N log N shape that always matches the measured gap. The `std::pop_heap` page describes removal by swapping the root and the end: it writes "Removes the first element from the non-empty heap … by swapping the value at first and the value at last - 1", and after the swap "The heap after the removal will be [first, last - 1)", with complexity "At most 2log(N) comparisons", matching the number of sift-down steps in the handwritten version. All three algorithms live in `<algorithm>`, entered the standard in C++98, and this article uses them as C++11.

## priority_queue is these operations wrapped in a shell

The standard library wraps exactly the actions above into a container. cppreference's `std::priority_queue` page calls it a container adaptor that offers constant-time lookup of the largest element at the price of logarithmic insertion and removal, with the template parameter defaulting to `Container = std::vector<T>` and the comparator to `std::less`. The member function descriptions land directly on the heap algorithms: the equivalent call for push is `c.push_back(value); std::push_heap(c.begin(), c.end(), comp);`, and for pop it is `std::pop_heap(c.begin(), c.end(), comp); c.pop_back();`. When you call its push and pop, what runs underneath is the handwritten sift-up and sift-down above. Usage details, how to change the underlying container, and the push_range added in C++23 are covered in this volume's [Container Adapters: How stack, queue, and priority_queue Are "Wrapped"](../09-container-adapters.md); this article only touches on them.

To flatten a heap into an ascending sequence, `<algorithm>` also has `std::sort_heap`, and the name is the answer. Behind it is heap sort; the 1964 Williams paper, and where all this came from, is covered in [Heap: Williams and Floyd's 1964](23-history-heap.md). Variants such as leftist heaps, binomial heaps, and Fibonacci heaps are out of scope here.

You can run this article's three experiments yourself online; all three are in the same program, and the terminal output above is exactly what it prints. The two comparison-count lines in experiment 3 deserve a second look.

<OnlineCompilerDemo
  title="Three heap experiments: array as tree, sift up and down, heap-building comparison counts"
  source-path="code/examples/vol3/primer_15_heap.cpp"
  description="Run it online: all three experiments in the article are in this one program. Other standard library implementations may give different comparison counts, but the relative relationship between the two ways of building a heap does not change."
  allow-run
/>

## What comes next

By now arrays, linked lists, stacks and queues, ring buffers, deque, hash tables, search trees, red-black trees, and heaps have all shown up, each handling its own job. Which one to pick depends on what your queries look like; the next article in this series, [How to Choose: One Table to Finish](16-how-to-choose.md), lines them all up in one table so you can judge against the scenario.

## Reference resources

- [cppreference: std::make_heap](https://en.cppreference.com/w/cpp/algorithm/make_heap): the page says "Constructs a heap out of the target range [first, last)", complexity "At most 3N comparisons using operator<"
- [cppreference: std::push_heap](https://en.cppreference.com/w/cpp/algorithm/push_heap): the page says "Inserts the element at the position last - 1 into the heap [first, last - 1)", complexity "At most log(N) comparisons"
- [cppreference: std::pop_heap](https://en.cppreference.com/w/cpp/algorithm/pop_heap): the page's description of swapping the root and sifting down, complexity "At most 2log(N) comparisons"
- [cppreference: std::priority_queue](https://en.cppreference.com/w/cpp/container/priority_queue): container adaptor; constant-time access to the largest element, logarithmic insertion and removal; default underlying container `std::vector`; the equivalent push and pop calls land on push_heap and pop_heap
- This article's online example: `code/examples/vol3/primer_15_heap.cpp`, with all three experiments in one program and output matching the terminal block above word for word
- The previous article in this series, [Red-Black Tree: Five Properties](14-red-black-tree.md): the full-tree ordering approach is covered there
