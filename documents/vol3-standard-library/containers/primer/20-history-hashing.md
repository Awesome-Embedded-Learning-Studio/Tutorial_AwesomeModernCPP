---
title: "哈希：1953 年 Luhn 的备忘录"
description: "来历篇接在栈与队列之后：按值直接算出位置的想法，据 Knuth 转述出自 Hans Peter Luhn 1953 年 1 月的 IBM 内部备忘录，原件没有公开版本。已发表的第一篇链地址文献是 Dumey 1956 年谈取模质数，开放寻址的纸面出处是 Peterson 1957 年的 Addressing for Random-Access Storage，hash 这个词当黑话流通了十几年，到 1960 年代末才见于出版物，谁先刊印有两说。每句事实标了出处和几手，Knuth 的保留口气原样保留。"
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
  - "哈希函数：把 key 算成下标"
  - "冲突：链地址与开放寻址"
related:
  - "装填因子与 rehash"
  - "二叉搜索树与 AVL：三篇论文和两棵树"
cpp_standard: [11]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 哈希：1953 年 Luhn 的备忘录

[栈与队列的来历](19-history-stack-queue.md)收尾时咱们留了个话头，栈和队列管进出的次序，还有一类活要的是按值直接找到位置。按值找位置的两套路数，[哈希函数：把 key 算成下标](09-hash-function.md)和[冲突：链地址与开放寻址](10-hash-collision.md)已经把机制跑遍了，本篇回头问来历：把 key 算成下标的想法是哪一年、被谁记下来的，链地址和开放寻址各从哪篇纸面文献里出来，hash 这个词又走了多久才登堂入室。这一篇的证据底子要跟您交待在门口，一手文献少，多数叙述是 Knuth 和后人史学的转述，哪句是几手，正文里句句标着。

## 一大批记录里找一条，得比到什么时候

麻烦是什么样子，咱们从文献题名里看。Peterson 1957 年的论文题名叫 Addressing for Random-Access Storage，给随机访问存储器编地址 <RefLink :id="5" preview="Peterson, 1957, IBM J. Res. Dev. 1(2):130–146，题名与卷期页码经 Crossref 核对" />，编地址之所以成问题，前提就是记录批量大、存放的地方不能逐条翻。两年后 de la Briandais 在西部联合计算机会议（WJCC）论文集里转述 Peterson 的方案，开口就是它 “greatly reduces the lookup time” when it can be applied，在能用得上的场合大大缩短查表时间 <RefLink :id="6" preview="de la Briandais, 1959, WJCC 论文集 p.295 正文，bitsavers 扫描件一手" />。缩短的正是从头逐条比的功夫。当年的人手里缺一个办法，不逐条比，直接从 key 算出它该待的位置。

## 把想法记下来的那个人叫 Hans Peter Luhn

答案的最早记录落在 IBM 的一份内部备忘录上。Knuth 写过 The Art of Computer Programming，哈希的历史在第三卷 6.4 节，开口的措辞咱们得原样端给您。他说，哈希的想法 “appears to have been originated”，看起来出自 H. P. Luhn，此人在 1953 年 1 月写了一份 IBM 内部备忘录 <RefLink :id="1" preview="Knuth, TAOCP Vol.3 §6.4 p.547 的原话，经 NIST 算法词典逐字转引" />。appears to 的口气笔者不肯替 Knuth 抹掉，他查考了史料，落到纸面的判断仍带着保留，这个口气咱们照搬。备忘录本身是 IBM 内部文件，没有公开版本，您我读到的每一句转述，追到底都通到 Knuth 写下的 6.4 节。

链地址的源头也被记在同一份备忘录里。维基百科 Hash table 条目的 History 节写得明白，1953 年 1 月 Luhn 的备忘录用了 hashing with chaining，哈希配链地址 <RefLink :id="2" preview="维基百科 Hash table 条目 History 节，二手，其句引 Knuth 第 3 卷 p.547" />。咱们在[冲突：链地址与开放寻址](10-hash-collision.md)里搭过的模型，格子数组、每个格子后头拖一条链，据转述，1953 年的纸上已经画着它了。

