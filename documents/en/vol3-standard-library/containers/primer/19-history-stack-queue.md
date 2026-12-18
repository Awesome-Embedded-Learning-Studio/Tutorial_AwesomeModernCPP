---
title: "The History of Stacks and Queues"
description: "The history installment follows the linked-list article: 1950s compilers translating expressions had to remember how many parentheses were open, and Bauer and Samelson in Munich built that into the Keller, a one-ended container; they applied for German patent DE 1094019 in 1957, and it was published in 1960. Dijkstra implemented recursion with a stack in 1960, the ALGOL 60 report allowed recursion at the language level, and MR35 was a real compiler. Every factual sentence marks its source and how many hands it passed through, paired with a minimal program that uses a stack to track parenthesis depth."
chapter: 7
order: 19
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
  - "Stacks and Queues: Arrays with a Narrowed Interface"
  - "Linked Lists: List Processing from 1955 to 1956"
related:
  - "Ring Buffer: An Array That Loops Around"
  - "Load Factor and Rehash"
cpp_standard: [11]
current_status:
  title: Polishing in progress
  detail: This is an early LLM-written draft, published to gather feedback
  variant: polishing
translation:
  source: documents/vol3-standard-library/containers/primer/19-history-stack-queue.md
  source_hash: cf35a551ba2e4c04043758ec60092e130b9cf66500acd2d290103a89bb4d1787
  translated_at: '2026-12-18T08:40:00+00:00'
  engine: deepseek-flash
  token_count: 3862
---

# The History of Stacks and Queues

[Linked Lists: List Processing from 1955 to 1956](18-history-linked-list.md) finished the story of the three people at RAND. The history of stacks and queues is another line — fewer people, messier naming. In [Stacks and Queues: Arrays with a Narrowed Interface](06-stack-and-queue.md) we already established that stacks and queues have no memory layout of their own; they are narrowed interfaces. This article turns back to ask where they came from: who invented the one-end-in, one-end-out notation and for what trouble; why the name is Keller in Germany and stack in the English-speaking world; how it went from a state memory for translating expressions to the foundation of recursion; and where the word queue was borrowed from.

## Translating Expressions, Parentheses Nested Layer after Layer

Let's put the trouble back into the compiler of that era. The machine has to evaluate expressions like `a*(b+c)`, which means translating them into a string of instructions executed one by one. At any point during the translation, what the machine should do next depends on how many levels of parentheses are still open and what operation hangs at each level. Whoever writes the translator can't fix the number of levels in advance: however deep the expression is, that's how many levels the translator has to remember.

The people who translated expressions later wrote the method up in a paper themselves. In 1960 Samelson and Bauer published Sequential Formula Translation in Communications of the ACM. We open its abstract<RefLink :id="3" preview="Samelson and Bauer, 1960, CACM 3(2):76–83, first sentence of the abstract (snapshot of the ACM page, secondary source)" />. Its first sentence reads "a sequence of states indicated by an element called cellar" — a sequence of states indicated by a component called cellar. Translated whole, it says that the syntax of a language like ALGOL can conveniently be described as a sequence of states, with the states held by the cellar. cellar means a storage cellar; a later editor's note on the same page adds that they "quaintly called" the stack "cellar" — oddly named it a cellar. These two passages need their provenance stated: the original ACM page is blocked by a human-verification check, and the author is reading them as displayed in a search-engine snapshot, marked as secondary.

## Two Men in Munich and a Patent

The Keller was built by Friedrich L. Bauer and Klaus Samelson, both then at the Technical University of Munich. On March 30, 1957, the two applied for German patent DE 1094019 in their own names. On December 1, 1960, it was published as an Auslegeschrift (a printed, examined patent specification)<RefLink :id="1" preview="First page scan of patent DE 1094019, filed 1957-03-30, published 1960-12-01" />. I checked the patent drawings against the scan: component 12 is labeled OperationsKeller, the operation cellar, and component 11 is labeled Zahl-Keller, the number cellar. Both cellars are drawn as vertical slots entered at one end and pushed down from above, so the shape of the stack is already in the drawing.

One point about the dates needs to be made clear. Wikipedia's Stack article says the two had the OperationsKeller idea as early as 1955 and filed the patent in 1957<RefLink :id="2" preview="Wikipedia, Stack (abstract data type), History section, secondary source" />; I could not trace the 1955 date to a primary document, so I write it only as Wikipedia reports it. The name Keller, though, has a firmer source. Bauer and Goos's 1982 textbook Informatik states that the name was introduced by that German patent application of March 30, 1957<RefLink :id="2" preview="Bauer and Goos, Informatik vol. 1, p. 222, cited through the Wikipedia article's references" />. As for who first used the English word stack and in what year, we'll leave that as an open case at the end of the article.

