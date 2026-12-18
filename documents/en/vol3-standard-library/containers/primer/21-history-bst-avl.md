---
title: "Binary Search Trees and AVL: Three Papers and Two Trees"
description: "This history piece follows the rotation article: the insertion method for binary search trees first appeared in three papers from 1960 to 1962, published by Windley, by Booth and Colin, and by Hibbard; Knuth's verdict is 'seems to have', apparently independent of one another. Balance had to wait until 1962, when Adelson-Velskii and Landis published a short Russian note in the Reports of the USSR Academy of Sciences; it opens by claiming that search and insertion take only C·lg N actions, and it also gives a bound on tree height. The Russian original was checked in full from the primary source; for the three BST papers only the bibliographic records and Knuth's retelling were checked. Each sentence's source status is marked in the text, along with a minimal reproduction that checks the height bound."
chapter: 7
order: 21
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
  - "Binary Search Trees: Why Ordering Grows on a Tree"
  - "Rotations: Straightening a Lopsided Tree"
related:
  - "Red-Black Trees and B-Trees: Bayer's Two Papers"
  - "AVL or Red-Black Trees"
cpp_standard: [11]
current_status:
  title: Polishing in progress
  detail: This is an early LLM-written draft, published to gather feedback
  variant: polishing
translation:
  source: documents/vol3-standard-library/containers/primer/21-history-bst-avl.md
  source_hash: 2ef3f3ce6e242bb84ad34d3079cb9329c12dcdb59f197945970d69e09a87b3e2
  translated_at: '2026-12-18T08:40:00+00:00'
  engine: deepseek-flash
  token_count: 4253
---

# Binary Search Trees and AVL: Three Papers and Two Trees

[Rotations: Straightening a Lopsided Tree](13-rotation-avl.md) compressed a thousand nodes from a thousand levels down to ten, and when it covered AVL it noted that AVL's origins have a separate article, which is this one. We planted a tree in [Binary Search Trees: Why Ordering Grows on a Tree](12-binary-search-tree.md) and rotated one in the rotation article, and neither asked the question this piece asks: who published the idea of growing data into a tree to search it, and who added the constraint that the tree must not lean, rotating it back when it does. The answers fall in a few papers from 1960 to 1962; this article lays them out by year and marks, sentence by sentence, how directly each claim was checked.

## The Trouble Starts with Insertion

Let's state the trouble in its most general form. A batch of data has to be searched by order and keep taking new entries. Give it a sorted array and searching is fast, binary search gets there in a few steps, but inserting one entry in the middle means shifting everything after it by one slot. Switch to an unsorted linear list and insertion is easy while searching falls back to comparing from one end to the other. The two ends don't meet, and the people doing retrieval and sorting in those years all had this problem weighing on them. When Knuth counts this stretch of history in his book, the very first thing he says is that tree search methods were discovered independently by several people in the 1950s, in these words: “The tree search methods of this section were discovered independently by several people during the 1950s”; we copy it to you without changing a character <RefLink :id="1" preview="Knuth, TAOCP Vol.3 §6.2.2 p.446 historical note, scanned book page" />. So many people thought of trees all at once, which shows the one stuck wasn't any single person.

How the tree resolves the mismatch between the two ends was covered in [Binary Search Trees: Why Ordering Grows on a Tree](12-binary-search-tree.md): keys smaller on the left and larger on the right set up the structure; inserting a key walks down the tree once and hangs it in an empty spot, and both search and insertion travel with the tree's height. The trouble that remained we measured: the height is at the mercy of insertion order, and the thousand-level chain measured in the mechanism article is the evidence, repeated at the start of the rotation article.

## The Groups Knuth Counted