## 印出来的第一篇落在 Dumey 名下

备忘录没公开，公开文献里的头一篇链式哈希是别人的。维基同节写，hashing with chaining 的首篇发表文献归于 Arnold Dumey，他谈的是拿除以质数取余数当哈希函数 <RefLink :id="2" preview="维基 Hash table History 节，二手，首篇发表归于 Dumey 一句引 Konheim p.15" />，那篇文章载 Computers and Automation 第 5 卷 6 到 9 页，1956 年 12 月。年份咱们要摆正，1956 是最早的发表，给链地址断出提出年就把它安错了地方，想法在 1953 年的备忘录里已经在了。

这个人名还有一处小插曲。1959 年 WJCC 论文集第 76 页的脚注里，同一篇文章的作者拼作 A. I. Durney，跟 Arnold Dumey 差了中间两个字母 <RefLink :id="6" preview="WJCC 1959 论文集 p.76 脚注，写作 Durney" />。两处拼写笔者都翻到了，大概率是同一个人，正文取流传更广的 Dumey，变体在这儿记一笔，您在别的材料里碰上 Durney 别当成了两个人。

## Peterson 把空位腾在表里头

链地址之外的另一条路晚一年上了纸面。W. W. Peterson 1957 年 4 月在 IBM Journal of Research and Development 上发表 Addressing for Random-Access Storage，第 1 卷第 2 期 130 到 146 页 <RefLink :id="5" preview="Peterson, 1957, IBM J. Res. Dev. 1(2):130–146" />。论文全文在付费墙里，笔者没能翻开，可是 1959 年 de la Briandais 的转述把方案的形状讲清楚了：把关键词的数字随机化，得到一个数，它指出该条记录该存进内存的哪个点，要是那个点已经被占了，就放进挨着的下一个空位，查找时把同样的随机化重算一遍，从算出的那个点起顺着当初的方向找 <RefLink :id="6" preview="de la Briandais, 1959, WJCC p.295 对 Peterson 方案的转述" />。位置被占就顺次往下挪，这画的就是咱们在[冲突：链地址与开放寻址](10-hash-collision.md)里跑过的线性探测。

术语的名字也有交待。维基 Hash table 条目引 Konheim 的书说，open addressing 这个词出自 Peterson，就是他在上面的文章里造的 <RefLink :id="2" preview="维基 Hash table History 节引 Konheim p.15，open addressing 一词出自 Peterson" />。这句是二手转述，Konheim 的书笔者没有读过，照实标给您。

## 同一个年代，IBM 里头不止一双手在动

Luhn 之外，1950 年代中期的 IBM 里哈希已经多处冒头，维基同节引 Goodrich 与 Tamassia 教科书，给了一份群像，咱们抄给您：开放寻址最早的例子出自 A. D. Linh，依据是 Luhn 的备忘录。同期 Gene Amdahl、Elaine M. McGraw、Nathaniel Rochester、Arthur Samuel 为 IBM 701 的汇编器实现了哈希，线性探测归于 Amdahl，Andrey Ershov 独立地想到了它 <RefLink :id="2" preview="维基 Hash table History 节引 Goodrich–Tamassia 教科书，二手群像" />。整段全是转述，原文笔者一份都没摸着，抄在这里只为您知道，当年 IBM 里不止 Luhn 一个人在往这个方向想，谁早谁晚咱们不替他们排座次。

## Luhn 自己署名印出来的那篇，讲的是索引

有意思的是，Luhn 本人公开印出来的成名之作讲的不是哈希表。1960 年 10 月，他署名的 Key word-in-context index for technical literature (KWIC index) 登在 American Documentation 上，第 11 卷第 4 期，288 到 295 页。它还有另一个身份。Luhn 1959 年 8 月在 IBM 写过报告 RC-127，登出来的期刊版就是它 <RefLink :id="4" preview="Luhn, 1960, American Documentation 11(4):288–295，KWIC 索引" />。摘要里有一句咱们很想端给您，他说文献索引分不分新与旧，取决于 the willingness of the user to trade perfection for currency，用户愿意拿完美换时效 <RefLink :id="4" preview="Luhn KWIC 论文摘要" />。摘要是笔者经 Semantic Scholar，一个论文索引网站，转录拿到的。给新文献做的通报索引要快，完美可以缓一缓，所以关键词带上下文、完全由机器生成、随时跟着新文献更新，就是他主张的做法。

