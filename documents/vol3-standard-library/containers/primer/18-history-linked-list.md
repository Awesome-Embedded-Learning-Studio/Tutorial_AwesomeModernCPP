---
title: "链表：1955 到 1956 年的表处理"
description: "来历篇的开头给了数组怎么长大，本篇回头问链表：1954 年底 Newell、Shaw、Simon 三个人开始合作，为处理大小和形状没法提前料定的符号结构，1955 年在 RAND 公司为逻辑理论机设计 IPL 语言时拿 list structure 组织内存，1955 年底 IPL-II 成形，1956 年初在 Johnniac 上跑起来。证据取自当事人 1984 年的信、RAND 报告 P-954 和 McCarthy 1960 年的论文，Knuth 的注记按转述引，配一个照 IPL 思路搭表处理原语的最小程序。"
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
  - "节点与指针：把连续拿掉"
  - "伸缩数组与摊还的来历"
related:
  - "插删只改指针"
  - "栈与队列的来历"
cpp_standard: [11]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 链表：1955 到 1956 年的表处理

[伸缩数组与摊还的来历](17-history-dynamic-array.md)把数组怎么长大讲完了，链表的来历是另一条线，能追到 1950 年代中期。咱们在[节点与指针：把连续拿掉](02-node-and-pointer.md)里见过链表的零件，节点、`next`、`head`，当时把它们当成现成的办法拿来就用。这篇回头问一句，把数据装进散落的节点、拿指针串起来，是谁在哪儿、被什么麻烦逼出来的。答案落在 1955 到 1956 年，RAND 公司的三个人手里。

## 大小和形状，跑起来才知道

咱们把麻烦放回当年的机器上看。Herbert Simon 与 Allen Newell 后来的程序跑在一台叫 Johnniac 的计算机上，McCarthy 1960 年的论文做在 IBM 704 上。他们想写的程序要处理的符号结构又大又复杂，用多大内存、长成什么形状，写程序的人没有把握。

咱们看当事人自己怎么讲。Simon 和 Newell 1984 年写信回顾那段工作时，把难处讲得很直白 <RefLink :id="1" preview="Simon 与 Newell 1984 年 5 月 4 日致 Cuthbert Hurd 的信，当事人回忆" />。他们认定必须设计一门语言，能处理又大又复杂的符号结构，原话说它的 “size and configuration would be extremely difficult to predict in advance”，大小和形状极难料定，后面还补了一句 “would have to be modified during run time”，程序跑着的时候还得改。

咱们把两条难处分开掂量。没法提前料定，定长的格子就装不下，编译期得留多大的地，没人答得上来。运行时还要改，结构一会儿长一会儿缩，搁在连续内存里，每改一次就得把大半个结构搬一个家，[动态数组：一块会搬家的内存](01-dynamic-array.md)里那个右移一格的麻烦就是它。两头一夹，答案只剩一条路，别把数据放在一整块内存里。

## RAND 的三个人，一门叫 IPL 的语言

把事做出来的是 Newell、J. C. Shaw 和 Simon。1984 年那封信里记了时间线，1954 年底他们三人开始合作研究复杂的信息处理，起初的目标是让程序学下棋，1955 年秋目标换成了写一个能证明《数学原理》命题演算里定理的程序 <RefLink :id="1" preview="Simon 与 Newell 1984 年 5 月 4 日致 Cuthbert Hurd 的信" />。信里也写了他们的解法，原话是 “to organize memory in terms of list structures and to construct a language designed to operate on lists”，拿表结构组织内存，再设计一门专门在表上操作的语言。到 1955 年底，第一个表处理语言 IPL-II 成形。这门语言后来出了好几版，IPL-II 是头一个成形的，IPL-V 则是后来逻辑理论机程序所用的那一版。1956 年初它就在 Johnniac 上跑起来了，定理证明程序也是用它写出来的。年份咱们照信里写成 1955 到 1956 年，只记单独一个年份会记错。

Jeff Shrager 后来做代码考古，在那篇《Executable Archaeology》里给 IPL 的本领开过一张清单，说它带来了表操作、动态内存分配、把符号当一等对象、递归和高阶函数 <RefLink :id="3" preview="Shrager, Executable Archaeology, arXiv:2603.13514，二手转述" />。笔者要多提醒一句，这是转述，写这篇考古论文的人不在场，可清单上的头一项和当事人自己的信对得上，两边说的是同一件事。

