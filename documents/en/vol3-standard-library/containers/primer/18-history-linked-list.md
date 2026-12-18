---
title: "Linked Lists: List Processing from 1955 to 1956"
description: "The history articles opened with how arrays grow, and this one turns back to linked lists: at the end of 1954 Newell, Shaw, and Simon began working together, and to handle symbolic structures whose size and shape could not be predicted in advance, they organized memory with list structures in 1955 while designing the IPL language for the Logic Theory Machine at RAND. IPL-II took shape at the end of 1955 and ran on the Johnniac in early 1956. The evidence comes from the participants' 1984 letter, RAND report P-954, and McCarthy's 1960 paper; Knuth's note is quoted at second hand, paired with a minimal program that builds list-processing primitives in the IPL spirit."
chapter: 7
order: 18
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
  - "Nodes and Pointers: Tear Out Contiguity"
  - "Resizable Arrays and the Origin of Amortization"
related:
  - "Insertion and Deletion Only Rewire Pointers"
  - "The History of Stacks and Queues"
cpp_standard: [11]
current_status:
  title: Polishing in progress
  detail: This is an early LLM-written draft, published to gather feedback
  variant: polishing
translation:
  source: documents/vol3-standard-library/containers/primer/18-history-linked-list.md
  source_hash: 39b7c030958b4bcf5af485dd9bd7594eefb7276f9c65bc146a6cf48b063e44cf
  translated_at: '2026-12-18T08:40:00+00:00'
  engine: deepseek-flash
  token_count: 3696
---

# Linked Lists: List Processing from 1955 to 1956

[Resizable Arrays and the Origin of Amortization](17-history-dynamic-array.md) finished the story of how arrays grow. The origin of linked lists is another line, and it goes back to the mid-1950s. In [Nodes and Pointers: Tear Out Contiguity](02-node-and-pointer.md) we already met the parts of a linked list — nodes, `next`, `head` — and took them as a ready-made method. This article turns back to ask where putting data into scattered nodes and stringing them together with pointers came from, who did it, and what trouble forced it. The answer lies in 1955 and 1956, in the hands of three people at RAND.

## Size and Shape Are Only Known Once It Runs

Let's put the trouble back on the machines of that era. The later programs of Herbert Simon and Allen Newell ran on a computer called the Johnniac; McCarthy's 1960 paper was done on the IBM 704. The symbolic structures their programs had to handle were large and complex, and whoever wrote the program had no confidence about how much memory it would take or what shape it would grow into.

Let's look at how the participants themselves told it. When Simon and Newell wrote a letter in 1984 looking back at that work, they stated the difficulty plainly <RefLink :id="1" preview="Simon and Newell's letter to Cuthbert Hurd dated 4 May 1984, the participants' recollection" />. They decided that a language had to be designed that could handle large and complex symbolic structures, and their words were “size and configuration would be extremely difficult to predict in advance” — size and shape would be very hard to predict in advance — followed by “would have to be modified during run time,” meaning it would have to be modified while the program runs.

Let's take the two difficulties apart and weigh them. If it cannot be predicted in advance, fixed-size cells cannot hold it, and no one can answer how much room to reserve at compile time. If it still has to change at run time, the structure grows and shrinks from moment to moment, and in contiguous memory every change means moving most of the structure to a new home — the trouble of shifting right by one slot in [Dynamic Arrays: A Block of Memory That Moves House](01-dynamic-array.md) is exactly that. Caught between the two ends, only one road is left: do not put the data in one whole block of memory.

## Three People at RAND and a Language Called IPL

The ones who did it were Newell, J. C. Shaw, and Simon. The 1984 letter records the timeline: at the end of 1954 the three began working together on complex information processing; the original goal was to teach a program to play chess, and in the autumn of 1955 the goal changed to writing a program that could prove theorems in the propositional calculus of Principia Mathematica <RefLink :id="1" preview="Simon and Newell's letter to Cuthbert Hurd dated 4 May 1984" />. The letter also writes down their solution, their words being “to organize memory in terms of list structures and to construct a language designed to operate on lists” — organize memory with list structures, then design a language meant to operate on lists. By the end of 1955 the first list-processing language, IPL-II, had taken shape. The language went through several versions later; IPL-II was the first to take shape, and IPL-V was the version the Logic Theory Machine program later used. In early 1956 it was running on the Johnniac, and the theorem-proving program was written in it. We write the years as 1955 to 1956 per the letter; recording a single year would get it wrong.

