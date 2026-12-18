---
title: "Hashing: Luhn's 1953 Memo"
description: "A history piece following stacks and queues: the idea of computing a position directly from a key comes, according to Knuth's retelling, from Hans Peter Luhn's January 1953 internal IBM memo, whose original has no public version. The first published chaining literature is Dumey 1956 on taking the remainder modulo a prime; the printed source for open addressing is Peterson's 1957 Addressing for Random-Access Storage; the word hash circulated as jargon for over a decade and did not appear in print until the late 1960s, with two accounts of who printed it first. Every factual sentence carries its source and how many hands it has passed through; Knuth's reserved tone is preserved as is."
chapter: 7
order: 20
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
  - "Hash Functions: Turning a Key into an Index"
  - "Collisions: Chaining and Open Addressing"
related:
  - "Load Factor and Rehash"
  - "Binary Search Tree and AVL: Three Papers and Two Trees"
cpp_standard: [11]
current_status:
  title: Polishing in progress
  detail: This is an early LLM-written draft, published to gather feedback
  variant: polishing
translation:
  source: documents/vol3-standard-library/containers/primer/20-history-hashing.md
  source_hash: 0aa532774de6b82ce5a44e6bb917a0393bdb9035d39cdc05fd42c32088f97d12
  translated_at: '2026-12-18T08:40:00+00:00'
  engine: deepseek-flash
  token_count: 4616
---

# Hashing: Luhn's 1953 Memo

When [The History of Stacks and Queues](19-history-stack-queue.md) wrapped up, we left a thread hanging: stacks and queues govern the order things go in and out, but there is another kind of job that wants to find a position directly by value. The two routes for finding a position by value, [Hash Functions: Turning a Key into an Index](09-hash-function.md) and [Collisions: Chaining and Open Addressing](10-hash-collision.md), have already run through the mechanics; this article turns back to ask about origins: in what year the idea of computing an index from a key was recorded, and by whom, which printed paper each of chaining and open addressing came out of, and how long the word hash took to make its formal entrance. The evidence base for this article needs to be laid out at the door: primary sources are few, most of the narrative is secondhand from Knuth and later historians, and every sentence marks in the text how many hands it has passed through.

## Looking for one record among a large batch: how long do you have to compare?

What the trouble looked like, we can see from the title of the paper. Peterson's 1957 paper is titled Addressing for Random-Access Storage, addressing for random-access storage <RefLink :id="5" preview="Peterson, 1957, IBM J. Res. Dev. 1(2):130–146; title, volume, issue, and page numbers verified against Crossref" />; the premise behind why addressing is a problem is that records come in large batches and the place they are stored cannot be flipped through one by one. Two years later de la Briandais, in the proceedings of the Western Joint Computer Conference (WJCC), summarized Peterson's scheme, and his first words were that it "greatly reduces the lookup time" when it can be applied <RefLink :id="6" preview="de la Briandais, 1959, WJCC proceedings p.295 body text; bitsavers scan, primary" />. What it shortens is exactly the labor of comparing one record after another from the start. People then lacked a way to skip comparing one by one and compute straight from the key the position it should occupy.

## The person who wrote the idea down is Hans Peter Luhn

The earliest record of the answer sits in an internal IBM memo. Knuth wrote The Art of Computer Programming; the history of hashing is in volume 3, section 6.4, and we need to serve his opening wording to you verbatim. He says the idea of hashing "appears to have been originated" — apparently by H. P. Luhn, who wrote an internal IBM memo in January 1953 <RefLink :id="1" preview="Knuth, TAOCP Vol.3 §6.4 p.547, the original wording, quoted verbatim by the NIST Dictionary of Algorithms" />. The author will not wipe the "appears to" tone off Knuth's behalf; he consulted the historical record, and the judgment that reached paper still carries reservation, so we carry that tone over. The memo itself is an internal IBM document with no public version; every retelling you and I read, traced to the bottom, leads back to section 6.4 as Knuth wrote it.

