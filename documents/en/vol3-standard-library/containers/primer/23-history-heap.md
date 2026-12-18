---
title: "Heap: Williams and Floyd's 1964"
description: "The history installment follows the heap mechanism: the heap and heapsort came out of the same year. Williams published Algorithm 232: Heapsort in June 1964, a min-heap standing in an array with no pointers, and half a year later Floyd used it to produce the in-place Algorithm 245: Treesort 3, giving a worst-case count of about 2n(log₂n−1) comparisons for the sort phase. Both originals were transcribed word for word from photos of lecture slides on an Aarhus University course page; the ACM pages could not be opened. The originals contain no big-O, linear heap building is a later attribution to Floyd, and how many hands each sentence passed through is marked in the text, paired with a minimal program that builds a heap both ways after the notation of the two originals and counts comparisons."
chapter: 7
order: 23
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
  - "Heap: A Complete Binary Tree in an Array"
  - "Binary Search Trees and AVL: Three Papers and Two Trees"
related:
  - "Why building a heap is linear, and why it still feeds on the cache"
  - "How to Choose: Wrapping Up with One Table"
cpp_standard: [11]
current_status:
  title: Polishing in progress
  detail: This is an early LLM-written draft, published to gather feedback
  variant: polishing
translation:
  source: documents/vol3-standard-library/containers/primer/23-history-heap.md
  source_hash: 707f14ea8b34c0daed5723dc82b8f038b041c7135a0aec361f1f7c22a5ca8718
  translated_at: '2026-12-18T08:40:00+00:00'
  engine: deepseek-flash
  token_count: 4270
---

# Heap: Williams and Floyd's 1964

A heap is about taking the current maximum. [Heap: A Complete Binary Tree in an Array](15-heap.md) finished with the array notation, sifting up and down, and the measured heap building, and left a sentence behind: the origin of Williams's 1964 paper would be told later — this is that article. Let's turn back and ask: who thought up the heap and heapsort in the same year, what did each of the two contribute, and why can a two-page algorithm note hold up a container in today's standard library. The answer lies in 1964, in two papers half a year apart, and the people are J. W. J. Williams and Robert W. Floyd.

## The Trouble Is Written in the First Paragraph

Williams's trouble, let's look for it in the first paragraph he wrote himself. The translation runs like this: these procedures are of the same family as TREESORT, but “avoid the use of pointers and so preserve storage space,” all the operations working on elements 1 to n of array A <RefLink :id="1" preview="Williams, 1964, CACM 7(6):347–348, first paragraph, photo copy" />. The trouble is one he says himself: pointers take up room. How tight memory was on machines of the day the original does not say, and the author will not supply a motive on his behalf. The definition of a heap stands up right after: elements are arranged the heap way, A[1] is always the smallest element in the heap, and the direction is the min-heap. The index formula in that arrangement sentence is faint in the photo copy, so only the meaning is given: every parent is no greater than its children — the reason is left to the open case at the end of the article. The family tree is in the first paragraph too: Floyd's Treesort (Alg. 113, 1962) and Kaupe's Treesort 1 and 2; Williams says his own set shares their ancestry, the difference being removing the pointers.

## Two Communications Half a Year Apart

The journal is the Algorithms section of Communications of the ACM, where one algorithm note is two or three pages of paper. Williams's is numbered 232, titled Heapsort, with the affiliation Elliott Bros. (London) Ltd.; the head of the original records receipt on 1 October 1963 and revision on 15 February 1964, and it was published in June 1964, volume 7, issue 6, pages 347 to 348. Volume, issue, and pages were checked field by field against ACM's own Crossref metadata. Floyd's is numbered 245, titled Treesort 3, with the affiliation Computer Associates, Inc. of Wakefield; the head of the original records two receipts, 22 June and 17 August 1964, and it was published in December of the same year, volume 7, issue 12, page 701. Let's look at how he describes the relation between the two; the original reads word for word “TREESORT 3 is a major revision of TREESORT … suggested by HEAPSORT” — Treesort 3 is a major revision of Treesort, the change suggested by heapsort. The difference he states more plainly, his words being “being an in-place sort” — in place. He gives expectations too, in two parts: one is “It is shorter and probably faster” — shorter, and probably faster; the other says “requiring fewer comparisons,” and he also writes “only one division,” the division used only once <RefLink :id="2" preview="Floyd, 1964, CACM 7(12):701, head of the original and first paragraph, photo copy" />. Same year, half a year apart: two paper documents connect like that.

## The Two Heaps Face Opposite Ways

Williams's heap is a min-heap, with the smallest element always at the root. The comment on Floyd's sort loop writes M[j÷2] ≥ M[j]: a parent is no smaller than its child, the direction completely reversed. Let's put the reversal back into the sort and see where it lands: the root holds the current largest element, and each pass swaps the root with the end. The note beside the original code reads word for word “M[i:n] is fully sorted” — after the swap, the tail of the array is fully sorted; the largest element sinks to the end one per pass, and the array sorts ascending in place. The heap-building order is in the code too: Floyd lets i run from n÷2 downward, sending each position's value toward the leaves.