## P-954 给一张表立的要求

设计文档比回忆更硬。Newell 和 Shaw 1957 年 1 月的 RAND 报告 Programming the Logic Theory Machine（编号 P-954）里，给表立了几条明文要求 <RefLink :id="2" preview="Newell 与 Shaw, Programming the Logic Theory Machine, RAND P-954, 1957" />。笔者把扫描件里的原话逐条译过来：表里可以套表，表的表、表的表的表都可以。任何时刻、以任何方式往表里增加、删除、插入、重排数据都应当可行，比如既能往表头加，也能往表尾加。同一条数据应当能同时出现在任意多张表上。

第二条咱们多说一句。往表头加和往表尾加都得行，写进要求是 1957 年的事，落到今天就是 `std::list` 的 `push_front` 和 `push_back`。头插为什么便宜，[插删只改指针](03-linked-list-insert-erase.md)拿计时数据算过，只改两张纸条，老节点一个不搬。

咱们再看第三条。同一条数据同时挂多张表，靠的正是节点散落堆上、各带一张纸条的写法，谁也不用复制谁，纸条指过去就是了。您在[节点与指针：把连续拿掉](02-node-and-pointer.md)里搭的那个零件模型，天生就能满足它。

P-954 还有一条要求给了递归，说进程应当可以隐式定义，比如用递归来定义。咱们由此看清链表在 IPL 里的地位，它比数据结构更靠底。笔者转述考古论文的说法，IPL-V 系统里连压栈弹栈的栈机制，本身都是拿链表实现的 <RefLink :id="3" preview="Shrager, Executable Archaeology, arXiv:2603.13514，二手转述" />。按这个说法，链表在 IPL 里是比栈更靠底的一层。

## McCarthy 1960 年接了过去

线到 1960 年换了一个人接着拉，咱们接着往下看。John McCarthy 在 Communications of the ACM 上发表了 Recursive Functions of Symbolic Expressions and Their Computation by Machine, Part I，登在 3 卷 4 期 184 到 195 页 <RefLink :id="4" preview="McCarthy, 1960, CACM 3(4):184–195" />。论文里写 IBM 704 上怎么表示符号表达式（论文里叫 S 表达式）的时候，他自己明说，用的是 “list structures similar to those used by Newell, Shaw and Simon”，与 Newell、Shaw 和 Simon 所用的类似的表结构。这句话是当事人自己认的师承，比任何后人归纳都硬。

咱们再看他定义的 cons。cons 拿两样东西拼成一个序对，car 取前一半，cdr 取后一半，论文里给了 `car [cons [x; y]] = x` 这类等式。序对一个接一个串起来，就是链表，cons 单元换了个数学外衣，里头还是节点加纸条。Lisp 的起点就在这里，链表跟着进了此后几乎所有讲符号处理的书。

## Knuth 的注记，按转述引

书面的归纳也有。Knuth 写过 The Art of Computer Programming，咱们要引的是第一卷里的 2.6 节，作者在那里专写历史与书目。注记说，链接内存技术真正诞生于 Newell、Shaw 和 Simon 的工作，也就是他们开始用机器研究启发式问题求解的时候 <RefLink :id="5" preview="Knuth, TAOCP Vol.1, §2.6，经 Stack Exchange 转录，二手" />。这句咱们得交代来路，书页笔者没有翻开，摘录取自 Computer Science Stack Exchange 上对书页原文的转录，页码在第三版 457 到 458 页。同一处转录还提到一件更早的事，链表的现代形式，据称最早见于 1953 年，Peter Luhn 在 IBM 701 上做的链式哈希表。一个说诞生于三个人的工作，一个说现代形式更早，两句话怎么调和，笔者没有读到书页原文，裁不了，照实摆在您面前。

## 自己搭一组最小的原语