There is a ready-made framework in the written record. Knuth wrote The Art of Computer Programming, and at the end of section 6.2.2 of volume 3 there is a historical note; we translate the words from the scan for you a layer at a time <RefLink :id="1" preview="Knuth, TAOCP Vol.3 §6.2.2 p.446 historical note, scanned book page" />. He says an unpublished memorandum by A. I. Durney from August 1952 already sketched a prototype of tree insertion; earlier still there is D. J. Wheeler's multiway variant; binary-form insertion comes from C. M. Berners-Lee, in The Computer Journal, volume 2, 1959, page 5. The earliest published descriptions fall in three papers, and we copy out the journals and volumes: Windley in The Computer Journal, volume 3, 1960, pages 84 to 88; Booth and Colin in Information and Control, volume 3, 1960, pages 327 to 334; Hibbard in Journal of the ACM, volume 9, 1962, pages 13 to 28.

One note from the author about names. The scan spells the author of the 1952 memorandum as Durney, while other sources commonly spell it Dumey, a difference of one letter. [Hashing: Luhn's 1953 Memo](20-history-hashing.md) ran into the same person and the same contradiction, and we follow the treatment decided there: record both spellings as they are, and when the main text uses the more widely circulated spelling, note the variant.

We also want to hand you Knuth's own tone. He says these people “seems to have developed the method independently of the others”, seemingly coming up with the same method independently of one another. Even after checking the historical record he kept a seems; when you read someone else turning this statement into a settled conclusion, you can ask what it's based on.

## Three Papers, Three Emphases

We copy the three titles from Crossref metadata. Windley's is Trees, Forests and Rearranging, in The Computer Journal <RefLink :id="2" preview="Windley, 1960, The Computer Journal 3(2):84–88, Crossref metadata checked field by field" />. Booth and Colin's is On the Efficiency of a New Method of Dictionary Construction, in Information and Control <RefLink :id="3" preview="Booth and Colin, 1960, Information and Control 3(4):327–334, Crossref metadata checked field by field" />. Hibbard's has the longest title, Some Combinatorial Properties of Certain Trees With Applications to Searching and Sorting, in Journal of the ACM <RefLink :id="4" preview="Hibbard, 1962, Journal of the ACM 9(1):13–28, Crossref metadata checked field by field" />. Set the titles side by side and you can see none of the three titles lands on any particular data structure.

Knuth also adds a verdict on the three, which we translate for you: each derives the average number of comparisons by a different method. He then counts each paper's emphasis: Windley discusses in detail using tree insertion for sorting, Booth and Colin discuss the effect of pre-loading the first 2ⁿ−1 elements (two to the n minus one) into a perfectly balanced tree, and Hibbard proposes the idea of deletion and connects the analysis of tree insertion to quicksort. Of the three, only Hibbard's appeared late, in 1962, the same year as the AVL paper.

One thing to spell out. On Knuth's account all three are the earliest published descriptions of tree insertion, while balance is another paper's business: two groups of people, two trees, with the years close together, so we record the two groups separately.

## Those Four Pages in the Reports of the USSR Academy of Sciences

Balance enters in Moscow. In 1962 G. M. Adelson-Velskii and E. M. Landis published a four-page note in the Reports of the USSR Academy of Sciences (Doklady Akademii Nauk SSSR), volume 146, issue 2, pages 263 to 266. The Russian title is Один алгоритм организации информации, literally “an algorithm for organizing information” <RefLink :id="5" preview="Adelson-Velskii and Landis, 1962, Dokl. Akad. Nauk SSSR 146(2):263–266, full text on mathnet.ru" />. The paper's first page gives the submission date as April 17, 1962, recommended by Academician Петровский, and that date is more precise than the journal issue gives. The English translation is in Soviet Mathematics Doklady, volume 3, pages 1259 to 1263, translator Myron J. Ricci. The author read the translation's provenance in two independent places, NIST's algorithm dictionary and a page of Knuth's book, and the two agree; the translation's pages themselves could not be obtained, so they are recorded as second-hand <RefLink :id="6" preview="NIST Dictionary of Algorithms and Data Structures, AVL tree entry, second-hand" />.

The tree's name has a source too. NIST's dictionary entry says the name comes from the two inventors, Adelson-Velskii and Landis. That is a second-hand statement: the author checked the dictionary's wording, but whether the inventors themselves ever used the name in their own papers we have no evidence for, and we won't put words in their mouths.

## The Paper Says It in Its Opening Lines

The weight of the note shows up in its first sentence. The author read the Russian original in full from the PDF archived at mathnet.ru, which has a text layer. The opening joins the two operations search (поиск) and insertion (занесение) in one place, and we quote the wording verbatim: «за С lg N действий»; translated, both operations take only on the order of C·lg N actions, and later in the sentence it gives the meaning of N: N is the number of elements already in the table. Putting search and insertion under one promise is a direct answer to the mismatch problem the article opened with.

The paper also puts the definition of balance in black and white, and we copy its closing words from the original: «не более чем на единицу», “by no more than one”. Translated, a qualified tree requires that at every node the lengths of the left and right branches differ by no more than one. Put into a today implementation, that's the node we met in [Rotations: Straightening a Lopsided Tree](13-rotation-avl.md) that carries its height and rotates whenever the left and right heights differ by more than one; the criterion was written in the paper itself, and we coded to it.

The tree doesn't lean far, and the paper shows that too. A lemma in the paper gives that a qualified tree's longest branch is at most (3/2)·log₂(N+1), with a proof that runs on the recurrence Nₙ = Nₙ₋₁ + Nₙ₋₂ + 1, the same shape as the Fibonacci recurrence. Theorem A in section 6.2.3 of Knuth's volume 3 sharpens the bound: for a balanced tree of N internal nodes (not counting leaves), the height lies between lg(N+1) and 1.4404·lg(N+2) minus 0.3277 <RefLink :id="1" preview="Knuth, TAOCP Vol.3 §6.2.3 p.460 Theorem A" />. He also left a comment on this note: “A very pretty solution to the problem of maintaining a good search tree”, a very pretty solution to maintaining a usable search tree.

## Bringing the Bound Down to the Code

With the history done, let's check the height bound with a program, at `code/examples/vol3/primer_21_hist_avl_bound.cpp`. It's an AVL tree written to the paper's criterion, inserting 1 through N in order and printing the actual height along with the values of Theorem A's two bounds:

```terminal
$ g++ -std=c++23 -O2 primer_21_hist_avl_bound.cpp -o primer21
$ ./primer21
N=10    height=4   lg(N+1)=3.46  upper=4.84
N=100   height=7   lg(N+1)=6.66  upper=9.28
N=1000  height=10  lg(N+1)=9.97  upper=14.03
```

Let's read the three lines of output one by one. Every height falls between the lower bound lg(N+1) and the upper bound 1.4404·lg(N+2) minus 0.3277, so the paper's promise is kept in the program, actually run on g++ 16.2.1 on this machine. At N = 1000 the height is exactly 10; the tree rotated 990 times in [Rotations: Straightening a Lopsided Tree](13-rotation-avl.md) has a height that matches this measurement. The two programs were written separately, and the numbers came out the same.

## What Wasn't Checked, Stated Plainly

There are four gaps, and we'll lay them out honestly. First, the author couldn't open the full text of the three BST papers; the publishers' pages blocked access. What could be checked first-hand is Crossref's bibliographic records and the historical note in the scanned pages of Knuth's book; what the three papers say in their own text we know only through Knuth's retelling. Second, for the AVL paper's English translation only the record of its provenance was checked; the translation's text was never seen, and every sentence in this article about the paper's contents comes from the Russian original. Third, the specific average comparison counts each of the three papers derived are given elsewhere in Knuth's book, and the author didn't check that page, so the article gives no number for them. Fourth, Knuth's quotations come from a scan of the 2nd edition hosted by a third-party site; archive.org's official scan was restricted and couldn't be opened. The scan is in the 2nd edition's layout, so page numbers may differ by a page or two from the 1973 1st edition; the page numbers we cite are copied from the scan.

Looking back at the two trees: the three papers published tree insertion, the four pages from Moscow added the constraint that the tree must not lean, and under today's `std::map` stands a constrained tree. AVL keeps a tight watch, but the standard library chose the looser red-black tree. The origins of red-black trees and B-trees we'll continue with in [Red-Black Trees and B-Trees: Bayer's Two Papers](22-history-red-black-b-tree.md).

<ReferenceCard title="References">
  <ReferenceItem
    :id="1"
    author="Donald E. Knuth"
    title="The Art of Computer Programming, Volume 3: Sorting and Searching"
    publisher="Addison-Wesley"
    :year="1998"
    chapter="2nd edition (1998), §6.2.2 p.446 historical note and §6.2.3 p.460 Theorem A; third-party-hosted scan of the whole of §6.2 (the filename says 1973, the page numbers match the 2nd edition), read first-hand from the scan"
    url="https://rtheunissen.github.io/bst/docs/references/1973_knuth_taocp_vol_3_section_6.pdf"
  />
  <ReferenceItem
    :id="2"
    author="P. F. Windley"
    title="Trees, Forests and Rearranging"
    publisher="The Computer Journal"
    :year="1960"
    chapter="3(2):84–88, February of the same year; title, volume, issue, and pages checked field by field against Crossref DOI metadata, first-hand; the paper's full text was not opened"
    url="https://doi.org/10.1093/comjnl/3.2.84"
  />
  <ReferenceItem
    :id="3"
    author="A. Booth, A. J. T. Colin"
    title="On the Efficiency of a New Method of Dictionary Construction"
    publisher="Information and Control"
    :year="1960"
    chapter="3(4):327–334; title, volume, issue, and pages checked field by field against Crossref DOI metadata, first-hand; the paper's full text was not opened"
    url="https://doi.org/10.1016/S0019-9958(60)90901-3"
  />
  <ReferenceItem
    :id="4"
    author="Thomas N. Hibbard"
    title="Some Combinatorial Properties of Certain Trees With Applications to Searching and Sorting"
    publisher="Journal of the ACM"
    :year="1962"
    chapter="9(1):13–28, January of the same year; title, volume, issue, and pages checked field by field against Crossref DOI metadata, first-hand; the paper's full text was not opened"
    url="https://doi.org/10.1145/321105.321108"
  />
  <ReferenceItem
    :id="5"
    author="G. M. Adel'son-Vel'skii, E. M. Landis"
    title="Один алгоритм организации информации"
    publisher="Доклады Академии наук СССР"
    :year="1962"
    chapter="146(2):263–266, submitted April 17, 1962; full-text PDF in mathnet.ru's official archive, Russian original quoted verbatim first-hand"
    url="https://www.mathnet.ru/eng/dan26964"
  />
  <ReferenceItem
    :id="6"
    author="Black, Paul E. (ed.)"
    title="AVL tree, Dictionary of Algorithms and Data Structures"
    publisher="NIST"
    :year="2026"
    chapter="2026 is the year of access; second-hand: the provenance of the English translation (Soviet Math. Doklady 3:1259–1263, translator Myron J. Ricci) and the note that the tree's name comes from the two inventors; the translation's text was not checked"
    url="https://xlinux.nist.gov/dads/HTML/avltree.html"
  />
</ReferenceCard>

Let's come clean with you. Of this article's six sources, the three BST papers were checked against Crossref bibliographic metadata, the AVL paper against the Russian full text on mathnet.ru, Knuth's two passages were read in third-party-hosted scanned book pages, and the NIST dictionary entry is second-hand. The three papers' text, the translation's text, and the specific average comparison counts were not checked; the article states those gaps as gaps, and the spelling contradiction between Durney and Dumey is recorded both ways, following the treatment in [Hashing: Luhn's 1953 Memo](20-history-hashing.md).