The common name changed slowly. Knuth wrote The Art of Computer Programming, and what we want to cite is volume 1, section 2.2.1. On those pages he lists the stack's aliases: push-down list, cellar, LIFO list, and even yo-yo list. On the same page he writes that stack and queue are gradually becoming the standard terms<RefLink :id="7" preview="Knuth, TAOCP vol. 1, 3rd ed., §2.2.1, p. 240, read from the page image" />.

## The Language Lets Recursion In, and the Stack Catches It

In 1960 the line connects to another person. Dijkstra published Recursive Programming in Numerische Mathematik, volume 2, pages 312 to 318, and its first section is titled The Stack. We run into a line that comes clean right away<RefLink :id="4" preview="Dijkstra, Recursive Programming, 1960, Numer. Math. 2(1):312–318" />: "the so-called stack". His reasoning follows: if each subroutine is given a fixed private workspace, then a subroutine that is called again before it has finished loses the chance of a correct return — recursion is exactly what this arrangement blocks. What the stack does is open a new frame on each call and remove that frame on return, with both steps carried out by the machine according to the rule.

The language layer also let recursion in in 1960. I cite section 5.4.4 of the 1963 revision, which says that any occurrence of a procedure identifier in a procedure body (except on the left side of an assignment statement) denotes an activation of that procedure<RefLink :id="5" preview="Revised ALGOL 60 report, §5.4.4, the 1963 revision of the 1960 report" />. Put three things side by side and the picture is this: the report gives the language's permission for recursion, Dijkstra's paper gives the stack scheme, and a real compiler comes in 1961. Once the language allows a procedure to call itself, the implementation needs somewhere to put each level's locals, and Dijkstra's stack scheme is exactly what fills that opening. In his November 1961 ALGOL-60 Translation (numbered MR35, a technical report from the Computation Department of the Mathematical Centre in Amsterdam), Dijkstra writes that the storage allocation strategy can be changed while the program runs, and that this freedom to change it exists precisely so that a procedure can call other procedures, or call itself several times<RefLink :id="6" preview="Dijkstra, ALGOL-60 Translation, MR35, November 1961, p. 9" />. The previous article also relayed that in IPL-V even pushing and popping were built from linked lists. Within the same period the stack went from a component that remembered states to the foundation of recursion implementations; the two lines meet here.

## The Word FIFO: Accountants Had Used It for Years

The queue side of the vocabulary has a history too; let's keep turning the same section of Knuth. The page states that LIFO and FIFO had been used by accountants for years as names for inventory valuation methods — the goods that came in later are the first to leave, and the valuation follows that order<RefLink :id="7" preview="Knuth, TAOCP vol. 1, 3rd ed., §2.2.1, p. 240" />. queue takes a different image; the book says it comes from the crowd of people waiting in line for service. The same page has a drawing of a railway siding, whose caption says Dijkstra suggested it: cars that enter the siding can only come out in the reverse of the order they went in, so the image of the stack is drawn as a railway. The `std::queue` and `std::stack` you write today both trace their names back to these few lines of a book page.

The terminology lands back in this series. Stacks and queues have no memory layout of their own; they are produced by narrowing an interface, which we verified in [Stacks and Queues: Arrays with a Narrowed Interface](06-stack-and-queue.md) with a raw vector and a compiler error. When a queue sits on an array, how do you avoid the fault of shifting everything left on dequeue? The answer is to let the indices loop around; in [Ring Buffer: An Array That Loops Around](07-ring-buffer.md) we drew the looping head and tail, with no element moving a step.

## Using the Keller to Track Expression Depth

With the history done, let's run a minimal reproduction; the program is at `code/examples/vol3/primer_19_hist_stack.cpp`. It uses a one-ended stack to track parenthesis depth: when it meets a left parenthesis it pushes the new depth number onto the cellar, when it meets a right parenthesis it pops the top level, and at the end it checks whether the cellar is empty:

```terminal
$ g++ -std=c++23 -O2 primer_19_hist_stack.cpp -o primer19
$ ./primer19
expr: (a + (b * (c - d))) + e
read '(' push 1   top = 1
read '(' push 2   top = 2
read '(' push 3   top = 3
read ')' pop  3   top = 2
read ')' pop  2   top = 1
read ')' pop  1   top = empty
nesting balanced: yes
```

Let's read the fence through: three layers of parentheses, depth numbers 1, 2, 3 pushed in that order; when the three closing parentheses arrive, they pop back out as 3, 2, 1, the deepest layer closing first, whatever order went in coming out reversed. That's a real run with g++ 16.2.1 on this machine plus `-std=c++23 -O2`. The "sequence of states indicated by a cellar" from Samelson and Bauer's abstract comes down to this vertical slot in your hand.

## A Few Words Whose Origins We Could Not Find

