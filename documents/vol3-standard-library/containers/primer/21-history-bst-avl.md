---
title: "二叉搜索树与 AVL：三篇论文和两棵树"
description: "来历篇接在旋转之后：二叉搜索树的插入法最早见于 1960 到 1962 年的三篇论文，Windley、Booth 与 Colin、Hibbard 三拨人各自发表，Knuth 的判词是 seems to have，看起来互相独立。平衡要等到 1962 年，Adelson-Velskii 与 Landis 在苏联科学院报告上发表的俄文短文，开篇自己写了查找和插入只要 C·lg N 的动作，还给了树高的界。俄文原文整篇核到一手，三篇 BST 论文只核到书目和 Knuth 的转述，各句的几手都标在正文里，配一个核树高界的最小复现。"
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
  - "二叉搜索树：有序为什么要长在树上"
  - "旋转：把歪的树扶正"
related:
  - "红黑树与 B 树：Bayer 的两篇"
  - "AVL 还是红黑树"
cpp_standard: [11]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 二叉搜索树与 AVL：三篇论文和两棵树

[旋转：把歪的树扶正](13-rotation-avl.md)把一千个节点从一千层压到十层，讲 AVL 的时候交代过，AVL 的来历另有一篇专文，就是这一篇。咱们在[二叉搜索树：有序为什么要长在树上](12-binary-search-tree.md)里种过树，在讲旋转的那一篇里转过树，两篇都没问的问题是：把数据长成树来查这个想法是谁发表的，往树上加一条不许歪的约束、歪了就转的又是谁。答案落在 1960 到 1962 年的几篇论文上，这一篇把它们按年排开，哪句是几手，正文里句句标着。

## 麻烦出在插上

把麻烦用最一般的写法摆出来。一批数据要按大小查，又要不断往里添新的，您拿一个排好序的数组，查是快了，二分几步到位，可往中间插一条就得把后头全体挪一格。换成不排序的线性表，插是方便了，查又退回从头比到尾。两头凑不拢，当年做检索和排序的人手里都压着这个问题。Knuth 在书里数这段历史的时候，开口说的就是树查找的办法在 1950 年代被好几个人各自发现，原话是 “The tree search methods of this section were discovered independently by several people during the 1950s”，咱们一字没改抄给您 <RefLink :id="1" preview="Knuth, TAOCP Vol.3 §6.2.2 p.446 历史注记，书页扫描件" />。这么多人不约而同往树上想，可见卡住的不是某一个人。

树怎么解这个两头凑不拢，咱们在[二叉搜索树：有序为什么要长在树上](12-binary-search-tree.md)里讲过机制：左小右大立起结构，插一个 key 顺着树走一趟，走到空位挂上去，查和插都跟树的高度走。剩下的麻烦咱们量过了，高度由插入顺序说了算，讲机制那篇里量出来的一条一千层的链就是证据，旋转那一篇开头转述过它。

## Knuth 数过的那几拨人

书面归纳有一段现成的骨架。Knuth 写过 The Art of Computer Programming，第三卷 6.2.2 节的末尾有历史注记，咱们把扫描件里的原话逐层译给您 <RefLink :id="1" preview="Knuth, TAOCP Vol.3 §6.2.2 p.446 历史注记，书页扫描件" />。他说 1952 年 8 月 A. I. Durney 的一份未发表备忘录里已经描了树插入的雏形，更早还有 D. J. Wheeler 的多路变体，二叉形式的插入则出自 C. M. Berners-Lee，文章载 The Computer Journal 1959 年第 2 卷，第 5 页。已发表的最早描述落在三篇上，咱们把刊物和卷页抄齐：Windley 载 The Computer Journal 1960 年第 3 卷 84 到 88 页，Booth 与 Colin 载 Information and Control 1960 年第 3 卷 327 到 334 页，Hibbard 载 Journal of the ACM，1962 年第 9 卷，13 到 28 页。

人名上有一处笔者的提醒。那段扫描件把 1952 年备忘录的作者拼作 Durney，别的材料里常见的拼法是 Dumey，一个字母之差，[哈希：1953 年 Luhn 的备忘录](20-history-hashing.md)里碰到的正是同一个人和同一个矛盾，咱们照那边定下的处理办法，两处拼法原样并记，正文取流传更广的拼法时注明变体。

Knuth 自己的口气咱们也要端给您。他说这几个人 “seems to have developed the method independently of the others”，看起来是彼此独立地想出了同一个办法。他查过史料还得保留一个 seems，您读到别人把这个说法写成定论时，可以多问一句他凭什么。

## 三篇论文，三副侧重

