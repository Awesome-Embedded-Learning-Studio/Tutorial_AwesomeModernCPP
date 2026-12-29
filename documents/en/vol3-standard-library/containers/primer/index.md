---
title: "Data Structures Primer: The Structures Underneath the Containers"
sidebar_order: 0
translation:
  source: documents/vol3-standard-library/containers/primer/index.md
  source_hash: 77c100e4bb6cd912f10c81102ede3fb2ae9ccd87dc778b37a56ec799e40d0fb4
  translated_at: '2026-12-29T06:33:27+00:00'
  engine: anthropic
  token_count: 731
---

# Data Structures Primer: The Structures Underneath the Containers

This volume goes straight into the memory layout and invalidation rules of STL containers. But containers don't appear out of thin air. Behind `vector` is a dynamic array, behind `map` a red-black tree, and behind `unordered_map` a hash table. If you've never worked with those structures, reading about a container's implementation is like touring the second floor before you've seen the foundations. We'll take them one question at a time, using evidence and diagrams to see what each structure solves and what it costs. Then you can move on to the corresponding container deep dive or build one yourself.

There are three parts, meant to be read in order. We'll start with the structures themselves, from a block of memory that can move to choosing between containers. Next we'll look at their history: who came up with each idea, when, and what problem they were trying to solve. Finally, we'll go back to measurements and the original papers to explain the behavior we observed in the first part.

## Data structures

<ChapterNav variant="sub">
  <ChapterLink href="01-dynamic-array">Dynamic Arrays: A Block of Memory That Moves House</ChapterLink>
  <ChapterLink href="02-node-and-pointer">Nodes and Pointers: Tear Out Contiguity</ChapterLink>
  <ChapterLink href="03-linked-list-insert-erase">Insertion and Deletion Only Rewire Pointers</ChapterLink>
  <ChapterLink href="04-linked-list-three-costs">Three Costs: No Subscript, Cache, Pointer Overhead</ChapterLink>
  <ChapterLink href="05-stable-address-and-splice">Address Stability and splice</ChapterLink>
  <ChapterLink href="06-stack-and-queue">Stacks and Queues: Arrays with a Narrowed Interface</ChapterLink>
  <ChapterLink href="07-ring-buffer">Ring Buffer: An Array That Wraps Around</ChapterLink>
  <ChapterLink href="08-deque-blocks">deque's Chunked Layout</ChapterLink>
  <ChapterLink href="09-hash-function">Hash Functions: Turning a Key into an Index</ChapterLink>
  <ChapterLink href="10-hash-collision">Collisions: Chaining and Open Addressing</ChapterLink>
  <ChapterLink href="11-load-factor-and-rehash">Load Factor and Rehash</ChapterLink>
  <ChapterLink href="12-binary-search-tree">Binary Search Trees: Why Order Has to Live on a Tree</ChapterLink>
  <ChapterLink href="13-rotation-avl">Rotation: Straightening a Leaning Tree</ChapterLink>
  <ChapterLink href="14-red-black-tree">Red-Black Tree: Five Properties</ChapterLink>
  <ChapterLink href="15-heap">Heap: A Complete Binary Tree in an Array</ChapterLink>
  <ChapterLink href="16-how-to-choose">How to Choose: Wrapping Up with One Table</ChapterLink>
</ChapterNav>

## Where these ideas came from

<ChapterNav variant="sub">
  <ChapterLink href="17-history-dynamic-array">Resizable Arrays and the Origin of Amortization</ChapterLink>
  <ChapterLink href="18-history-linked-list">Linked Lists: List Processing from 1955 to 1956</ChapterLink>
  <ChapterLink href="19-history-stack-queue">The History of Stacks and Queues</ChapterLink>
  <ChapterLink href="20-history-hashing">Hashing: Luhn's 1953 Memo</ChapterLink>
  <ChapterLink href="21-history-bst-avl">Binary Search Trees and AVL: Three Papers and Two Trees</ChapterLink>
  <ChapterLink href="22-history-red-black-b-tree">Red-Black Trees and B-Trees: Bayer's Two Papers</ChapterLink>
  <ChapterLink href="23-history-heap">Heap: Williams and Floyd's 1964</ChapterLink>
</ChapterNav>

## Principles and papers

<ChapterNav variant="sub">
  <ChapterLink href="24-cache-line-prefetch-locality">Cache Lines, Prefetch, and Locality</ChapterLink>
  <ChapterLink href="25-universal-hashing-and-dos">Universal Hashing and Hash DoS</ChapterLink>
  <ChapterLink href="26-cuckoo-hashing">Cuckoo Hashing</ChapterLink>
  <ChapterLink href="27-python-compact-dict">Why Python Dictionaries Got Smaller</ChapterLink>
  <ChapterLink href="28-avl-vs-red-black">AVL or Red-Black Tree</ChapterLink>
  <ChapterLink href="29-linear-time-heapify">Why building a heap is linear, and why it still feeds on the cache</ChapterLink>
  <ChapterLink href="30-b-tree-and-disk">B-Trees and Disks</ChapterLink>
</ChapterNav>

## Experiment setup

Unless an article says otherwise, we ran these programs with g++ 16.2.1 and libstdc++, compiling with `-std=c++23 -O2`. The output retained from earlier drafts (01, 03, 04, and 05) comes from 64-bit systems. Articles 01 and 03 used MSVC. In the articles themselves we name the implementation only when the result depends on it, as in “this won't compile with libstdc++.” Use the versions and flags here to reproduce the experiments rather than looking for them in every article.

## Related reading

- [Containers in Volume 3](../index.md): Learn the standard library container concepts that build on this primer.
- [The mini STL project in Volume 8](../../../vol8-domains/data-structure/index.md): Put these ideas to work by building the containers yourself.
