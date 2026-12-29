---
title: "Dynamic Arrays: A Block of Memory That Moves House"
description: "Part 1 of the data structures primer. Fixed lengths and limited stack space (a 2 MiB stack array crashes with exit code 0xC00000FD) lead us to contiguous storage on the heap. We build a simple dynamic array with three members: data, size, and cap. MSVC gives us the capacity sequence 1, 2, 3, 4, 6, 9, 13, 19, 28, 42 and a new buffer address on every reallocation. Appending 200,000 elements takes about 1.9 seconds when we grow by one slot at a time and about 0.6 milliseconds when we double capacity. ASan catches a use-after-free through the old pointer after reallocation (WRITE of size 4)."
chapter: 7
order: 1
tags:
  - host
  - cpp-modern
  - beginner
  - vector
  - 容器
  - 基础
  - 入门
difficulty: beginner
platform: host
reading_time_minutes: 15
prerequisites:
  - Memory Layout
  - Pointer Basics
related:
  - 'Deep Dive into vector: Three Pointers, Reallocation, and Iterator Invalidation'
  - "mini STL in Practice (Part 2): Vector — Growth and Relocation"
cpp_standard: [11]
current_status:
  title: Polishing in progress
  detail: This is an early LLM-written draft, published to gather feedback
  variant: polishing
translation:
  source: documents/vol3-standard-library/containers/primer/01-dynamic-array.md
  source_hash: 1edba2916cf1a9f6dc681539bcdf3b4c29c14d7e3307f0b46c137d58e0556cc7
  translated_at: '2026-12-29T06:41:34+00:00'
  engine: anthropic
  token_count: 4436
---

# Dynamic Arrays: A Block of Memory That Moves House

We're about to start exploring the standard library. By the time you get to this section on data structures, I bet `int a[100]` looks familiar. (It doesn't? Time for a quick detour through the C tutorial!) We've also tried `std::vector<int>` a few times. Both look like arrays, right? **So what's the difference? With the first one, we fix the number of slots as soon as we write that line. Once we've compiled the program, the array can't grow by a single byte. So far, no surprises. Yet we can keep feeding the second one a million numbers without blowing it up. Where does the extra memory come from?**

Borrowed from the heap.

Yes, from the heap. And we don't keep using the same block. When it fills up, we get a bigger one and move all the elements over. That's the whole trick behind `std::vector`. We'll see where the memory lives, what keeps count, how we move the elements, what a move costs, and what quietly becomes invalid afterward. That'll give us a good starting point for looking at the implementation in detail or moving on to linked lists and hash tables.

## Why Static Arrays Fall Short in Practice

I have given it some thought, and there are really three points: the length is set in stone, the stack is too small, and you cannot add to it.

If you do backend development, when data comes in to be registered, you could never get away with saying: exactly 10 users submitted forms this second — the count is surely variable, right! Sometimes none at all, sometimes hundreds.

For friends coming from embedded, let me put it this way: while writing the code, we often do not know how much data will arrive at runtime — how many frames per second a sensor sends, how many log lines pile up, how many numbers the user types in — it is all runtime business, and fixing the length at compile time is betting with your eyes closed.

At the root, the problem is still the notation `int a[100]`: the moment we write this line down, the length becomes part of the type and must be given at compile time. Want to change it later? No chance, friends!

Then there's space. An array declared this way lives on the stack by default, and the stack is small: 1 MiB by default on Windows, commonly 8 MiB on Linux. Let's run an example:

```cpp
#include <cstdio>

int main() {
    int big[2 * 1024 * 1024];  // 2 MiB, more than the default 1 MiB stack can hold
    big[0] = 41;
    std::printf("big[0] = %d\n", big[0]);
    return 0;
}
```

Not a single line of output — the process dropped dead at the starting line.

```text
EXIT_CODE:-1073741571
```

