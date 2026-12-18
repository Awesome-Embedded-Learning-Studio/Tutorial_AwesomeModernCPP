---
title: "栈与队列的来历"
description: "来历篇接在链表之后：1950 年代的编译器翻译算式，要记住括号套到了哪一层，Bauer 与 Samelson 在慕尼黑把它做成一端进出的 Keller，1957 年申请德国专利 DE 1094019，1960 年公布，Dijkstra 1960 年用栈实现递归，ALGOL 60 报告在语言层放行递归，MR35 是真编译器。每句事实标了出处和几手，配一个拿栈记括号层数的最小程序。"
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
  - "栈与队列：收窄接口的数组"
  - "链表：1955 到 1956 年的表处理"
related:
  - "环形缓冲区：绕一圈的数组"
  - "装填因子与 rehash"
cpp_standard: [11]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 栈与队列的来历

[链表：1955 到 1956 年的表处理](18-history-linked-list.md)把 RAND 公司三个人的故事讲完了，栈和队列的来历是另一条线，人物更少，叫法却更乱。咱们在[栈与队列：收窄接口的数组](06-stack-and-queue.md)里已经弄清，栈和队列没有自己的内存布局，它们是收窄出来的接口。这篇回头问的是来历：一端进出的记法是谁为了什么麻烦想出来的，名字为什么在德国叫 Keller、在英文世界叫 stack，它是怎么从翻译算式的状态记忆变成递归的地基的，queue 这个词又是从哪儿借来的。

## 翻译算式，括号一层套一层

咱们把麻烦放回当年的编译器里。机器要算 `a*(b+c)` 这类式子，得把它翻译成一串逐条执行的指令，翻译到任何一个位置，机器此刻该做什么，取决于外头还有几层括号没闭合、每一层挂的是什么运算。层的数目写程序的人没法提前定死，式子有多深，翻译器就得记多少层。

翻译算式的人后来自己把做法写成了论文。Samelson 与 Bauer 1960 年在 Communications of the ACM 上发表 Sequential Formula Translation，咱们翻开它的摘要 <RefLink :id="3" preview="Samelson 与 Bauer, 1960，CACM 3(2):76–83，摘要首句（ACM 页面快照，二手）" />。首句里写着 “a sequence of states indicated by an element called cellar”，由一个叫 cellar 的元件来指示的一串状态。整句译过来，像 ALGOL 这样的语言，语法可以方便地描述成一串状态，状态由 cellar 来记。cellar 是地窖的意思，同一页面上后来的编者按补了一句，说他们把栈“quaintly called cellar”，古怪地叫成了地窖。这两段文字得跟您交代来路，ACM 的原文页面被人机验证挡住，笔者读的是搜索引擎快照里的显示，按二手标。

## 慕尼黑的两个人和一纸专利

把 Keller 造出来的是 Friedrich L. Bauer 和 Klaus Samelson，当时都在慕尼黑工学院。1957 年 3 月 30 日，两人以自己的名义申请了德国专利 DE 1094019。到了 1960 年 12 月 1 日，它以 Auslegeschrift（公开的审查说明书）的形式公布 <RefLink :id="1" preview="专利 DE 1094019 首页扫描件，申请日 1957-03-30，公布 1960-12-01" />。专利附图笔者对着扫描件看过：元件 12 标着 OperationsKeller，操作地窖，元件 11 标着 Zahl-Keller，数地窖，两座地窖都画成一端进出、上下推压的竖槽，栈的形状在图纸上就有了。

年份上有一处要交代清楚。维基百科的 Stack 条目说两人 1955 年就提出了 OperationsKeller 的想法、1957 年申请专利 <RefLink :id="2" preview="维基百科 Stack (abstract data type) 条目 History 节，二手" />，1955 这个数笔者没能追到一手文件，只能按维基的转述写。倒是 Keller 这个名字有更硬的来路，Bauer 与 Goos 1982 年的教科书 Informatik 写明，这个叫法由 1957 年 3 月 30 日那纸德国专利申请引进 <RefLink :id="2" preview="Bauer 与 Goos, Informatik 第 1 册 p.222，经维基条目参考文献转引" />。至于英文 stack 这个词是谁、哪一年开始用，咱们放到文末的悬案里说。

通行叫法是慢慢换的。Knuth 写过 The Art of Computer Programming，咱们要引的是第一卷 2.2.1 节。书页里他数过栈的别名，push-down list、cellar、LIFO 表，连 yo-yo list 都在单子上。他在同页写道，stack 和 queue 正逐渐成为标准术语 <RefLink :id="7" preview="Knuth, TAOCP Vol.1 第 3 版 §2.2.1, p.240，书页读图" />。

