---
title: "Red-Black Trees and B-Trees: Bayer's Two Papers"
description: "This origin article takes up where AVL left off: where did the red-black tree beneath the standard library come from? The B-tree comes from Bayer and McCreight, first made public in November 1970 at the SIGFIDET conference, with the journal version appearing nearly two years later in Acta Informatica 1(3). The abstract itself says the pages of an index are organized into so-called B-trees, and an index of 100,000 keys was measured on an IBM 360/44. Bayer alone made binary B-trees in 1971 and gave symmetric binary B-trees in December 1972; the abstract says outright that it is a modification of the B-tree and properly contains balanced trees. The colors red and black and the coloring conditions come from Guibas and Sedgewick's 1978 FOCS paper, whose full-text PDF was checked against the primary source; the article closes with a minimal reproduction that decodes a red-black tree back into a 2-3-4 tree."
chapter: 7
order: 22
tags:
  - host
  - cpp-modern
  - 容器
  - 基础
  - 入门
difficulty: beginner
platform: host
reading_time_minutes: 10
prerequisites:
  - "Red-Black Tree: Five Properties"
  - "Binary Search Tree and AVL: Three Papers and Two Trees"
related:
  - "AVL or Red-Black Tree"
  - "B-Trees and Disks"
cpp_standard: [11]
current_status:
  title: Polishing in progress
  detail: This is an early LLM-written draft, published to gather feedback
  variant: polishing
translation:
  source: documents/vol3-standard-library/containers/primer/22-history-red-black-b-tree.md
  source_hash: cbe08d23d7cbeea5cbe5741188ac76ccfa1d2b6fa137dbfe95ae32304f56d117
  translated_at: '2026-12-18T08:40:00+00:00'
  engine: deepseek-flash
  token_count: 4378
---

# Red-Black Trees and B-Trees: Bayer's Two Papers

[Binary Search Tree and AVL: Three Papers and Two Trees](21-history-bst-avl.md) left a question hanging when it wrapped up: AVL keeps balance on a tight leash, yet the standard library picked the looser red-black tree. In [Red-Black Tree: Five Properties](14-red-black-tree.md) we saw its color bits and the type name `_Rb_tree` in libstdc++; neither article asked where the red-black tree came from, why its predecessor carries the letter B, or what trouble the B-tree itself was invented for. The answer sits under one author's name: Rudolf Bayer published three papers in a row between 1970 and 1972, and in 1978 Guibas and Sedgewick took over and supplied the colors. This article lays them out by year, marking sentence by sentence which statements are first-hand and which are second-hand.

## Big Indexes Have to Live on Disk

Let's turn the clock back to the machine room around 1970. An index for a dynamic random-access file is too large for memory, so it has to sit in external storage. Let me translate the assumption the Bayer and McCreight abstract opens with, straight from the original <RefLink :id="2" preview="Bayer and McCreight, Acta Informatica 1(3) article page, abstract and bibliography" />: the index must be kept in some kind of quasi-random-access backing store, such as a disk or a drum. The index is too large for memory to hold; that was an unavoidable hard constraint in those years.

The abstract also states what the solution promises. Search, insertion, and deletion can all be completed in time of order log_k I, where I is the size of the index and k is a natural number that depends on the device; for a suitable value the scheme is close to optimal, with space utilization of at least 50 percent and usually much higher. The end of the abstract also carries measurements: indexes have reached 100,000 keys; an index of 15,000 keys on an IBM 360/44 with a 2311 disk averaged nine transactions per second of maintenance, and 100,000 keys still reached at least four. The origin of the name is right in the abstract, translated from the original for you: the pages of an index are organized into a special data structure, so-called B-trees.

## The Houston Conference Came First, the Journal Version Nearly Two Years Later