来历讲完，咱们照 IPL 的思路搭一组最小的表处理原语，把 P-954 里关于加数据和共享数据的两条要求落到手上。程序在 `code/examples/vol3/primer_18_hist_ipl.cpp`，`cons` 造格子，取头取尾各一行，串接靠把最后一格的纸条改写，末了再验证同一条数据同时挂两张表：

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

咱们把围栏念一遍。头三行是造表和取头取尾，表 (A B) 取头得 A，取尾剩 (B)。第四行是串接，C 接到 ab 尾上，纸条改了一处，其余格子原地没动。最后两行是 P-954 给出的要求的活样本，新表 z 的头是 Z，它的纸条直接指向 ab 的头一格，(A B C) 三个格子一个都没复制，两张表共用它们，ab 自己原样还能遍历一遍。六行输出把 1957 年写在纸面上的加数据与共享数据两条要求走了一遍。

## 叫法的悬案

还有一处空档照实交代。1950 年代中期的 RAND 文档通篇写的是 lists 和 list structures，Simon 与 Newell 的信里也是拿 list structures 组织内存，今天的叫法 linked list 是后来才通行的。至于谁头一个写出 linked list 这个词、在哪一年，笔者核过的材料没有一处给出人名和年份，这里照悬案处理，不下断言。您读到有人一口咬定词的发明者时，可以多问一句出处。

回过头看，IPL 的 list structure 和今天 `std::list` 的节点加指针，是同一个思路的两种写法，这是笔者的判断，机制本身的价钱[插删只改指针](03-linked-list-insert-erase.md)已经算清了。链表管的是顺着找下一个，还有一类活只关心最后进来、头一个出去，栈和队列的来历是另一条线，咱们到[栈与队列的来历](19-history-stack-queue.md)里接着讲。

<ReferenceCard title="参考文献">
  <ReferenceItem
    :id="1"
    author="Herbert A. Simon, Allen Newell"
    title="Information Processing Language V on the IBM 650"
    publisher="Stanford University Libraries, Stanford Stacks"
    :year="1984"
    chapter="1984 年 5 月 4 日致 Cuthbert Hurd 的信及随附文章，当事人回忆"
    url="https://stacks.stanford.edu/file/druid:cr262jy3502/cr262jy3502.pdf"
  />
  <ReferenceItem
    :id="2"
    author="Allen Newell, J. C. Shaw"
    title="Programming the Logic Theory Machine"
    publisher="RAND Corporation"
    :year="1957"
    chapter="报告 P-954，1 月 11 日，对表与进程的要求（bitsavers 扫描件）"
    url="https://www.bitsavers.org/pdf/rand/ipl/P-954_Programming_The_Logic_Theory_Machine_Jan57.pdf"
  />
  <ReferenceItem
    :id="3"
    author="Jeff Shrager"
    title="Executable Archaeology: Reanimating the Logic Theorist from its IPL-V Source"
    publisher="arXiv"
    :year="2026"
    chapter="arXiv:2603.13514，二手转述，IPL 的能力清单与 IPL-V 的栈实现"
    url="https://arxiv.org/abs/2603.13514"
  />
  <ReferenceItem
    :id="4"
    author="John McCarthy"
    title="Recursive Functions of Symbolic Expressions and Their Computation by Machine, Part I"
    publisher="Communications of the ACM"
    :year="1960"
    chapter="3(4):184–195（作者本人 Stanford 页面的重排版，卷期页码经 Crossref DOI 元数据核对）"
    url="https://www-formal.stanford.edu/jmc/recursive.pdf"
  />
  <ReferenceItem
    :id="5"
    author="Donald E. Knuth"
    title="The Art of Computer Programming, Volume 1: Fundamental Algorithms"
    publisher="Addison-Wesley"
    :year="1997"
    chapter="第 3 版 §2.6，pp. 457–458，转引自 Computer Science Stack Exchange 对书页的转录，二手"
    url="https://cs.stackexchange.com/questions/108958/the-origin-of-list-data-structure"
  />
</ReferenceCard>

这篇的五条出处里，1984 年的信、P-954 报告和 McCarthy 的论文，笔者读的是原文一手，arXiv 那篇考古论文是转述，Knuth 的注记连书都没翻开，用的是 Stack Exchange 的转录，全篇按转述标明。词的来历照悬案写了，没冒充有答案。