三篇的题目咱们照 Crossref 的元数据抄。Windley 那篇叫 Trees, Forests and Rearranging，载 The Computer Journal <RefLink :id="2" preview="Windley, 1960, The Computer Journal 3(2):84–88，Crossref 元数据逐字段核对" />。Booth 与 Colin 那篇叫 On the Efficiency of a New Method of Dictionary Construction，载 Information and Control <RefLink :id="3" preview="Booth 与 Colin, 1960, Information and Control 3(4):327–334，Crossref 元数据逐字段核对" />。Hibbard 那篇题目最长，叫 Some Combinatorial Properties of Certain Trees With Applications to Searching and Sorting，载 Journal of the ACM <RefLink :id="4" preview="Hibbard, 1962, Journal of the ACM 9(1):13–28，Crossref 元数据逐字段核对" />。题名摆在一起您就看得出来，三篇的题名都不落在某一种数据结构上。

Knuth 还补了一句对三篇的判词，咱们给您翻译过来，说三篇各自用不同的办法推导了平均比较次数。随后他又数了三篇各自的侧重，Windley 详细讨论了拿树插入做排序，Booth 与 Colin 讨论了把前 2ⁿ−1 个元素（2 的 n 次方减一）预置成一棵完全平衡树的效果，Hibbard 提出了删除的想法，还把树插入的分析跟快速排序接上了。三篇里只有 Hibbard 那篇登得晚，1962 年才见刊，跟 AVL 论文是同年。

有一句要交代的话。按 Knuth 的转述，三篇都是树插入法的最早发表描述，平衡是另一篇论文的事，两拨人两棵树，年份却贴得很近，咱们把两拨人分开记。

## 苏联科学院报告上那四页

平衡登场的地点在莫斯科。1962 年，G. M. Adelson-Velskii 与 E. M. Landis 在苏联科学院报告（Doklady Akademii Nauk SSSR）第 146 卷第 2 期 263 到 266 页发表了一篇四页的短文，俄文原题叫 Один алгоритм организации информации，直译过来是一个组织信息的算法 <RefLink :id="5" preview="Adelson-Velskii 与 Landis, 1962, Dokl. Akad. Nauk SSSR 146(2):263–266，mathnet.ru 全文" />。文章的呈交日期论文首页写着，1962 年 4 月 17 日，由 Петровский 院士推荐，这个日期比期刊卷期给得更准。英文译本载 Soviet Mathematics Doklady 第 3 卷 1259 到 1263 页，译者 Myron J. Ricci，译本出处笔者是从 NIST 算法词典和 Knuth 的书页两处独立读到的，两处一致，译本本身的页面没能取得，按二手记 <RefLink :id="6" preview="NIST 算法词典 AVL tree 条目，二手" />。

树的名字也有出处。NIST 词典的条目写着，这个名字取自两位发明人，Adelson-Velskii 和 Landis。这句是二手说法，词典的原话笔者核过，发明人本人的文章里有没有自称过这个名字，咱们没有证据，不敢替他们安。

## 论文开篇自己把话写了

短文的分量在开篇第一句就压出来了。俄文原文笔者整篇读的是 mathnet.ru 存档的 PDF，有文字层，开篇把查找（поиск）和插入（занесение）两个动作合在一处，量词的说法逐字摘给您：«за С lg N действий»，译过来，两个动作都只要 C·lg N 量级的动作，原句在后头补了 N 的含义，N 是已经入库的元素数。查找和插入两件事搁进同一句承诺里，正是开头那个两头凑不拢的麻烦的正面回答。

平衡的定义论文里也给了白纸黑字，咱们把收尾的说法照原文抄下来：«не более чем на единицу»，不超过一。译过来，合格的树要求每个格子，左枝的长跟右枝的长相差不超过一。定义落到今天的实现上，就是咱们在[旋转：把歪的树扶正](13-rotation-avl.md)里那个随身带高度、左右相减不超过一就要转的节点，判据是论文自己写的，咱们照着编的码。

树不会歪到哪去，论文也算给您看了。文中引理给出，合格的树最大枝长不超过 (3/2)·log₂(N+1)，证明走的是递推 Nₙ = Nₙ₋₁ + Nₙ₋₂ + 1，和 Fibonacci 数的递推是同一个形状。Knuth 第三卷 6.2.3 节的 Theorem A 把界磨得更细：N 个内节点（不算叶子）的平衡树，高介于 lg(N+1) 与 1.4404·lg(N+2) 减 0.3277 之间 <RefLink :id="1" preview="Knuth, TAOCP Vol.3 §6.2.3 p.460 Theorem A" />。他还给这篇短文留了一句评语，“A very pretty solution to the problem of maintaining a good search tree”，维护一棵好用的查找树的问题，得到了一个非常漂亮的解。

## 把界落到手上

来历讲完，咱们把树高的界拿程序核一遍，程序在 `code/examples/vol3/primer_21_hist_avl_bound.cpp`。它是一棵按论文判据写的 AVL 树，顺序插入 1 到 N，打印实际树高和 Theorem A 两条界的值：

```terminal
$ g++ -std=c++23 -O2 primer_21_hist_avl_bound.cpp -o primer21
$ ./primer21
N=10    height=4   lg(N+1)=3.46  upper=4.84
N=100   height=7   lg(N+1)=6.66  upper=9.28
N=1000  height=10  lg(N+1)=9.97  upper=14.03
```