The B-tree was first made public at a conference. On November 15 and 16, 1970, the ACM SIGFIDET (later SIGMOD) workshop met in Houston, Texas, and the report of the same title by Bayer and McCreight went into the proceedings <RefLink :id="3" preview="SIGFIDET '70 proceedings entry, Crossref record, Houston, November 15–16, 1970" />. The journal version is the one people usually cite today: Acta Informatica, volume 1, issue 3, pages 173–189, published in September 1972, with the received date of September 29, 1971 printed on the journal page. The two years refer to two versions, one conference and one journal; we keep them apart. I also checked the affiliations of both authors at the time: Bayer in the Department of Computer Sciences at Purdue University, McCreight at Xerox Palo Alto Research Center (Xerox PARC).

What the B-tree looks like, how many keys sit in a page, and how the half-full rule is specified — these definitional details are in the body of the paper. I could not obtain the body: Springer's full text requires a subscription, and the ACM archive blocks outside access, so every statement about the B-tree in this article comes from the abstract and bibliography on the official page, and not one word of the definitions in the body is quoted. The mechanism itself is out of scope here too; this volume has a separate article, [B-Trees and Disks](30-b-tree-and-disk.md).

## The Intermediate Steps and Symmetric Binary B-Trees

Between the B-tree and the red-black tree sit two intermediate steps, both recorded in the reference list of Bayer's 1972 single-author paper. The first is the SIGFIDET conference in San Diego in November 1971, with Bayer as sole author of "Binary B-trees for virtual memory", which compressed multiway pages into binary form. A year later, in December 1972, Acta Informatica volume 1, issue 4, pages 290–306 published "Symmetric binary B-trees: Data structure and maintenance algorithms". The received date is January 24, 1972, and the journal footnote says the work was supported in part by the National Science Foundation (NSF), with the author then at Purdue University <RefLink :id="1" preview="Bayer, Symmetric binary B-Trees, Acta Informatica 1(4):290–306, December 1972, abstract on the article page" />. One part of the title is easy to misquote: on the official page and in Crossref's metadata (the organization that registers DOIs, titles, volumes, and issues for papers), 'structure' is singular; some other citations write the plural, and we follow the official singular.

The abstract itself explains what symmetric means. These trees maintain ordered data sets, and random insertion, deletion, and lookup can all be done in time of order log N. The next two sentences I translate literally: symmetric B-trees are a modification of the B-trees described earlier by Bayer and McCreight, and this class of trees properly contains the balanced trees. The first sentence states the lineage outright: the predecessor is that B-tree paper. The second brings in the AVL family of balanced trees too, and Guibas and Sedgewick's later paper adds a footnote to it: 'Bayer essentially showed that every AVL tree is a 2-3-4 tree' — Bayer essentially proved that every AVL tree is a 2-3-4 tree (a B-tree whose nodes hold one to three keys, which we will cover later).

## 1978: Red and Black Enter

The colors were added in Palo Alto six years later. In October 1978, the 19th Annual Symposium on Foundations of Computer Science, in the IEEE proceedings, included Guibas and Sedgewick's "A dichromatic framework for balanced trees", pages 8–21 <RefLink :id="4" preview="Guibas and Sedgewick, 1978, 19th Annual Symposium on Foundations of Computer Science (FOCS), pages 8–21, full-text PDF from the author's site" />. The header gives the affiliations of both authors at the time: Guibas at Palo Alto Research Center, the same place McCreight listed in the journal version, and also at Carnegie Mellon; Sedgewick at Brown University. We took the full-text PDF from Sedgewick's own site. It is an old scan whose built-in optical character recognition (OCR) text layer misreads many letters — for example symmetric as sylnmetric and Bayer as J3ayer — so every sentence we quote was checked against the page and then transcribed.