## 语言放行递归，栈接住了它

线到 1960 年接上了另一个人。Dijkstra 在 Numerische Mathematik 上发表 Recursive Programming，登在 2 卷 312 到 318 页，正文第一节就叫 The Stack，开头咱们碰到的就是一句交底的话 <RefLink :id="4" preview="Dijkstra, Recursive Programming, 1960, Numer. Math. 2(1):312–318" />：“the so-called stack”，所谓的栈。他给的理由接着是，要是给每个子程序配一块固定的私有工作区，一个子程序还没跑完就再次调用它，正确收尾的可能性就丢了，递归正是被这个路数堵死的。栈做的事就是每次调用新开一层、返回时撤掉本层，两步都由机器照章执行。

语言这一层也在 1960 年放行了递归。笔者引的是 1963 年修订版的 5.4.4 条，条文写道，过程体里过程标识符的任何一次出现（出现在赋值语句左部的除外），都表示对该过程的一次激活 <RefLink :id="5" preview="ALGOL 60 修订报告 §5.4.4，1960 年报告的 1963 年修订版" />。咱们把三样东西排在一起看，报告给的是语言放行递归，Dijkstra 的论文给的是栈方案，真正的编译器在 1961 年。语言允许过程调用自己，实现就得有地方放每一层的局部量，Dijkstra 的栈方案接的正是这个口子。Dijkstra 1961 年 11 月的 ALGOL-60 Translation（编号 MR35，阿姆斯特丹数学中心计算系的技术报告）里写到，存储分配的策略在程序运行中不但可以改，而且改的自由正是为了让过程能调用别的过程、或者调用它们自己若干次 <RefLink :id="6" preview="Dijkstra, ALGOL-60 Translation, MR35, 1961 年 11 月，p.9" />。上一篇还转述过，IPL-V 里连压栈弹栈都是拿链表搭的，同一个年代里，栈从记状态的元件变成了递归实现的地基，两条线在这里碰了头。

## FIFO 这个词，会计师用了多年

队列这边的词也有来历，咱们接着翻 Knuth 的同一节。书页里写明，LIFO 和 FIFO 会计师已经用了多年，是给存货计价方法起的名字，库存里进来得晚的货出库时排在头一个，计价就按这个次序算 <RefLink :id="7" preview="Knuth, TAOCP Vol.1 第 3 版 §2.2.1, p.240" />。queue 取的是另一个比喻，书里说，取的是排队接受服务的人群。同一页还有一幅铁路扳道岔的图，图注写明是 Dijkstra 建议，岔道进去的车只能按进去的反方向出来，栈的意象画成了铁道。您今天写的 `std::queue` 和 `std::stack`，名字都能追到这几行书页上。

术语的落点接回本系列。栈和队列没有自己的内存布局，是收窄接口收出来的，[栈与队列：收窄接口的数组](06-stack-and-queue.md)里咱们用裸 vector 和编译报错验证过。队列落在数组上，出队要全体左移的毛病怎么免掉，答案是让下标绕圈，[环形缓冲区：绕一圈的数组](07-ring-buffer.md)里咱们画过绕圈的 head 和 tail，元素一步不挪。

## 拿 Keller 记一层算式

来历讲完，咱们跑一个最小的复现，程序在 `code/examples/vol3/primer_19_hist_stack.cpp`。它拿一个一端进出的栈记括号层数，遇上左括号把新层号压进地窖，遇上右括号把顶层弹出来，末了检查地窖是不是空的：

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

咱们把围栏念一遍：三层括号，层号 1、2、3 依次压进去，三个右括号来的时候弹出来的次序是 3、2、1，最深的层头一个闭合，压进什么次序弹出来就倒过来什么次序，本机 g++ 16.2.1 加 `-std=c++23 -O2` 真跑。Samelson 与 Bauer 摘要里那串“由 cellar 指示的状态”，落到手上就是这个竖槽。

## 几个词的来历，咱们没查到

空档照实交代。英文 stack 这个词是谁、哪一年开始用的，笔者核过的材料没有一处给出人名和年份。queue 是谁头一个在计算机语境里用上的、以及坊间说的它是英国人的叫法，同样没有出处。overflow 和 underflow 最早的使用者也查不到，能核到的落点是 Knuth 的教科书已经把它们当成栈和队列操作的标配检查来教，还写明下溢通常是有意义的条件，算不上错误，可以拿来控制程序的流程。您读到有人给它们安发明人的时候，可以多问一句出处。