One more naming point to warn you about. Floyd calls the move from the root toward the leaves siftup, a name against the direction; when you meet it elsewhere, do not take it literally as floating up toward the root. The sift-up in [Heap: A Complete Binary Tree in an Array](15-heap.md) is the action on insertion, whose direction really is upward; the two uses of the word do not carry over. The index notation is the same, though: both papers count from 1, a parent is j÷2, children are 2j and 2j+1; today's C++ indices count from 0, a parent is (i−1)/2 and children are 2i+1 and 2i+2, a shift of one, and the derivation was done in the article on heap mechanics.

## Williams's Own Family Tree: A Marriage

Williams also left words on the family tree, so let's translate his sentence. He says the tournament sort in Iverson's book is “a top to bottom method,” and the Treesort family is “a bottom to top method,” while HEAPSORT can be seen as “a marriage of these two methods” <RefLink :id="1" preview="Williams's positioning sentence after the first paragraph, photo copy" />. He names both sides: the tournament sort in Iverson's 1962 book on one side, Treesort on the other, and for his own storage layout and initialization he writes improved. The parts that fit on two pages he counted himself; you can match them one by one in the original.

## On Paper There Are Only Concrete Counts

Floyd's comment in the original gives a concrete count; transcribed word for word it is “requiring no more than 2×(2↑p−2)×(p−1), or approximately 2×n×(log₂(n)−1) comparisons and half as many exchanges in the worst case to sort n = 2↑p−1 items.” To sort n = 2 to the p minus one items, the worst case needs about 2n(log₂n−1) comparisons and half as many exchanges. We ask you to note which phase it describes: the count is for the sorting pass; the original has no big-O notation and gives no bound for heap building. Today's usual statement that heap building is linear cannot be found explicitly in the original; crediting it to Floyd rests on later attributions. Page 6 of Brodal's slides at Aarhus University reads Construction O(n) Floyd (1964), and the same page credits the O(log n) of Insert and ExtractMin to Williams — the page even misspells his surname as Willliams, with an extra l; we hand you the secondary source's typo as it stands <RefLink :id="3" preview="Brodal's slide 6, later attribution" />. There is more than one attribution: a 2016 heap-construction report from the University of Copenhagen converted Floyd's Algol program into C++ as a baseline for later implementations <RefLink :id="4" preview="Edelkamp–Elmasry–Katajainen, CPH STL Report 2016-2, secondhand" />. Williams's original comment likewise has no asymptotic bound; his own positioning is another sentence — the procedures can replace selection sort, sort the elements of an array, or pick the current minimum of any set, and new elements arriving now and then are no trouble. So the steadiest way to write it is that Floyd gave the heap-building code and later people verified it is linear; the derivation itself is left to the later article [Why building a heap is linear, and why it still feeds on the cache](29-linear-time-heapify.md).

## Weighing the Two Build Methods in Hand

With the history done, let's build both ways following the notation of the two originals; the program is at `code/examples/vol3/primer_23_hist_heapsort.cpp`. Indices count from 1, and the same ascending input, 1 to 100000, is used for both: on Williams's side, a min-heap is built by inserting one by one from an empty heap, counting comparisons on each insertion; on Floyd's side, a max-heap is built in his order from n÷2 down to 2, then the in-place sort runs to completion, verifying ascending order pair by pair:

```terminal
$ g++ -std=c++23 -O2 primer_23_hist_heapsort.cpp -o primer23
$ ./primer23
n = 100000, input 1..100000 ascending
Williams (Alg. 232) insert one by one, min-heap : 99999 comparisons
  A[1], the least element = 1
Floyd (Alg. 245) from n/2 down to 2, max-heap    : 199946 comparisons
  M[1] after build = 1
  (Floyd's build loop stops at i = 2, the root is repaired at the first sort step)
Floyd sort phase: 2912571 comparisons, ascending order: yes
  M[n] after sort = 100000
```

Let's read the fence line by line. Williams's side counts 99999, exactly n minus 1: ascending input is a friendly case for one-by-one insertion into a min-heap; each new element is larger than every element already in the heap, so it compares once with its parent and stops, spending nothing more. Floyd's side builds the heap with 199946 comparisons, the two numbers differing by a factor of about two. The build loop goes to 2 as in the original; the root is repaired only at the sort loop's first siftup, and the program prints the root value after building as it is, 1, without smoothing it over. If the direction is reversed and ascending input is inserted one by one into a max-heap, [Heap: A Complete Binary Tree in an Array](15-heap.md) measured the comparison count rising to 1.47 million: whether the input is ascending or scrambled affects the comparison count more than which build method is chosen. Floyd's sort loop ran 2912571 comparisons; at n = 100000, 2n(log₂n−1) works out to about 3.12 million, and 2.91 million sits inside it. The last two lines: ascending order: yes was verified pair by pair by the program, and M[n]'s 100000 is the last slot after sorting.

## From Algorithm Note to Standard Library