We'll state the gaps plainly. For who first used the English word stack and in what year, none of the material I checked gives a name and a year. Who first used queue in a computing context, and the popular claim that it is British usage, likewise have no source. The earliest users of overflow and underflow can't be traced either; what can be verified is that Knuth's textbook already teaches them as standard checks on stack and queue operations, and also notes that underflow is usually a meaningful condition, not an error, and can be used to control the flow of a program. When you read someone assigning them an inventor, you can ask for the source.

Looking back over the whole line, the Keller was born to translate expressions, Dijkstra set it under recursion, ALGOL 60 let recursion in at the language layer, MR35 built it into a real compiler, and the name traveled from cellar all the way to stack and queue. Stacks and queues govern the order things go in and out. Another kind of work wants to find a position directly by value; the hash table was born for that, and its history lies in an IBM internal memo. We continue in [Hashing: Luhn's 1953 Memo](20-history-hashing.md).

<ReferenceCard title="References">
  <ReferenceItem
    :id="1"
    author="Friedrich Ludwig Bauer, Klaus Samelson"
    title="Verfahren zur automatischen Verarbeitung von kodierten Daten und Rechenmaschine zur Ausübung des Verfahrens"
    publisher="Deutsches Patentamt"
    :year="1957"
    chapter="Patent DE 1094019, filed 1957-03-30, Auslegeschrift published 1960-12-01; first page and drawings from a scan collected in ETH Zürich lecture notes, primary source read from images"
    url="https://vs.inf.ethz.ch/edu/HS2019/I2/slides/Info2-ITET-04.pdf"
  />
  <ReferenceItem
    :id="2"
    author="Wikipedia contributors"
    title="Stack (abstract data type), History"
    publisher="Wikipedia"
    :year="2026"
    chapter="Secondary: the account that OperationsKeller was proposed in 1955, and the sentence it cites from Bauer and Goos, Informatik vol. 1, 3rd ed., p. 222 (1982), about the Keller name coming from the 1957 patent application"
    url="https://en.wikipedia.org/wiki/Stack_(abstract_data_type)"
  />
  <ReferenceItem
    :id="3"
    author="K. Samelson, F. L. Bauer"
    title="Sequential Formula Translation"
    publisher="Communications of the ACM"
    :year="1960"
    chapter="3(2):76–83 (the German original, Sequentielle Formelübersetzung, appeared in Elektronische Rechenanlagen 1(4):176–182, 1959); abstract text taken from a search-engine snapshot of the ACM page, secondary"
    url="https://doi.org/10.1145/366959.366968"
  />
  <ReferenceItem
    :id="4"
    author="E. W. Dijkstra"
    title="Recursive Programming"
    publisher="Numerische Mathematik"
    :year="1960"
    chapter="2(1):312–318, §The Stack and §The Aim, digitized copy from the CWI institutional repository, primary"
    url="https://ir.cwi.nl/pub/9253/9253D.pdf"
  />
  <ReferenceItem
    :id="5"
    author="P. Naur (ed.)"
    title="Revised Report on the Algorithmic Language ALGOL 60"
    publisher="The Computer Journal"
    :year="1963"
    chapter="5(4):349–367, §5.4.4 (the revision of the 1960 report), primary"
    url="https://www.masswerk.at/algol60/report.htm"
  />
  <ReferenceItem
    :id="6"
    author="E. W. Dijkstra"
    title="ALGOL-60 Translation"
    publisher="Stichting Mathematisch Centrum, Amsterdam"
    :year="1961"
    chapter="ALGOL Bulletin Supplement nr. 10 (report MR35), November 1961, scan from the UT Austin EWD archive, primary source read from images"
    url="http://www.cs.utexas.edu/users/EWD/MCReps/MR35.PDF"
  />
  <ReferenceItem
    :id="7"
    author="Donald E. Knuth"
    title="The Art of Computer Programming, Volume 1: Fundamental Algorithms"
    publisher="Addison-Wesley"
    :year="1997"
    chapter="3rd ed., §2.2.1, p. 240 terminology discussion and §2.2.2, p. 245 OVERFLOW/UNDERFLOW; archive.org scan, primary source read from images"
    url="https://archive.org/download/compatitive-programming/Books/The_Art_of_Computer_Programming%20-%20Vol%201_text.pdf"
  />
</ReferenceCard>

Of this article's seven sources, I read the patent scan, both Dijkstra pieces, the ALGOL 60 revised report, and the Knuth pages firsthand (the patent and MR35 as images, Knuth as page images). The abstract of the Samelson and Bauer paper comes from a snapshot of the ACM page, with the original page blocked by a human-verification check, so it is marked secondary. The year Wikipedia gives, and the Bauer and Goos textbook sentence quoted through Wikipedia, are also marked secondary. The earliest users of the four words stack, queue, overflow, and underflow were not traced, and the text records them as open cases.