Jeff Shrager later did some code archaeology and, in his paper “Executable Archaeology,” drew up a list of what IPL had: list operations, dynamic memory allocation, symbols as first-class objects, recursion, and higher-order functions <RefLink :id="3" preview="Shrager, Executable Archaeology, arXiv:2603.13514, secondhand retelling" />. The author wants to add one caution: this is a retelling, and the person who wrote the archaeology paper was not there; but the first item on the list matches the participants' own letter — both are talking about the same thing.

## The Requirements P-954 Set for a List

Design documents are harder than recollection. Newell and Shaw's January 1957 RAND report Programming the Logic Theory Machine (numbered P-954) lays down several explicit requirements for a list <RefLink :id="2" preview="Newell and Shaw, Programming the Logic Theory Machine, RAND P-954, 1957" />. The author translates the words from the scan one by one: a list may contain lists — lists of lists, lists of lists of lists, all of it. At any time and in any way, adding, deleting, inserting, and rearranging data in a list should be possible, for instance both at the head and at the tail. The same piece of data should be able to appear in arbitrarily many lists at once.

Let's say a bit more about the second one. That adding at the head and at the tail must both work was written into the requirements in 1957, and today it lands on `push_front` and `push_back` of `std::list`. Why head insertion is cheap was worked out from timing data in [Insertion and Deletion Only Rewire Pointers](03-linked-list-insert-erase.md): only two slips change, no old node moves.

Let's look at the third one. The same piece of data sitting on several lists at once relies exactly on nodes scattered across the heap, each carrying its own slip; nothing needs to be copied, the slips just point over. The parts model you built in [Nodes and Pointers: Tear Out Contiguity](02-node-and-pointer.md) satisfies it by nature.

P-954 has one more requirement for recursion, saying that processes should be implicitly definable, for example by recursion. This shows us the place of the linked list in IPL: it sits lower than a data structure. The author relays the archaeology paper's account that in the IPL-V system even the stack mechanism for pushing and popping was itself built from linked lists <RefLink :id="3" preview="Shrager, Executable Archaeology, arXiv:2603.13514, secondhand retelling" />. On that account, the linked list is a layer below the stack in IPL.

## McCarthy Picked It Up in 1960

In 1960 the line passed to another person; let's follow it further. John McCarthy published Recursive Functions of Symbolic Expressions and Their Computation by Machine, Part I in Communications of the ACM, volume 3, issue 4, pages 184 to 195 <RefLink :id="4" preview="McCarthy, 1960, CACM 3(4):184–195" />. When the paper describes how symbolic expressions (called S-expressions in the paper) are represented on the IBM 704, he says outright that he uses “list structures similar to those used by Newell, Shaw and Simon” — list structures similar to those used by Newell, Shaw, and Simon. This is the participants themselves acknowledging the lineage, harder than any later summary.

Let's look at cons as he defines it. cons joins two things into an ordered pair; car takes the first half and cdr the second, and the paper gives identities such as `car [cons [x; y]] = x`. Ordered pairs chained one after another are a linked list: the cons cell put on a mathematical coat, with a node plus a slip still inside. Lisp starts here, and the linked list went along into nearly every later book on symbol processing.

## Knuth's Note, Quoted at Second Hand

Written summaries exist too. Knuth wrote The Art of Computer Programming; what we want to cite is section 2.6 of volume 1, where the author writes specifically about history and bibliography. The note says that linked-memory techniques were really born in the work of Newell, Shaw, and Simon, which is to say when they began using machines to study heuristic problem solving <RefLink :id="5" preview="Knuth, TAOCP Vol. 1, §2.6, transcribed via Stack Exchange, secondhand" />. We have to state the provenance of that sentence: the author did not open the book page; the excerpt comes from a transcription of the book page's text on Computer Science Stack Exchange, at pages 457 to 458 in the third edition. The same transcription also mentions an earlier event: the modern form of the linked list is said to first appear in 1953, in Peter Luhn's chained hash table on the IBM 701. One says it was born in three people's work, the other says the modern form came earlier. How to reconcile the two, the author has not read the book page and cannot decide; they are put before you as they stand.

## Building a Minimal Set of Primitives Ourselves

