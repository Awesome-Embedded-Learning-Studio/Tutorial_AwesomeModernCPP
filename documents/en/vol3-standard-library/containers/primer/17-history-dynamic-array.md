---
title: "Resizable Arrays and the Origin of Amortization"
description: "The previous group of articles spread out what each structure looks like now; this group turns back to where it came from: a program needs a table whose size is only known at run time and that still has to keep growing; ALGOL 68 opened the door at the language level with flexible names, C's realloc handed growth to the allocator, Stepanov's HP STL took a factor of 2, MSVC picked 1.5, folly's documentation gave an argument from the golden ratio, and Tarjan in 1985 fixed the word amortized into computational complexity. Every statement comes from a source checked one by one, paired with a minimal reproduction that compares the total moves of the two factors."
chapter: 7
order: 17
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
  - "Dynamic Arrays: A Block of Memory That Moves House"
related:
  - "Hash Functions: Turning a Key into an Index"
  - "Load Factor and Rehash"
cpp_standard: [11]
current_status:
  title: Polishing in progress
  detail: This is an early LLM-written draft, published to gather feedback
  variant: polishing
translation:
  source: documents/vol3-standard-library/containers/primer/17-history-dynamic-array.md
  source_hash: 95690130227d99bd1e6b6554c61d53a867681ff8c83234a79bc21cf822e76fd2
  translated_at: '2026-12-18T08:40:00+00:00'
  engine: deepseek-flash
  token_count: 3820
---

# Resizable Arrays and the Origin of Amortization

[How to Choose: Wrapping Up with One Table](16-how-to-choose.md) brought the fifteen mechanism articles to a close; origins are another thread, and we start it here. The opening article, [Dynamic Arrays: A Block of Memory That Moves House](01-dynamic-array.md), taught us that when the table is full we swap to a larger one and double the capacity, which is why `push_back` can promise amortized constant time. This article turns back and asks the questions one by one: who started arrays growing while the program runs, who fixed the word amortized, and why some libraries double while others multiply by only 1.5.

## How Big the Table Needs to Be Is Only Known at Run Time

Put the trouble back on a machine from decades ago. Memory held only a few thousand words in total; write a table-lookup program, and how many entries the table has to hold has no answer at compile time — the data only appears once the user types it in or the paper tape is read. Size it too small and the table overflows and the program dies outright; size it too large and the machine cannot fit it. The people of that time lacked one basic capability: letting a block of memory that stores data grow by itself while the program runs.

Today we are so used to this that one `push_back` on `std::vector` settles it. Behind it sit three layers of answers — one at the language level, one at the mechanism level, one at the standard-library level — while the price of amortization had to wait for theory to catch up.

## ALGOL 68 Opens the Door at the Language Level

The language level gives its answer in ALGOL 68. Its Revised Report, published in 1976, reserves a special term for a class of names: flexible <RefLink :id="1" preview="ALGOL 68 Revised Report, section 2.1.3.3.f" />. Let's translate what section 2.1.3.3.f says: a multiple value whose mode is 'MODE' can be denoted by a flexible name; a flexible name must allow array values with different bounds to be assigned to it, whereas a fixed name may rely on its bounds staying unchanged over the lifetime of that name. The report adds a sober remark too: flexibility is a property of the name, and the underlying multiple value is the same value in both cases. Look at the clause once more: how long the array is is decided at run time. ALGOL 68 attaches this capability to the name and states semantics; it does not say how the memory underneath is moved — moving is the next layer's business.

## realloc Hands Growth to the Allocator

The mechanism level's answer is in C. The malloc(III) page of the UNIX Seventh Edition manual (1979) states realloc's semantics <RefLink :id="2" preview="UNIX V7 manual, malloc(III), the realloc entry" />, and let's render the original: “Realloc changes the size of the block pointed to by ptr to size bytes, returning a pointer to the (possibly moved) block.” Change the size and the old address no longer counts; those words “possibly moved” are where the entire cost lies — the elements have to be moved into the new block one by one. A C programmer with realloc and one count variable can rub together a table that grows on its own. `std::vector` does the same thing internally, only wrapping the count and the move into a class; the three-pointer sketch in [Dynamic Arrays: A Block of Memory That Moves House](01-dynamic-array.md) is exactly that.

## Stepanov's First STL Used 2x

The standard-library layer's answer comes from Alexander Stepanov, the principal designer of the Standard Template Library (STL, the one that later went into the C++ standard library). We found an account in the documentation the folly library wrote for its own FBVector; when the document opens the topic of memory handling it says: <RefLink :id="3" preview="folly documentation, FBVector.md, the Memory Handling section" /> “Stepanov's original HP implementation used a growth factor of 2 — that is, whenever `push_back` found there was no room, it doubled the current capacity.” The HP implementation is the version of STL he worked on at Hewlett-Packard Laboratories at the time; the factor of 2 came out of there.