How far two pages of paper have come to today — the signposts are ready, and let's point at them one by one. An array plus index arithmetic became `std::make_heap`, `std::push_heap`, and `std::pop_heap` in `<algorithm>`. `std::priority_queue` wraps entering and leaving the heap as push and pop; the equivalent calls underneath were checked against cppreference in the article on heap mechanics. Usage details and how to swap the underlying container are collected in [Container Adapters: stack, queue, priority_queue](../09-container-adapters.md). We weighed the two 1964 build methods in this article; the price gap between building at once and inserting one by one, measured on this machine in the mechanics article, was a factor of ten, and the structure behind the difference is the same. The summary table for choosing a structure by scenario is in [How to Choose: Wrapping Up with One Table](16-how-to-choose.md).

The history ends here. From the next article on, this series changes its question: no longer asking who invented what, it uses measurements and original papers to take to the bottom the places where earlier articles only stated the phenomenon. The first is [Cache Lines, Prefetch, and Locality](24-cache-line-prefetch-locality.md), where the grounds for arrays being faster than linked lists come clear.

## What Wasn't Verified, Stated Plainly

We'll state the gaps plainly. First, the two ACM paper pages were blocked by anti-crawling, so the author could not open them; the first paragraphs, code, and comments of both originals were transcribed word for word from a photo copy of page 5 of a lecture slide set called IanFest 2013 on an Aarhus University course page. The primary text is one layer of photography removed; the index formula in Williams's sentence establishing the heap property is faint in the photo, so the body gives only the meaning and does not quote the formula. Second, whether Williams's original contains O(n log n) or any asymptotic bound was not verified. Third, Floyd's original has no explicit sentence saying heap building is linear; crediting linear heap building to him rests on later attributions, and the body marks it as an attribution. Two discrepancies in the bibliography we also record as they stand: NIST's Dictionary of Algorithms and Data Structures entry for heapsort gives Williams's pages as 7(6):378-348 <RefLink :id="5" preview="NIST dictionary heapsort entry, pages given as 378-348" />, while ACM's own Crossref gives 347-348, and the body cites pages from Crossref. The other is Floyd's title: Crossref records it as Treesort without the 3, while the head of the original says TREESORT 3, and the body takes the name from the head of the original.

<ReferenceCard title="References">
  <ReferenceItem
    :id="1"
    author="J. W. J. Williams"
    title="Algorithm 232: Heapsort"
    publisher="Communications of the ACM"
    :year="1964"
    chapter="7(6):347–348, June of the same year; volume, issue, and pages checked field by field against ACM Crossref metadata; the first paragraph and the marriage sentence transcribed word for word from a photo copy of page 5 of Brodal's slide set at Aarhus University; the ACM original page was blocked by anti-crawling and not opened"
    url="https://doi.org/10.1145/512274.3734138"
  />
  <ReferenceItem
    :id="2"
    author="Robert W. Floyd"
    title="Algorithm 245: Treesort 3"
    publisher="Communications of the ACM"
    :year="1964"
    chapter="7(12):701, December of the same year; the Crossref title is recorded as Treesort (no 3), while the head of the original says TREESORT 3 [M1]; the head of the original, the first paragraph, and the heap-building code were transcribed word for word from a photo copy of page 5 of Brodal's slides"
    url="https://doi.org/10.1145/355588.365103"
  />
  <ReferenceItem
    :id="3"
    author="Gerth Stølting Brodal"
    title="IanFest 2013 lecture slides"
    publisher="Aarhus University course page"
    :year="2013"
    chapter="page 5 photo copy reproduces both 1964 originals; the text layer of page 6 credits the O(log n) of Insert and ExtractMin to Williams and Construction O(n) to Floyd (1964); secondhand"
    url="https://cs.au.dk/~gerth/slides/ianfest13.pdf"
  />
  <ReferenceItem
    :id="4"
    author="Stefan Edelkamp, Amr Elmasry, Jyrki Katajainen"
    title="Heap-Construction Programs"
    publisher="CPH STL Report 2016-2, University of Copenhagen"
    :year="2016"
    chapter="Secondary: converts Floyd's 1964 Algol program into C++ as a baseline; only the historical citation is taken here, not the report's benchmark numbers"
    url="https://curis.ku.dk/ws/portalfiles/portal/178451788/doc.pdf"
  />
  <ReferenceItem
    :id="5"
    author="Paul E. Black (ed.)"
    title="heapsort, Dictionary of Algorithms and Data Structures"
    publisher="NIST"
    :year="2026"
    chapter="2026 is the year accessed; the entry gives Williams's pages as 7(6):378-348, conflicting with ACM Crossref's 347-348; the body cites pages from Crossref"
    url="https://www.nist.gov/dads/HTML/heapSort.html"
  />
</ReferenceCard>

We'll be upfront with you. The text of both 1964 originals was transcribed word for word from photo copies of university course slides, a layer of photography removed; the ACM original pages could not be opened; the Crossref bibliographic fields are primary records; Brodal's slides and the Copenhagen report are marked secondhand; the author opened and read the NIST entry page, and the page-number typo is recorded as it stands. Whether Williams's original has an asymptotic bound and whether Floyd's original has an explicit linear-heap-building sentence were not verified; the body records them as gaps, and the formula was only explained, not quoted.