有一道界线咱们得划清。摘要里没有出现哈希两个字，摘要能撑住的只是 KWIC 是机器生成的关键词索引，KWIC 系统用了哈希地址的说法出自后人史学，咱们不把它写成论文自己的话。旁证倒有一处，能说明这项工作当年就被工业界接了过去，1961 年 IBM 自己的检索手册书目里已经列着 RC-127 报告，笔者是从 bitsavers，一个存档老计算机文档的网站，存的手册扫描件书目里核到的，算一手 <RefLink :id="8" preview="IBM, Index Organization for Information Retrieval, C20-8062, 1961，书目页" />。

## hash 这个词，黑话当了十几年才出版

概念在前，词在后，时间线到这儿最耐琢磨。经维基转述的 Knuth 考证说，Luhn 1953 年的备忘录里有概念没有术语，hash 一词到 1960 年代末才见于出版物，落在 Herbert Hellerman 的 Digital Computer System Principles 里，在那之前它早就是业内口口相传的黑话 <RefLink :id="3" preview="维基 Hash function 条目 Origin of the term 段，转述 Knuth 的考证" />。另有一条转述把出版起点记在别处，维基引 Goodrich 与 Tamassia 的教科书说，hashing 一词头一次刊印是在 Robert Morris 的文章里，那篇 Scatter storage techniques 载 Communications of the ACM 第 11 卷第 1 期 38 到 44 页，1968 年 1 月 <RefLink :id="7" preview="R. Morris, 1968, CACM 11(1):38–44，卷期页码经 Crossref 核对" />。两条转述一处指 1960 年代末的一本书，一处指 1968 年的一篇论文，笔者的书和论文都没翻开，谁算头一个印出来的，这里不下断言，两说都摆在您面前，共同点倒是稳的，术语比概念晚了十几年才落纸面。

## 三件事咱们没核到

空档有三处，照实交代。头一件，Luhn 1953 年备忘录的原件是 IBM 内部文件，没有公开版本，全篇关于它的叙述都出自 Knuth 6.4 节和后人史学的转述，笔者够不到一手。第二件，坊间常说 hash 取的是烹调里剁碎的比方，把 key 剁碎再撒进格子，这个比方的出处笔者翻过的材料里没有一处明写，它讲不讲得通您自己掂量，出处是没有的。第三件就是上文记下的那个 Dumey 与 Durney 之差，两处原始文本各执一词，咱们取了主流拼法，没敢裁死。您读到有人把这三件事写成定论，可以多问一句出处。

## 哈希表后来的模样

线接到今天就好认了。链地址成了 C++ 标准库的选择，cppreference 对 `std::unordered_map` 的引用与指针失效规则，把元素安在重排也不挪位置的节点里，[冲突：链地址与开放寻址](10-hash-collision.md)里咱们翻 libstdc++ 头文件核过它的节点形状，链地址的身份是从头文件里翻出来的。开放寻址也没闲着，Python 的字典走的是开放寻址，[冲突：链地址与开放寻址](10-hash-collision.md)里咱们翻 CPython 的注释核过。表什么时候扩、扩一次多贵，[装填因子与 rehash](11-load-factor-and-rehash.md)里算过。

哈希表把按值查找做到了平均常数时间，可它有个天生的脾气，不记次序。有序还想要快，得换一拨人和一批论文，三拨人在 1960 年前后各自发表了二叉搜索树的插入法，平衡要等到两年后的 AVL 树，咱们到[二叉搜索树与 AVL：三篇论文和两棵树](21-history-bst-avl.md)里接着讲。