The origin of chaining was recorded in the same memo. Wikipedia's Hash table article, in its History section, states plainly that Luhn's January 1953 memo used hashing with chaining <RefLink :id="2" preview="Wikipedia Hash table article, History section, secondary; its sentence cites Knuth vol. 3 p.547" />. The model we built in [Collisions: Chaining and Open Addressing](10-hash-collision.md) — an array of slots, each slot trailing a chain — according to the retelling was already drawn on paper in 1953.

## The first printed one is credited to Dumey

The memo was never published, so the first chained-hashing entry in the published literature belongs to someone else. The same Wikipedia section writes that the first published literature on hashing with chaining is credited to Arnold Dumey, who discussed using the remainder on division by a prime as the hash function <RefLink :id="2" preview="Wikipedia Hash table History section, secondary; the sentence crediting the first publication to Dumey cites Konheim p.15" />, and that article appeared in Computers and Automation vol. 5, pages 6–9, December 1956. We need to get the year straight: 1956 is the earliest publication; assigning that year as the date chaining was proposed places it wrong, because the idea was already in the 1953 memo.

The name has one small side episode. In a footnote on page 76 of the 1959 WJCC proceedings, the author of the same article is spelled A. I. Durney, differing from Arnold Dumey in the two middle letters <RefLink :id="6" preview="WJCC 1959 proceedings p.76 footnote, written Durney" />. The author of this piece has seen both spellings; most likely they are the same person. The text uses the more widely circulated Dumey, the variant is noted here, so that if you meet "Durney" in other material you don't take it for two people.

## Peterson left empty slots inside the table

The other path besides chaining reached paper a year later. W. W. Peterson published Addressing for Random-Access Storage in the IBM Journal of Research and Development in April 1957, vol. 1, no. 2, pp. 130–146 <RefLink :id="5" preview="Peterson, 1957, IBM J. Res. Dev. 1(2):130–146" />. The full paper is behind a paywall and the author could not open it, but de la Briandais's 1959 summary makes the shape of the scheme clear: randomize the digits of the keyword to get a number that points to the spot in memory where that record should be stored; if that spot is already occupied, put it in the next empty slot after it; and on lookup, recompute the same randomization and search from the computed spot onward in the original direction <RefLink :id="6" preview="de la Briandais, 1959, WJCC p.295, retelling Peterson's scheme" />. When a position is taken, move on sequentially; this is the linear probing we ran in [Collisions: Chaining and Open Addressing](10-hash-collision.md).

The term has an account too. Wikipedia's Hash table article, quoting Konheim's book, says the term open addressing comes from Peterson and was coined by him in the paper above <RefLink :id="2" preview="Wikipedia Hash table History section quoting Konheim p.15; the term open addressing comes from Peterson" />. This sentence is a secondhand retelling; the author has not read Konheim's book, and marks it honestly for you.

## In the same era, more than one pair of hands was moving inside IBM

Beyond Luhn, hashing was already surfacing in several places at IBM in the mid-1950s. The same Wikipedia section, quoting the Goodrich and Tamassia textbook, gives a group portrait, and we copy it for you: the earliest example of open addressing comes from A. D. Linh, on the basis of Luhn's memo. In the same period, Gene Amdahl, Elaine M. McGraw, Nathaniel Rochester, and Arthur Samuel implemented hashing for the IBM 701 assembler; linear probing is credited to Amdahl, and Andrey Ershov arrived at it independently <RefLink :id="2" preview="Wikipedia Hash table History section quoting the Goodrich–Tamassia textbook, secondary group portrait" />. The whole passage is retelling; the author has not laid hands on a single original, and copies it here only so you know that in those years it was not only Luhn at IBM thinking in this direction. Who was earlier and who later, we will not rank them for them.

## The one Luhn published under his own name was about indexes

Interestingly, the work Luhn himself published under his own name that made his name is not about hash tables. In October 1960, his signed paper Key word-in-context index for technical literature (KWIC index) appeared in American Documentation, vol. 11, no. 4, pp. 288–295. It has another identity as well. Luhn wrote IBM report RC-127 in August 1959, and this is the published journal version of it <RefLink :id="4" preview="Luhn, 1960, American Documentation 11(4):288–295, KWIC index" />. There is a sentence in the abstract we very much want to serve you: he says whether an index of literature separates old from new depends on the willingness of the user to trade perfection for currency <RefLink :id="4" preview="Luhn KWIC paper abstract" />. The author got the abstract through Semantic Scholar, a paper-indexing site. An alerting index made for new literature has to be fast; perfection can wait, so context-carrying keywords, fully machine-generated, updated as new literature arrives, is the approach he advocated.