The factor of 2 traveled with the STL into various implementations. On this machine, libstdc++ (the g++ 16.2.1 headers; the author read `/usr/include/c++/16/bits/stl_vector.h` and `bits/vector.tcc` directly) has no comment that says “double”; the factor hides in the formula <RefLink :id="6" preview="the _M_check_len in libstdc++'s stl_vector.h, g++ 16.2.1 on this machine" />: the new capacity equals `size() + std::max(size(), n)`. For a single-element append n is 1, so what the parentheses return is size itself, and the two terms add up to exactly twice the old capacity. When many elements are stuffed in at once, the formula takes size plus n — demand rules.

## MSVC Chose 1.5, and folly Supplied the Golden-Ratio Argument

Another one did not follow. MSVC is Microsoft's Visual C++, and its standard-library implementation is the microsoft/STL repository; the growth formula in the repository's vector header is `_Oldcapacity + _Oldcapacity / 2`, old capacity plus half the old capacity <RefLink :id="7" preview="the _Calculate_growth in microsoft/STL's stl/inc/vector" />. Next, let's look at the arithmetic the folly documentation gives: when you double, each newly requested block is larger than all the old blocks put together, so vector can only crawl forward through memory, and a freed block can never be used again. As long as the growth factor is smaller than the golden ratio φ (about 1.618), the free blocks that accumulate will sooner or later fit the next new request, and the allocator can hand the old blocks out again. The document counts the steps by this formula: with a factor of 1.5, the fifth expansion is the first to succeed at reuse, 1.45 at the fourth, 1.3 at the third.

The author wants to add a caution and not overstate it. The document itself notes that this argument assumes the freed blocks are adjacent and can be coalesced; real allocators each have their own temperament. folly's own fbvector does not use 1.5 all the way either — below 4096 bytes it doubles as before, 1.5 is used only up to 128 KiB, and above that it returns to doubling. The factor is a parameter worked out by trade-offs, with the number of moves pulling from one end and memory reuse from the other. In this volume's [Deep Dive into vector: Three Pointers, Reallocation, and Iterator Invalidation](../03-vector-deep-dive.md) there is a comparative derivation that works out the price of both paths for you.

## CPython Chose a Small Over-Allocation

Beyond factors there is a third path. The growth code CPython writes for list has a comment beside it that spells out the reason <RefLink :id="5" preview="CPython repository, Objects/listobject.c, the comment and formula in list_resize" />, and the author renders it: “The over-allocation is proportional to the size of the list, leaving room for further growth. It is a mild over-allocation, but that small margin is what keeps a long run of appends at linear amortized time even when the system realloc is sluggish. The growth sequence is 0, 4, 8, 16, 24, 32, 40, 52, 64, 76, ...” The formula is the new size plus one eighth of it plus 6, rounded up to a multiple of 4. Python's list does not double; each time it adds only about 12.5 percent plus a few slots, holding amortized time down through frequent small over-allocations. The word amortized in that comment hands the thread straight to the next section.

## The Word “Amortized” Was Settled in 1985

Every article before this one used amortized; the word has a formal source. Robert Endre Tarjan published Amortized Computational Complexity in SIAM Journal on Algebraic and Discrete Methods in 1985, and the opening of the paper explains where the word comes from <RefLink :id="4" preview="Tarjan, Amortized Computational Complexity, 1985, page 306, section 1" />: “Webster's dictionary defines amortize as setting aside money over time to gradually settle a debt. We bring the word into computational complexity to mean averaged over time — more precisely, taking the times of the individual operations in a sequence and averaging them over the whole sequence.”

His reason is recorded as well: many uses of data structures execute a whole sequence of operations rather than a single one, and what matters is the total time of the sequence; adding up the worst cases item by item is often far too pessimistic. The doubling array is the specimen for this observation — most appends are cheap, one at a capacity boundary is occasionally expensive, and when that expensive one is spread back out, each remains constant. The derivation itself was done in [Dynamic Arrays: A Block of Memory That Moves House](01-dynamic-array.md); here we only claim the word's source. Later, [Load Factor and Rehash](11-load-factor-and-rehash.md) on hash tables also uses this algorithm when measuring the price of rehashing.

## Weighing the Two Factors

The origin story is told; now let's run a minimal reproduction, a program at `code/examples/vol3/primer_17_hist_growth.cpp`. It does two things: it appends 16 numbers in a row and prints this machine's real libstdc++ capacity sequence, then counts how many elements get moved over 100,000 appends under each of the factors 2 and 1.5:

```terminal
$ g++ -std=c++23 -O2 primer_17_hist_growth.cpp -o primer17
$ ./primer17
libstdc++ capacity sequence: 1 2 4 8 16
n = 100000
factor 2.0 : moved = 131071
factor 1.5 : moved = 276521
```

Let's read the block: the capacity sequence reproduces the formula one for one, starting at 1 and doubling each time. The two lines of total moves show the price 1.5 has to pay — at 100,000 elements it moves a bit more than twice as many, and what it buys is the block reuse from the fifth expansion onward that the folly document describes. Both sets of numbers are out in the open; implementers choose according to their own allocator's temperament.

## Who Came First: We Didn't Find Out

The clues are laid out up to here, and there is one gap the author admits honestly. Both ALGOL 68's flexible names and C's realloc let an array grow while the program runs, and the author read both original texts; but which appeared first, and whether earlier table-processing languages had a similar mechanism, the evidence at hand cannot support a judgment. No assertion here — when you read a version where someone swears by one answer, you can ask for the source.

Looking back over the whole line, the three layers of answers each sit in place: the language gives semantics, the allocator gives the mechanism, the standard library picks the factor, and Tarjan gave us the word for pricing it. An array solves access by position; some jobs call for following the next node along, and the linked list was born for that. Its origin goes back to 1955, and we continue in [Linked Lists: List Processing from 1955 to 1956](18-history-linked-list.md).

<ReferenceCard title="References">
  <ReferenceItem
    :id="1"
    author="IFIP WG 2.1"
    title="Revised Report on the Algorithmic Language ALGOL 68"
    publisher="IFIP"
    :year="1976"
    chapter="Section 2.1.3.3.f, the definition of flexible names (Kloke's HTML transcription, corrected edition)"
    url="https://algol68genie.nl/en/blog/revised-report-algol-68-html/"
  />
  <ReferenceItem
    :id="2"
    author="UNIX Seventh Edition Manual"
    title="malloc(III): main memory allocator"
    publisher="Bell Laboratories"
    :year="1979"
    chapter="the semantics of realloc, the DESCRIPTION section"
    url="https://www.tuhs.org/cgi-bin/utree.pl?file=V7/usr/man/man3/malloc.3"
  />
  <ReferenceItem
    :id="3"
    author="Facebook, Inc."
    title="FBVector.md, Memory Handling"
    publisher="facebook/folly repository documentation"
    :year="2026"
    chapter="the factor of 2 in Stepanov's HP implementation and the memory-reuse argument below the golden ratio"
    url="https://github.com/facebook/folly/blob/main/folly/docs/FBVector.md"
  />
  <ReferenceItem
    :id="4"
    author="Robert Endre Tarjan"
    title="Amortized Computational Complexity"
    publisher="SIAM Journal on Algebraic and Discrete Methods"
    :year="1985"
    chapter="6(2):306–318, page 306, section 1 (the original paper, mirrored on a Duke course page)"
    url="http://www.cs.duke.edu/courses/fall11/cps234/reading/Tarjan85_AmortizedComplexity.pdf"
  />
  <ReferenceItem
    :id="5"
    author="Python Software Foundation"
    title="the growth comment and formula in listobject.c"
    publisher="python/cpython repository"
    :year="2026"
    chapter="the list_resize slow path, the over-allocation ratio, and the growth sequence"
    url="https://github.com/python/cpython/blob/main/Objects/listobject.c"
  />
  <ReferenceItem
    :id="6"
    author="GNU libstdc++"
    title="stl_vector.h and vector.tcc"
    publisher="GNU GCC"
    :year="2026"
    chapter="the capacity formula in _M_check_len, checked word for word in the g++ 16.2.1 headers on this machine"
    url="https://github.com/gcc-mirror/gcc/blob/master/libstdc++-v3/include/bits/stl_vector.h"
  />
  <ReferenceItem
    :id="7"
    author="Microsoft STL Team"
    title="_Calculate_growth in the vector header"
    publisher="microsoft/STL repository"
    :year="2026"
    chapter="the 1.5 growth formula, main branch"
    url="https://github.com/microsoft/STL/blob/main/stl/inc/vector"
  />
</ReferenceCard>

Of the seven sources in this article — the ALGOL 68 clause, the realloc manual page, Tarjan's paper, the folly documentation, the CPython comment, the libstdc++ headers, and the MSVC headers — the author read the verbatim originals of each, with no secondhand relay. The open question (who came first) is treated as unverified, and the body says so.