<ReferenceCard title="参考文献">
  <ReferenceItem
    :id="1"
    author="Donald E. Knuth"
    title="The Art of Computer Programming, Volume 3: Sorting and Searching"
    publisher="Addison-Wesley"
    :year="1998"
    chapter="第 3 版 §6.4, p.547，哈希历史的起句，书页笔者未读到，逐字引文转引自 NIST 算法词典 hash table 条目的 Historical Note，二手"
    url="https://xlinux.nist.gov/dads/HTML/hashtab.html"
  />
  <ReferenceItem
    :id="2"
    author="Wikipedia contributors"
    title="Hash table, History"
    publisher="Wikipedia"
    :year="2026"
    chapter="二手：Luhn 备忘录用哈希配链地址、open addressing 一词出自 Peterson（引 Konheim《Hashing in Computer Science》p.15）、Linh 与 IBM 701 汇编器群像（引 Goodrich–Tamassia 教科书）"
    url="https://en.wikipedia.org/wiki/Hash_table"
  />
  <ReferenceItem
    :id="3"
    author="Wikipedia contributors"
    title="Hash function, Origin of the term"
    publisher="Wikipedia"
    :year="2026"
    chapter="二手：转述 Knuth 对术语出处的考证，术语 1960 年代末见于 Hellerman 的书"
    url="https://en.wikipedia.org/wiki/Hash_function"
  />
  <ReferenceItem
    :id="4"
    author="H. P. Luhn"
    title="Key word-in-context index for technical literature (KWIC index)"
    publisher="American Documentation"
    :year="1960"
    chapter="11(4):288–295，同年 10 月，IBM 报告 RC-127（1959-08-31）的期刊版；卷期页码经 Crossref DOI 元数据核对，摘要文字经 Semantic Scholar 转录，均为二手渠道，论文全文未打开"
    url="https://doi.org/10.1002/asi.5090110403"
  />
  <ReferenceItem
    :id="5"
    author="W. W. Peterson"
    title="Addressing for Random-Access Storage"
    publisher="IBM Journal of Research and Development"
    :year="1957"
    chapter="1(2):130–146，同年 4 月；题名卷期页码经 Crossref DOI 元数据核对，一手，论文全文在付费墙内未打开"
    url="https://doi.org/10.1147/rd.12.0130"
  />
  <ReferenceItem
    :id="6"
    author="Rene de la Briandais"
    title="File Searching Using Variable Length Keys"
    publisher="Proceedings of the Western Joint Computer Conference"
    :year="1959"
    chapter="1959 年 3 月 3 到 5 日，旧金山，p.295 对 Peterson 方案的转述与 p.76 脚注（拼作 Durney），bitsavers 论文集扫描件，一手"
    url="https://www.bitsavers.org/pdf/afips/1959-03_%2315.pdf"
  />
  <ReferenceItem
    :id="7"
    author="R. Morris"
    title="Scatter storage techniques"
    publisher="Communications of the ACM"
    :year="1968"
    chapter="11(1):38–44，同年 1 月；卷期页码经 Crossref DOI 元数据核对，一手，原文页未打开，首次刊印 hashing 一词的说法转引自维基引 Goodrich–Tamassia"
    url="https://doi.org/10.1145/362851.362882"
  />
  <ReferenceItem
    :id="8"
    author="IBM"
    title="Index Organization for Information Retrieval (C20-8062)"
    publisher="bitsavers.org 存档扫描件"
    :year="1961"
    chapter="p.7 书目列出 Luhn 的 RC-127 报告，1961 年 IBM 手册已在引用该报告，一手读扫描件书目"
    url="https://www.bitsavers.org/pdf/ibm/generalInfo/C20-8062_Index_Organization_for_Information_Retrieval_1961.pdf"
  />
</ReferenceCard>

这篇的八条出处里，Peterson 与 Morris 的题名卷期、Luhn KWIC 的题名卷期是经 Crossref 元数据逐字段核过的一手记录，Crossref 是给论文登记 DOI 和题名卷期的机构，de la Briandais 的转述和 IBM 1961 年手册书目读的是 bitsavers 扫描件一手，其余全部是转述，Knuth 那句连书页笔者都没能翻开，取的是 NIST 词典的逐字转引，各句的几手都标在正文里了。备忘录原件、剁碎的比喻、Dumey 的拼法，三件照悬案写了，没冒充有答案。