One boundary we must draw. The word hash does not appear in the abstract; what the abstract can support is only that KWIC is a machine-generated keyword index. The statement that the KWIC system used hash addresses comes from later historians, and we will not write it as the paper's own words. There is one piece of corroborating evidence that the work was taken up by industry at the time: the 1961 IBM retrieval manual's bibliography already lists report RC-127. The author checked this in the bibliography of a scanned manual held by bitsavers, a site that archives old computer documents, which counts as primary <RefLink :id="8" preview="IBM, Index Organization for Information Retrieval, C20-8062, 1961, bibliography page" />.

## The word hash spent over a decade as jargon before it was published

The concept comes first and the word after; the timeline is most worth pondering at this point. Knuth's investigation, retold by Wikipedia, says that Luhn's 1953 memo had the concept but not the term, and the word hash did not appear in print until the late 1960s, in Herbert Hellerman's Digital Computer System Principles; before that it had long been word-of-mouth jargon in the field <RefLink :id="3" preview="Wikipedia Hash function article, Origin of the term section, retelling Knuth's investigation" />. Another retelling records the starting point of publication elsewhere: Wikipedia, quoting the Goodrich and Tamassia textbook, says the word hashing was first printed in an article by Robert Morris, Scatter storage techniques, which appeared in Communications of the ACM vol. 11, no. 1, pp. 38–44, January 1968 <RefLink :id="7" preview="R. Morris, 1968, CACM 11(1):38–44; volume, issue, and page numbers verified against Crossref" />. One retelling points to a book from the late 1960s, the other to a 1968 paper; the author has opened neither the book nor the paper, so who counts as the first in print, no assertion is made here. Both accounts are laid before you; the common ground is solid: the term reached paper more than a decade after the concept.

## Three things we could not verify

There are three gaps, stated honestly. The first: the original of Luhn's 1953 memo is an internal IBM document with no public version; every narrative about it comes from Knuth's section 6.4 and later historians' retellings, and the author cannot reach a primary source. The second: people often say hash draws on the image of chopping things up in cooking — chop the key up and scatter it into the slots. The author found no explicit source for that image in the material looked through; whether it makes sense is for you to weigh, but a source there is not. The third is the Dumey versus Durney difference noted above: the two original texts each claim different spellings, we take the mainstream spelling, and do not dare cut it dead. If you read someone presenting these three as settled, you can ask them for the source.

## What hash tables later became

The line connects to today and becomes recognizable. Chaining became the C++ standard library's choice; cppreference's reference and pointer invalidation rules for `std::unordered_map` keep elements in nodes that do not move even when the table is rehashed. In [Collisions: Chaining and Open Addressing](10-hash-collision.md) we checked the node shape by reading libstdc++ headers, and chaining's identity was read out of those headers. Open addressing is not idle either: Python dictionaries use open addressing, which we verified in [Collisions: Chaining and Open Addressing](10-hash-collision.md) by reading CPython's comments. When the table grows and how much one growth costs was worked out in [Load Factor and Rehash](11-load-factor-and-rehash.md).

Hash tables brought lookup by value to average constant time, but they have a natural temperament: they do not remember order. Wanting order and speed both means changing the cast and a batch of papers; three groups published binary search tree insertion methods around 1960, and balance had to wait two more years for the AVL tree. We continue in [Binary Search Tree and AVL: Three Papers and Two Trees](21-history-bst-avl.md).

