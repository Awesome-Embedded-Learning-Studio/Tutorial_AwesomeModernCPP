---
title: "Memory Safety"
sidebar_order: 1
translation:
  source: documents/crash-lab/a-memory-safety/index.md
  source_hash: 2e78a6bb10de7c1cdf5d401d068b99a68e58af8e200d1fc374c15ac70c0da7ac
  translated_at: '2026-12-30T07:42:32+00:00'
  engine: glm-5.4
  token_count: 500
---

# Memory Safety

The murders committed on the heap and the stack, sorted into these families. Some dereference a null pointer, some keep using memory after freeing it, some call `free` twice on the same block, and some write past the end of a buffer. They are the most common and most lethal batch of C++ crashes, and ASan bags every single one. Turn it on and you will see.

- [01 · Null Pointer Dereference: The Crash That Hides Nothing](01-null-deref)
- [02 · Use-After-Free: The Pointer Outlives the Memory](02-use-after-free)
- [03 · Heap Buffer Overflow: One Extra Write Is Okay, Two Extra Writes Are Fatal](03-heap-buffer-overflow)
- [04 · The Same Block, Freed Twice: double free](/crash-lab/a-memory-safety/04-double-free)
- [05 · One Missing Pair of Brackets: `unique_ptr<T>` Owning `new T[n]`](/crash-lab/a-memory-safety/05-unique-ptr-owns-array)
- [06 · A 40 MB Array in `main`, Gone Before the First Line Runs: the Stack Can't Hold It](/crash-lab/a-memory-safety/06-huge-stack-array)
- [07 · The Program Exits Normally and 100 Objects Are Never Collected: `new` With No `delete`](/crash-lab/a-memory-safety/07-memory-leak)

The unaligned-access case is still waiting on measurements from a real board.