The second defining feature of the framework is stated in the abstract; we quote and translate it: the framework allows each node one extra bit, called the node's color, used to store balance information, and the two colors they chose are red and black. The five familiar properties of red-black trees take the form, in the paper, of three coloring conditions plus a decoding theorem. Condition one: external nodes (the null-pointer leaves of [Red-Black Tree: Five Properties](14-red-black-tree.md)) are black, and internal nodes may be red or black. Condition two: from any internal node to an external node, every path contains the same number of black links. Condition three: on a path from an internal node to an external node, two red links may not appear consecutively. The paper also derives a height bound directly from the conditions: no two reds can be adjacent, so from any node the longest path is at most twice the shortest; and a tree with N internal nodes has its longest path no longer than 2 lg N, where lg is the base-2 logarithm. The height upper bound 2log2(n+1) you saw in [Red-Black Tree: Five Properties](14-red-black-tree.md) and the 2 lg N here are two upper bounds derived from the same argument, differing by the extra plus one; the formal definition in the NIST dictionary <RefLink :id="6" preview="NIST Dictionary of Algorithms and Data Structures, red-black tree entry, secondary source, revised 2019" /> has its source in the bound the paper derives.

On the name, we follow the NIST dictionary's wording, not going beyond it. The entry says these structures were originally called symmetric binary B-trees, and the red-black naming and explanation were given by Guibas and Sedgewick. The paper's own words confirm the predecessor. The body names it in one sentence: these trees 'have been called "symmetric binary B-trees", by R. Bayer'. Turned around, this says these trees were called symmetric binary B-trees by Bayer. The compound red-black tree does not appear in the paper as a term; throughout, it talks about coloring nodes and links red or black, so the claim that the name red-black tree came from them needs a discount: the colors are theirs, but the word became common later.

## One Tree, Two Drawings

The paper states the correspondence plainly, translated for you. A 2-3 tree is the simplest kind of B-tree; widen the nodes to 4-nodes (three keys and four children), and with two red links folded in there is a full 4-node, and a binary tree satisfying conditions one, two, and three decodes uniquely into a 2-3-4 tree. The red-black tree is itself a symmetric binary B-tree with a different binary drawing; red links bundle nodes in the binary world into 3-nodes and 4-nodes. One nuance to keep in mind about the correspondence: Sedgewick himself wrote in his 2008 left-leaning red-black tree paper that all red-black trees implement 2-3 or 2-3-4 trees in a binary tree <RefLink :id="5" preview="Sedgewick, Left-leaning Red-Black Trees, 2008, PDF from the author's site" />; without constraints the correspondence need not be one-to-one, and it is only with constraints such as left-leaning that one can speak of a one-to-one correspondence.

We took the decoding and ran it once; the program is at `code/examples/vol3/primer_22_hist_rb_btree.cpp`. It inserts 1 through 10 in order into a red-black tree, prints the colored tree by level, then folds the red links back in and prints the 2-3-4 drawing (a real run on this machine with g++ 16.2.1):

```terminal
$ g++ -std=c++23 -O2 primer_22_hist_rb_btree.cpp -o /tmp/primer22 && /tmp/primer22
== 红黑画法（r 红 b 黑，按层）==
4b
2b 6b
1b 3b 5b 8r
7b 9b
10r
不变量：根黑且红红不相邻且各空位黑节点数相同 = 是（黑高 3）
== 2-3-4 画法（[] 里是一个结点的全部 key，按层）==
[4]
[2] [6 8]
[1] [3] [5] [7] [9 10]
```

Let's read the transcript aloud. In the red-black drawing, 8 is red and bundles with its black parent 6 into a 3-node holding 6 and 8; 10 is red too and bundles with its black parent 9 into a 3-node holding 9 and 10. Merging the square brackets folds the five-level red-black tree into a three-level 2-3-4 tree: some nodes hold just one key, others two. A dozen or so keys is no grand feat; what matters is that the merging works exactly as the paper says. Red links are the connections inside 3-nodes and 4-nodes; undo the colors and the B-tree is back.

## What We Could Not Verify, Stated Plainly

There are three gaps; I'll state them plainly. First, I could not obtain the full body of either journal paper, Bayer 1972 or Bayer and McCreight 1972; what is first-hand is the abstract, bibliography, and reference list on the official Springer page. The definitional details of the B-tree were not checked word for word, so this article quotes no body text. Second, the page numbers of the 1970 conference version could not be verified: the Crossref ACM record gives only a single 107, other sources cite other page numbers, and I did not open the original, so I do not write it here. Third, what the letter B in the title comes from, whether balanced or Bayer, the two authors themselves never explain in the available material; an open question stays an open question, and we do not answer for them.