I got that exit code on Windows (the only system I have handy when I'm goofing off at work). It's Windows' `0xC00000FD`, the status code for a stack overflow. Exceeding the stack limit on Linux also crashes the program, this time with a segmentation fault. The stack is fast but small, intended for local variables and function calls. The operating system sets it aside when it creates the thread. To change its size, you have to adjust the linker options or thread attributes. It's a poor fit for data whose size we won't know until runtime.

> Someone once argued with me about this: “But I do it this way in programming contests!” Then I saw his template. Hang on, putting an array in the bss or data section is a very different thing from putting it on the stack! If you're solving problems on an online judge, either make large arrays `static` or put them at global scope. I vote for globals. They save me typing `static`.

Third, even if you guessed the length right, there is no headroom to fit one more element midway. An array is a row of cells sitting contiguously in memory, with somebody else's territory pressed right up behind it; growing would mean annexing the neighbors' land along with it — not realistic.

## The Data Lives on the Heap, and We Hold a Pointer in Hand

These three towering thresholds all point to the same solution: move the data onto the heap. The heap is a large stretch of memory requested on demand — with `new`, any size is negotiable (as long as physical memory allows), and when to return it and how much is also our call. On the stack we keep only a small handle:

```cpp
int* data = new int[8];   // Allocate 8 ints on the heap
data[0] = 41;             // Use it just like an array
delete[] data;            // Free the memory when we're done
```

![A pointer on the stack pointing to contiguous cells on the heap](./asset/01-dynamic-array/stack-heap-pointers.drawio)

In usage we cannot tell `data[0]` from `a[0]` — subscript access goes through the same address arithmetic. The difference is entirely behind the curtain: `a`'s cells are parceled out at compile time and reclaimed automatically when the function returns; `data`'s cells are borrowed at runtime and must be returned by hand — forgetting to return them is a memory leak.

This bare-bones version immediately exposes two new problems, though. The first: we borrowed 8 cells — what about the 9th piece of data? Borrow a bigger block, move the old elements over, return the old memory — we will take that action apart in the next section. The second is more hidden: if the function `return`s midway or throws an exception, `delete[]` gets skipped and the leak happens anyway. Letting a bare pointer manage a resource leaves too many failure paths. We will first solve "how to fit it all"; encapsulation and automatic reclamation get handed to RAII at the end.

## Two Numbers to Keep Straight: How Many Are In, and How Many Can Fit

Put the raw pointer and its counts together, and we have the beginnings of a dynamic array:

```cpp
struct IntVec {
    int*   data;  // Start of the contiguous block on the heap
    size_t size;  // Element count (the first size slots hold valid elements)
    size_t cap;   // Capacity (total number of slots in the block)
};
```

![size versus capacity: 8 cells of capacity, the first 5 holding elements](./asset/01-dynamic-array/size-capacity.drawio)

`size` and `cap` are two different things — the first intuition to build for understanding dynamic arrays: `size` says how many live elements there are right now; `cap` says how many cells this block of memory holds in total. The empty stretch in the middle is not handed back; it stays ready for the next `push_back` to use directly. Handing it back at once and borrowing again next time costs more in allocator round-trips than keeping it does.

With these two numbers, appending an element at the tail splits into two cases:

```cpp
void push_back(IntVec& v, int x) {
    if (v.size < v.cap) {
        v.data[v.size] = x;   // Room left: write one slot and increment the count
        v.size += 1;
        return;
    }
    grow(v);                  // Full: grow the array (see the next section)
    v.data[v.size] = x;
    v.size += 1;
}
```

As long as there's room, `push_back` just writes one slot and increments `size`. That's why it's cheap. The `std::vector` object itself is small, too. Let's measure it:

```text
sizeof(std::vector<int>) = 24 bytes
```

24 bytes — exactly the width of three pointers on a 64-bit machine. All the meat is on the heap; the object itself is skinny down to nothing but counts. How exactly those three pointers are arranged (start, one-past-the-end, end of storage) and how `size()` and `capacity()` are derived from them — the [`Vector Deep Dive`](../03-vector-deep-dive.md) piece in this volume carries the full derivation; here, remembering the conclusion is enough.

## Full Means Moving Day: Swap In a Bigger Block of Memory

The moment `size` catches up with `cap` is moving day. What we do is just three steps: borrow a bigger new block of memory, move the old elements over, return the old memory.

```cpp
void grow(IntVec& v) {
    size_t ncap = v.cap == 0 ? 1 : v.cap * 2;  // Double the capacity
    int*   nd   = new int[ncap];               // Allocate a larger buffer
    for (size_t i = 0; i < v.size; ++i) {
        nd[i] = v.data[i];                     // Copy the old elements one by one
    }
    delete[] v.data;                           // Free the old buffer
    v.data = nd;
    v.cap  = ncap;
}
```

![Three steps of reallocation: request a new buffer, relocate the elements, free the old buffer](./asset/01-dynamic-array/reallocation-steps.drawio)

The code is straightforward, but notice two details. We use `cap * 2` rather than `cap + 1`. The timings in the next section will show why that growth factor matters so much. Our loop assigns one element at a time. For a trivial type like `int`, the standard library copies the whole block at once using the `memmove` family of functions. With more complex objects, relocation also involves matching construction with destruction, a subject in its own right.

Let's watch `std::vector` move its elements. We'll push 40 numbers in a row and print a line each time the capacity changes:

```text
born    : size=0 capacity=0 data=0000000000000000
push #1  : size=1   capacity=1   data=0000016D1A7AF410
push #2  : size=2   capacity=2   data=0000016D1A7AF430
push #3  : size=3   capacity=3   data=0000016D1A7B6C90
push #4  : size=4   capacity=4   data=0000016D1A7B6B10
push #5  : size=5   capacity=6   data=0000016D1A7B6DB0
push #7  : size=7   capacity=9   data=0000016D1A7B7380
push #10 : size=10  capacity=13  data=0000016D1A7A5B60
push #14 : size=14  capacity=19  data=0000016D1A7AC890
push #20 : size=20  capacity=28  data=0000016D1A7AF410
push #29 : size=29  capacity=42  data=0000016D1A7AF490
```

Read the two columns together. The capacity column: 1, 2, 3, 4, 6, 9, 13, 19, 28, 42, roughly ×1.5 each time — that is the MSVC STL's strategy; libstdc++ and libc++ multiply by 2, giving the sequence 0, 1, 2, 4, 8, 16, 32 (for the comparison see [`Vector Deep Dive`](../03-vector-deep-dive.md)). The standard does not prescribe the factor — each house picks its own — but all are strictly greater than 1. Why? The next section delivers the verdict.

Now look at the address column: every time the capacity changes, `data` changes too. Every reallocation is a wholesale move; the old buffer is invalidated as a whole. And here is a detail worth chewing on: the address `push #20` got, `...AF410`, is exactly the same as `push #1`'s.

Hey! That is genuinely not a coincidence — under the 1.5× strategy, an old block handed back earlier happens to be exactly big enough for a later reallocation to reuse: the allocator rented the just-returned house right back to us. Why 1.5 has this property and 2 does not — `Vector Deep Dive` has a beautiful derivation of it; here, remembering the phenomenon is enough.

You can also reproduce this scene with your own hands — we have put the demo on the online compiler:

<OnlineCompilerDemo
  title="Growth in Action: Capacity Sequence and Buffer Addresses"
  source-path="code/examples/vol3/primer_01_vector_growth.cpp"
  description="Run it online once: GCC's libstdc++ uses the doubling strategy (1, 2, 4, 8, …), different from MSVC's 1.5× sequence in this article — the difference between the two strategies is itself the point. Then watch the data column: the address changes on every reallocation."
  allow-run
/>

<StructureTrace kind="growth" />

## Double, or Add One: The Price of Moving Differs by Three Orders of Magnitude

Back to the growth factor in `grow`. At first glance, `cap + 1` seems to save memory: we allocate exactly as many slots as we need and no more. Let's time three runs of each strategy, appending 200,000 numbers per run:

```text
appending 200000 ints, 3 runs each (times in microseconds):
run 1:  +1 growth = 2016464 us   x2 growth = 676 us
run 2:  +1 growth = 1868235 us   x2 growth = 662 us
run 3:  +1 growth = 1869491 us   x2 growth = 590 us
```

![Intuition for amortization: the vast majority of pushes are cheap, with an occasional expensive one at a capacity boundary](./asset/01-dynamic-array/amortized-cost.drawio)

The +1 strategy takes about 1.9 seconds; the doubling strategy, under 1 millisecond — three orders of magnitude apart. The derivation is not complicated. First, the +1 strategy: before the Nth element arrives, all N-1 old elements must be moved, for a total of 0+1+2+…+(N-1) ≈ N²/2 moves; with N at 200,000, that is two hundred billion copies. The doubling strategy moves house only at the capacity points 1, 2, 4, 8, …, and its per-move volumes sum to 1+2+4+…+N/2 < N — fewer than 400,000 moves in total for 200,000 elements. Quadratic versus linear: let the data grow, and it becomes seconds versus microseconds.

That's why the standard guarantees **amortized constant time** for `push_back` <RefLink :id="1" preview="cppreference, std::vector" />. The word “amortized” matters: a single `push_back` that triggers reallocation takes O(n) time. Spread the cost of that occasional move over the cheap writes that came before it, though, and the average cost per operation stays constant. Look at the chart above. Most calls to `push_back` give us bars of height 1, with a tall bar each time we hit a capacity limit. Those tall bars get farther and farther apart, keeping the average height constant.

If we know in advance how much we will store, `reserve(n)` can borrow enough in one go and spare that whole stretch from moving — the hiccup on the hot path simply ceases to exist. The details of capacity-facing interfaces like `shrink_to_fit` and `resize` all live in the `Vector Deep Dive` piece; this primer won't dig into them here.

## Insert One in the Middle: The Whole Back Half Shifts Seats

So far everything looks cheap. Indexing takes a single calculation (base address plus the index times the slot width), and appending takes amortized constant time. The cost shows up when we insert in the middle. Try inserting a number right at the front:

```text
before insert at front: 0 1 2 3 4 5 6 7
after  insert at front: 99 0 1 2 3 4 5 6 7
```

All 8 old elements shifted back one cell each. That is the constraint contiguous storage lays down: the cells must run in an unbroken row, so cell 0 has to be vacated for the new element and the 8 behind can only shuffle right one by one; deletion works the same way — dig one out of the middle, and everything behind shifts left to fill the hole. The further forward the insertion point, the more shifting; on average, one insertion or deletion in the middle costs O(n) element moves. Cheap at the tail, expensive at the head — these are the two faces of the same coin called "contiguous": it grants us O(1) random access and lovely cache locality, and it also fixes upon us the moving duty for operations in the middle.

So is there a structure where inserting in the middle makes nobody move? There is. The price is that finding the i-th element no longer lands in one step — we have to start from the head and ask our way along. That is the linked list, the next installment of this series.

## After the Move, Every Old Address Is Dead

There's one more way things can go wrong, and it's especially easy to miss when you're starting out. Look at this code:

```cpp
std::vector<int> v;
v.reserve(2);
v.push_back(41);
v.push_back(1);

int* p = &v[0];   // Save a pointer
v.push_back(99);  // The buffer is full, so this triggers reallocation
*p = 100;         // Write to the old address
```

Look at `p`: it points at the first cell of the old buffer. When the move happened, the old buffer had already been `delete`d, and from then on `p` points at a piece of memory that has been returned. The line `*p = 100` is undefined behavior: it may crash, it may look fine, or it may quietly write 100 into a cell the allocator has already re-let to somebody else, corrupting a completely unrelated object. Of those three endings the standard guarantees not a single one — and that is precisely what makes UB hateful: its favorite trick is to play innocent during testing and do damage after going live.

Let's catch the write with AddressSanitizer (`/fsanitize=address`):

```text
==18800==ERROR: AddressSanitizer: heap-use-after-free on address 0x123562da0010
WRITE of size 4 at 0x123562da0010 thread T0
```

`WRITE of size 4` is exactly the size of one `int` here, and the address is that slot in the old buffer. Without ASan, the program would probably appear to finish normally, leaving the error undetected. The same goes for references and iterators. Whether we hold a pointer like `&v[0]`, the reference returned by `v.front()`, or the iterator we're using in a loop, reallocation invalidates them all <RefLink :id="1" preview="cppreference, std::vector" />.

For a full table of which operations invalidate what, see [`Vector Deep Dive`](../03-vector-deep-dive.md). For instance, `reserve` within the current capacity invalidates nothing, and even `swap` leaves everything valid. Once you see why moving the buffer invalidates every old address, you won't have to memorize the table by rote.

This accident also has an online copy prepared — run it once and it will stick:

<OnlineCompilerDemo
  title="Dangling Pointer After Reallocation: Address Comparison Before and After the Move"
  source-path="code/examples/vol3/primer_01_dangling_pointer.cpp"
  description="First run it as-is: in the before/after lines, p and v.data() go from identical to different — the old pointer is dangling from that point on, yet the program most likely runs to completion. Then add -fsanitize=address in the run options and run again: ASan will catch this out-of-bounds write on the spot."
  allow-run
/>

## Add RAII, Templates, and Exception Safety to Get std::vector

Look at what we've built: a contiguous block on the heap, two counts (`size` and `cap`), and a policy of doubling capacity and moving the elements when the block fills up. That's the skeleton of `std::vector`. RAII puts the destructor in charge of freeing memory automatically so we don't leak it. Templates let us store types other than `int`. Exception safety addresses what happens if relocation fails halfway through, and whether the element's move constructor is `noexcept` can affect how fast relocation goes. We cover all three topics in this project. For the full implementation story, see [`Deep Dive into vector: Three Pointers, Reallocation, and Iterator Invalidation`](../03-vector-deep-dive.md) in this volume.

The primer's next stop is the linked list: a structure that never moves house, where the price of finding an element is asking for directions along the way. Contiguous versus scattered, random access versus sequential access — this one trade-off frames most of the questions you face when choosing a data structure. See you in the next piece.

<ReferenceCard title="References">
  <ReferenceItem
    :id="1"
    author="cppreference.com"
    title="std::vector"
    publisher="cppreference.com"
    chapter="The authoritative source for complexity guarantees and iterator invalidation rules"
    url="https://en.cppreference.com/w/cpp/container/vector"
  />
</ReferenceCard>
