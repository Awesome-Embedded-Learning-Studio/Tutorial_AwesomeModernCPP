---
title: "Crash Lab: The Error Is Here, the Crash Is There"
description: "A C++ crash casebook—every case ships code that deliberately crashes in front of you, a fixed version, and a debugging log that drags the culprit into the open"
platform: host
tags:
  - cpp-modern
  - host
  - intermediate
translation:
  source: documents/crash-lab/index.md
  source_hash: e0f3299e047ecc95ca7b99f9ba6072a71069e3d8fef42b7e99bc5f97fbf310c6
  translated_at: '2026-12-30T07:42:32+00:00'
  engine: glm-5.4
  token_count: 1300
---

# Crash Lab: The Error Is Here, the Crash Is There

Hey! Welcome to my little side project. The idea hit me while I was hunting a crash in some software's submodule—and very nearly crashing myself. It occurred to me that the world doesn't really seem to have a dedicated—truly dedicated—collection that walks through crash investigation, case by case. And yet we're always saying—hey friend, strap on that damn GDB of yours and come stare with me at a stack trace with no head and no tail, no clue which blasted corner it blew up in. And that's supposed to be crash debugging.

The causes, to be honest, run the whole range: from the dead simple—your own brain lapse, touching a freed object—to callbacks hitting invalidated objects, timing windows exposing a null pointer, or a freed object suddenly getting touched at some mysterious moment while every other reference was never nulled... whatever, these are all everyday C++ crash causes. I've seen them all.

What I hope this series does is share the crash types I've run into as an ordinary, just-passing-through C++ developer in my own real-world work, so that later, in your actual projects—honestly, whether you write C or C++—the code you turn out crashes a bit less.

PS: Written by CharlieChen114514, in the small hours, after days of overtime wrestling with dogshit crashes.

## Find a Case by Category

The 22 cases are sorted into six categories and numbered in category order to match the companion code directories, so reading from 01 through to 22 is the recommended sequence. Cases 01–03 are published, with records from both Linux and Windows. Cases 04–22 have passed internal review and are waiting for the author's final read-through, and their Windows-side measurements are not in yet.

### [Memory Safety](a-memory-safety/)

- [01 · Null Pointer Dereference: The Crash That Hides Nothing](a-memory-safety/01-null-deref.md)
- [02 · Use-After-Free: The Pointer Outlives the Memory](a-memory-safety/02-use-after-free.md)
- [03 · Heap Buffer Overflow: One Extra Write Is Okay, Two Extra Writes Are Fatal](a-memory-safety/03-heap-buffer-overflow.md)
- [04 · The Same Block, Freed Twice](/crash-lab/a-memory-safety/04-double-free)
- [05 · Using `unique_ptr<T>` to Own `new T[n]`](/crash-lab/a-memory-safety/05-unique-ptr-owns-array)
- [06 · A 40 MB Local Array in `main`](/crash-lab/a-memory-safety/06-huge-stack-array)
- [07 · The Program Exits Normally, 100 Objects Never Freed](/crash-lab/a-memory-safety/07-memory-leak)

### [Object Lifetime](/crash-lab/b-object-lifetime/)

- [08 · `string_view` Bound to a Temporary `string`](/crash-lab/b-object-lifetime/08-string-view-dangling)
- [09 · `memset` Zeroes the Vtable Pointer](/crash-lab/b-object-lifetime/09-memset-wipes-vptr)
- [10 · Initialization Order of Global Objects](/crash-lab/b-object-lifetime/10-static-init-order)
- [11 · Destruction Order of Global Objects](/crash-lab/b-object-lifetime/11-static-destroy-order)
- [12 · `longjmp` Skips the `lock_guard` Destructor](/crash-lab/b-object-lifetime/12-longjmp-skips-lock-guard)

### [Standard Library](/crash-lab/c-standard-library/)

- [13 · Calling `push_back` Inside a Range `for`](/crash-lab/c-standard-library/13-push-back-in-range-for)
- [14 · `std::thread` Without a `join`](/crash-lab/c-standard-library/14-thread-forgot-join)
- [15 · A `sort` Comparator Written as `<=`](/crash-lab/c-standard-library/15-sort-comparator-lte)
- [16 · An Exception Thrown in a Thread Function](/crash-lab/c-standard-library/16-exception-in-thread)

### [Concurrency and Waiting](/crash-lab/d-concurrency-and-waiting/)

- [17 · `shared_ptr` Assigned on One Side, Copied on the Other](/crash-lab/d-concurrency-and-waiting/17-shared-ptr-data-race)
- [18 · A Condition Variable Loses Its Wake-up](/crash-lab/d-concurrency-and-waiting/18-condvar-lost-wakeup)

### [Arithmetic](/crash-lab/e-arithmetic/)

- [19 · The Several Outcomes of Integer Division](/crash-lab/e-arithmetic/19-integer-division)
- [20 · A Shift Count Written as the Type Width](/crash-lab/e-arithmetic/20-shift-overflow)
- [21 · Signed Integer Overflow](/crash-lab/e-arithmetic/21-signed-overflow)

### [After Optimization](/crash-lab/f-after-optimization/)

- [22 · Change the Optimization Level, Change the Result: Strict Aliasing](/crash-lab/f-after-optimization/22-strict-aliasing)

## Running the Companion Code

Under `code/volumn_codes/crash-lab/` in the repository you will find the directory with the same number as the case. Enter it, run `cmake -B build && cmake --build build`, then follow the commands in the article. Besides the broken version and the fixed version, some cases ship variant experiments that let you change one condition and watch whether the result changes with it.