Looking back over these eight years: the 1970 B-tree was born for large indexes on disk, the 1971 and 1972 papers pressed it into binary form, and in 1978 red and black were settled; that is what the standard library uses today. Follow the color bit in `_Rb_tree` under `std::map` upward, and the source is the index scheme collected in the Houston proceedings. That wraps up the tree structures; next comes a structure that only cares who is largest and who is smallest. The origin of the heap lies with two authors in 1964, and we pick it up in [Heap: Williams and Floyd's 1964](23-history-heap.md).

<ReferenceCard title="References">
  <ReferenceItem
    :id="1"
    author="Rudolf Bayer"
    title="Symmetric binary B-Trees: Data structure and maintenance algorithms"
    publisher="Acta Informatica"
    :year="1972"
    chapter="1(4):290–306, published December 1972, received 1972-01-24, DOI 10.1007/BF00289509; official Springer article page and Crossref metadata cross-checked field by field; full text not obtained, quotation from the abstract on the official page"
    url="https://link.springer.com/article/10.1007/BF00289509"
  />
  <ReferenceItem
    :id="2"
    author="R. Bayer, E. M. McCreight"
    title="Organization and maintenance of large ordered indexes"
    publisher="Acta Informatica"
    :year="1972"
    chapter="1(3):173–189, published September 1972, received 1971-09-29, DOI 10.1007/BF00288683; official Springer article page and Crossref metadata cross-checked field by field; full text not obtained, quotation from the abstract on the official page"
    url="https://link.springer.com/article/10.1007/BF00288683"
  />
  <ReferenceItem
    :id="3"
    author="R. Bayer, E. McCreight"
    title="Organization and maintenance of large ordered indices"
    publisher="Proceedings of the 1970 ACM SIGFIDET (now SIGMOD) Workshop on Data Description, Access and Control"
    :year="1970"
    chapter="Houston, 1970-11-15 to 11-16, DOI 10.1145/1734663.1734671, Crossref ACM record; the conference version's body and the preprint's page numbers not verified"
    url="https://doi.org/10.1145/1734663.1734671"
  />
  <ReferenceItem
    :id="4"
    author="Leo J. Guibas, Robert Sedgewick"
    title="A dichromatic framework for balanced trees"
    publisher="Proceedings of the 19th Annual Symposium on Foundations of Computer Science"
    :year="1978"
    chapter="8–21, IEEE, October 1978, DOI 10.1109/SFCS.1978.3; PDF from Sedgewick's own site, first-hand scan; the OCR text layer has errors; quotations all checked against the page"
    url="https://sedgewick.io/wp-content/themes/sedgewick/papers/1978Dichromatic.pdf"
  />
  <ReferenceItem
    :id="5"
    author="Robert Sedgewick"
    title="Left-leaning Red-Black Trees"
    :year="2008"
    chapter="PDF on the author's own site; source of the statement that a one-to-one correspondence needs the left-leaning constraint"
    url="https://sedgewick.io/wp-content/themes/sedgewick/papers/2008LLRB.pdf"
  />
  <ReferenceItem
    :id="6"
    author="Black, Paul E. (ed.)"
    title="red-black tree, Dictionary of Algorithms and Data Structures"
    publisher="NIST"
    :year="2026"
    chapter="2026 is the year accessed; secondary source: the note on naming and explanation comes from Guibas and Sedgewick; the entry was revised 2019-11-12"
    url="https://xlinux.nist.gov/dads/HTML/redblack.html"
  />
</ReferenceCard>

Let's be upfront with you. Among this article's sources, for Bayer's two journal papers we verified the abstract and bibliography on the official Springer page; for the conference version, the Crossref record; for Guibas and Sedgewick 1978, we read the full-text scan from the author's site, the only paper here whose body we read; Sedgewick 2008 also came from the author's site, and the NIST dictionary entry is a secondary source. The bodies of the two 1972 papers, the page numbers of the conference version, and the meaning of the letter B — none of the three could be verified; the article states them as gaps.