回看整条线，Keller 为翻译算式而生，Dijkstra 把它垫在递归底下，ALGOL 60 在语言层放行了递归，MR35 把它做进了真编译器，名字则从地窖一路换到 stack 和 queue。栈和队列管的是进出的次序，还有一类活要的是按值直接找到位置，哈希表为这个而生，它的来历落在 IBM 的一份内部备忘录上，咱们到[哈希：1953 年 Luhn 的备忘录](20-history-hashing.md)里接着讲。

<ReferenceCard title="参考文献">
  <ReferenceItem
    :id="1"
    author="Friedrich Ludwig Bauer, Klaus Samelson"
    title="Verfahren zur automatischen Verarbeitung von kodierten Daten und Rechenmaschine zur Ausübung des Verfahrens"
    publisher="Deutsches Patentamt"
    :year="1957"
    chapter="专利 DE 1094019，申请日 1957-03-30，Auslegeschrift 公布 1960-12-01，首页与附图扫描件经 ETH Zürich 讲义收录，一手读图"
    url="https://vs.inf.ethz.ch/edu/HS2019/I2/slides/Info2-ITET-04.pdf"
  />
  <ReferenceItem
    :id="2"
    author="Wikipedia contributors"
    title="Stack (abstract data type), History"
    publisher="Wikipedia"
    :year="2026"
    chapter="二手：1955 年提出 OperationsKeller 的转述，及所引 Bauer 与 Goos, Informatik 第 1 册第 3 版 p.222（1982）关于 Keller 名称出自 1957 年专利申请的句子"
    url="https://en.wikipedia.org/wiki/Stack_(abstract_data_type)"
  />
  <ReferenceItem
    :id="3"
    author="K. Samelson, F. L. Bauer"
    title="Sequential Formula Translation"
    publisher="Communications of the ACM"
    :year="1960"
    chapter="3(2):76–83（德文原篇 Sequentielle Formelübersetzung 载 Elektronische Rechenanlagen 1(4):176–182, 1959），摘要文字取自 ACM 页面的搜索引擎快照，二手"
    url="https://doi.org/10.1145/366959.366968"
  />
  <ReferenceItem
    :id="4"
    author="E. W. Dijkstra"
    title="Recursive Programming"
    publisher="Numerische Mathematik"
    :year="1960"
    chapter="2(1):312–318，§The Stack 与 §The Aim，CWI 机构库数字化版，一手"
    url="https://ir.cwi.nl/pub/9253/9253D.pdf"
  />
  <ReferenceItem
    :id="5"
    author="P. Naur (ed.)"
    title="Revised Report on the Algorithmic Language ALGOL 60"
    publisher="The Computer Journal"
    :year="1963"
    chapter="5(4):349–367，§5.4.4（1960 年报告的修订版），一手"
    url="https://www.masswerk.at/algol60/report.htm"
  />
  <ReferenceItem
    :id="6"
    author="E. W. Dijkstra"
    title="ALGOL-60 Translation"
    publisher="Stichting Mathematisch Centrum, Amsterdam"
    :year="1961"
    chapter="ALGOL Bulletin Supplement nr. 10（报告 MR35），1961 年 11 月，UT Austin EWD 档案扫描件，一手读图"
    url="http://www.cs.utexas.edu/users/EWD/MCReps/MR35.PDF"
  />
  <ReferenceItem
    :id="7"
    author="Donald E. Knuth"
    title="The Art of Computer Programming, Volume 1: Fundamental Algorithms"
    publisher="Addison-Wesley"
    :year="1997"
    chapter="第 3 版 §2.2.1, p.240 术语讨论与 §2.2.2, p.245 的 OVERFLOW/UNDERFLOW，archive.org 扫描件，一手读图"
    url="https://archive.org/download/compatitive-programming/Books/The_Art_of_Computer_Programming%20-%20Vol%201_text.pdf"
  />
</ReferenceCard>

这篇的七条出处里，专利扫描件、Dijkstra 的两篇、ALGOL 60 修订报告和 Knuth 的书页，笔者读的是一手（专利与 MR35 是读图，Knuth 是书页读图），Samelson 与 Bauer 论文的摘要取自 ACM 页面的快照，原页被人机验证挡住，按二手标，维基给年份、Bauer 与 Goos 的教科书句经维基转引，也按二手标。stack、queue、overflow、underflow 四个词的最早使用者没核到，正文里照悬案写了。