With the history done, let's build a minimal set of list-processing primitives in the IPL spirit, so that the two P-954 requirements about adding data and sharing data are in hand. The program is at `code/examples/vol3/primer_18_hist_ipl.cpp`; `cons` makes a cell, taking the head and the tail are one line each, concatenation rewrites the last cell's slip, and at the end it checks that the same piece of data sits on two lists at once:

```terminal
$ g++ -std=c++23 -O2 primer_18_hist_ipl.cpp -o primer18
$ ./primer18
ab: A B
head(ab) = A
tail(ab): B
ab + C: A B C
z: Z A B C
ab unchanged: A B C
```

Let's read the fence through. The first three lines make the list and take the head and the tail: taking the head of the list (A B) gives A, taking the tail leaves (B). The fourth line concatenates, attaching C to the tail of ab; one slip is rewritten and every other cell stays where it was. The last two lines are live specimens of the requirements P-954 set: the new list z has Z as its head, and its slip points directly at ab's first cell, with not one of the three cells of (A B C) copied — the two lists share them — and ab itself still traversable as before. The six lines of output walk through the two requirements, adding data and sharing data, written on paper in 1957.

## The Naming Open Case

There is one more gap to state plainly. RAND documents from the mid-1950s say lists and list structures throughout; Simon and Newell's letter also organizes memory with list structures, while today's term linked list became current only later. As for who first wrote the words linked list and in what year, none of the material the author checked gives a name and a year; here we treat it as an open case and make no claim. When you read someone insisting on an inventor of the term, you can ask for the source.

Looking back, IPL's list structure and today's `std::list` of nodes plus pointers are two spellings of the same idea. That is the author's judgment, and the price of the mechanism itself was already worked out in [Insertion and Deletion Only Rewire Pointers](03-linked-list-insert-erase.md). Linked lists govern following the next one along; another kind of work cares only about what came in last going out first, and the origin of stacks and queues is another line; we continue in [The History of Stacks and Queues](19-history-stack-queue.md).

<ReferenceCard title="References">
  <ReferenceItem
    :id="1"
    author="Herbert A. Simon, Allen Newell"
    title="Information Processing Language V on the IBM 650"
    publisher="Stanford University Libraries, Stanford Stacks"
    :year="1984"
    chapter="letter to Cuthbert Hurd dated 4 May 1984 and the accompanying article, the participants' recollection"
    url="https://stacks.stanford.edu/file/druid:cr262jy3502/cr262jy3502.pdf"
  />
  <ReferenceItem
    :id="2"
    author="Allen Newell, J. C. Shaw"
    title="Programming the Logic Theory Machine"
    publisher="RAND Corporation"
    :year="1957"
    chapter="report P-954, 11 January, requirements on lists and processes (bitsavers scan)"
    url="https://www.bitsavers.org/pdf/rand/ipl/P-954_Programming_The_Logic_Theory_Machine_Jan57.pdf"
  />
  <ReferenceItem
    :id="3"
    author="Jeff Shrager"
    title="Executable Archaeology: Reanimating the Logic Theorist from its IPL-V Source"
    publisher="arXiv"
    :year="2026"
    chapter="arXiv:2603.13514, secondhand retelling, IPL capability list and IPL-V's stack implementation"
    url="https://arxiv.org/abs/2603.13514"
  />
  <ReferenceItem
    :id="4"
    author="John McCarthy"
    title="Recursive Functions of Symbolic Expressions and Their Computation by Machine, Part I"
    publisher="Communications of the ACM"
    :year="1960"
    chapter="3(4):184–195 (reformatted on the author's own Stanford page; volume, issue, and pages checked field by field against Crossref DOI metadata)"
    url="https://www-formal.stanford.edu/jmc/recursive.pdf"
  />
  <ReferenceItem
    :id="5"
    author="Donald E. Knuth"
    title="The Art of Computer Programming, Volume 1: Fundamental Algorithms"
    publisher="Addison-Wesley"
    :year="1997"
    chapter="3rd ed., §2.6, pp. 457–458; secondhand from Computer Science Stack Exchange's transcription of the book page"
    url="https://cs.stackexchange.com/questions/108958/the-origin-of-list-data-structure"
  />
</ReferenceCard>

Of this article's five sources, the author read the 1984 letter, the P-954 report, and McCarthy's paper firsthand; the arXiv archaeology paper is a retelling; for Knuth's note the book was not even opened, only the Stack Exchange transcription was used. Every retelling is marked as such in the text. The origin of the term is recorded as an open case, without pretending to have an answer.