<ReferenceCard title="References">
  <ReferenceItem
    :id="1"
    author="Donald E. Knuth"
    title="The Art of Computer Programming, Volume 3: Sorting and Searching"
    publisher="Addison-Wesley"
    :year="1998"
    chapter="3rd edition, §6.4, p.547, the opening sentence of the history of hashing; the author did not read the book page, and the verbatim quotation is taken from the Historical Note of the hash table entry in the NIST Dictionary of Algorithms, secondhand"
    url="https://xlinux.nist.gov/dads/HTML/hashtab.html"
  />
  <ReferenceItem
    :id="2"
    author="Wikipedia contributors"
    title="Hash table, History"
    publisher="Wikipedia"
    :year="2026"
    chapter="Secondary: Luhn's memo uses hashing with chaining; the term open addressing comes from Peterson (citing Konheim, Hashing in Computer Science, p.15); the group portrait of Linh and the IBM 701 assembler (citing the Goodrich–Tamassia textbook)"
    url="https://en.wikipedia.org/wiki/Hash_table"
  />
  <ReferenceItem
    :id="3"
    author="Wikipedia contributors"
    title="Hash function, Origin of the term"
    publisher="Wikipedia"
    :year="2026"
    chapter="Secondary: retells Knuth's investigation of the term's origin; the term appears in Hellerman's book in the late 1960s"
    url="https://en.wikipedia.org/wiki/Hash_function"
  />
  <ReferenceItem
    :id="4"
    author="H. P. Luhn"
    title="Key word-in-context index for technical literature (KWIC index)"
    publisher="American Documentation"
    :year="1960"
    chapter="11(4):288–295, October of the same year; the journal version of IBM report RC-127 (1959-08-31); volume, issue, and page numbers verified against Crossref DOI metadata, abstract text transcribed via Semantic Scholar; both are secondary channels, the full paper was not opened"
    url="https://doi.org/10.1002/asi.5090110403"
  />
  <ReferenceItem
    :id="5"
    author="W. W. Peterson"
    title="Addressing for Random-Access Storage"
    publisher="IBM Journal of Research and Development"
    :year="1957"
    chapter="1(2):130–146, April of the same year; title, volume, issue, and page numbers verified against Crossref DOI metadata, primary; the full paper is behind a paywall and was not opened"
    url="https://doi.org/10.1147/rd.12.0130"
  />
  <ReferenceItem
    :id="6"
    author="Rene de la Briandais"
    title="File Searching Using Variable Length Keys"
    publisher="Proceedings of the Western Joint Computer Conference"
    :year="1959"
    chapter="March 3–5, 1959, San Francisco; p.295 retells Peterson's scheme, and p.76 footnote (spelled Durney); bitsavers proceedings scan, primary"
    url="https://www.bitsavers.org/pdf/afips/1959-03_%2315.pdf"
  />
  <ReferenceItem
    :id="7"
    author="R. Morris"
    title="Scatter storage techniques"
    publisher="Communications of the ACM"
    :year="1968"
    chapter="11(1):38–44, January of the same year; volume, issue, and page numbers verified against Crossref DOI metadata, primary; the original page was not opened; the claim that the word hashing was first printed here is quoted via Wikipedia citing Goodrich–Tamassia"
    url="https://doi.org/10.1145/362851.362882"
  />
  <ReferenceItem
    :id="8"
    author="IBM"
    title="Index Organization for Information Retrieval (C20-8062)"
    publisher="bitsavers.org archived scan"
    :year="1961"
    chapter="p.7 bibliography lists Luhn's report RC-127; a 1961 IBM manual was already citing that report; primary, read from the scanned bibliography"
    url="https://www.bitsavers.org/pdf/ibm/generalInfo/C20-8062_Index_Organization_for_Information_Retrieval_1961.pdf"
  />
</ReferenceCard>

Of this article's eight sources, the titles, volumes, and issues of Peterson and Morris, and those of Luhn's KWIC paper, are primary records verified field by field against Crossref metadata — Crossref is the organization that registers DOIs and title/volume/issue data for papers. de la Briandais's retelling and the 1961 IBM manual bibliography were read from bitsavers scans, primary. Everything else is retelling; for Knuth's sentence the author could not even open the book page and took the verbatim quotation from the NIST dictionary. How many hands each sentence has passed through is marked in the text. The original memo, the chopped-up image, and Dumey's spelling are written as three open cases, without pretending to have answers.