三行输出咱们逐行念。树高全数落在下界 lg(N+1) 和上界 1.4404·lg(N+2) 减 0.3277 之间，论文的承诺在程序里兑现，本机 g++ 16.2.1 真跑。N 等于 1000 时高度恰好是 10，[旋转：把歪的树扶正](13-rotation-avl.md)里那棵转了 990 次的树，高度跟这里的实测对得上，两个程序是分头写的，数字碰出了同一个。

## 没核到的照实交代

空档有四处，照实交代。头一件，三篇 BST 论文的全文笔者没能翻开，出版社页面拦着，能核到一手的是 Crossref 的书目和 Knuth 书页扫描件的历史注记，三篇正文里说了什么，只有 Knuth 的转述。第二件，AVL 论文的英文译本只核到出处的记载，译本原文没见到，正文里关于论文内容的每句话，出自的都是俄文原文。第三件，三篇各自推导的平均比较次数具体是多少，Knuth 书里另有给法，那一页笔者没核到，正文里一个数都没写。第四件，Knuth 的引文出自第三方网站托管的第 2 版扫描件，archive.org 的官方扫描受限打不开，扫描件是第 2 版的版式，页码跟 1973 年第 1 版可能差一两页，咱们引用时用的页码照扫描件抄。

回看两棵树，三篇论文发表的是树插入法，莫斯科那四页给它加上了不许歪的约束，今天的 `std::map` 底下就踩着一棵带约束的树。AVL 管得紧，标准库挑的却是管得松的红黑树，红黑树和 B 树的来历，咱们到[红黑树与 B 树：Bayer 的两篇](22-history-red-black-b-tree.md)里接着讲。

<ReferenceCard title="参考文献">
  <ReferenceItem
    :id="1"
    author="Donald E. Knuth"
    title="The Art of Computer Programming, Volume 3: Sorting and Searching"
    publisher="Addison-Wesley"
    :year="1998"
    chapter="第 2 版（1998）§6.2.2 p.446 历史注记与 §6.2.3 p.460 Theorem A，第三方托管的 §6.2 全节扫描件（文件名标 1973，页码与第 2 版一致），一手读扫描件"
    url="https://rtheunissen.github.io/bst/docs/references/1973_knuth_taocp_vol_3_section_6.pdf"
  />
  <ReferenceItem
    :id="2"
    author="P. F. Windley"
    title="Trees, Forests and Rearranging"
    publisher="The Computer Journal"
    :year="1960"
    chapter="3(2):84–88，同年 2 月；题名卷期页码经 Crossref DOI 元数据逐字段核对，一手，论文全文未打开"
    url="https://doi.org/10.1093/comjnl/3.2.84"
  />
  <ReferenceItem
    :id="3"
    author="A. Booth, A. J. T. Colin"
    title="On the Efficiency of a New Method of Dictionary Construction"
    publisher="Information and Control"
    :year="1960"
    chapter="3(4):327–334；题名卷期页码经 Crossref DOI 元数据逐字段核对，一手，论文全文未打开"
    url="https://doi.org/10.1016/S0019-9958(60)90901-3"
  />
  <ReferenceItem
    :id="4"
    author="Thomas N. Hibbard"
    title="Some Combinatorial Properties of Certain Trees With Applications to Searching and Sorting"
    publisher="Journal of the ACM"
    :year="1962"
    chapter="9(1):13–28，同年 1 月；题名卷期页码经 Crossref DOI 元数据逐字段核对，一手，论文全文未打开"
    url="https://doi.org/10.1145/321105.321108"
  />
  <ReferenceItem
    :id="5"
    author="G. M. Adel'son-Vel'skii, E. M. Landis"
    title="Один алгоритм организации информации"
    publisher="Доклады Академии наук СССР"
    :year="1962"
    chapter="146(2):263–266，1962 年 4 月 17 日呈交；mathnet.ru 官方存档全文 PDF，俄文原文一手逐字摘录"
    url="https://www.mathnet.ru/eng/dan26964"
  />
  <ReferenceItem
    :id="6"
    author="Black, Paul E. (ed.)"
    title="AVL tree, Dictionary of Algorithms and Data Structures"
    publisher="NIST"
    :year="2026"
    chapter="2026 为访问年份，二手：英文译本出处（Soviet Math. Doklady 3:1259–1263，译者 Myron J. Ricci）与树名取自两位发明人的注记，译本原文未核"
    url="https://xlinux.nist.gov/dads/HTML/avltree.html"
  />
</ReferenceCard>

咱们跟您交个底。这篇的六条出处里，三篇 BST 论文核到的是 Crossref 书目元数据，AVL 论文核到的是 mathnet.ru 的俄文全文，Knuth 的两段读的是第三方托管的书页扫描件，NIST 词典一处是二手。三篇的正文、英译本的原文、平均比较次数的具体数值，几件都没核到，正文里照空档写了，Durney 与 Dumey 的拼法矛盾，照[哈希：1953 年 Luhn 的备忘录](20-history-hashing.md)的处理原样并记。
