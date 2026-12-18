---
title: "红黑树与 B 树：Bayer 的两篇"
description: "来历篇接着 AVL 往下问：标准库底下那棵红黑树从哪来。B 树出自 Bayer 与 McCreight，1970 年 11 月 SIGFIDET 会议首次公开，期刊版晚近两年载于 Acta Informatica 1(3)，摘要自述索引的页组织成所谓的 B-trees，十万键的索引在 IBM 360/44 上实测过。Bayer 一个人在 1971 年做了二叉 B 树，1972 年 12 月给出对称二叉 B 树，摘要亲口说它是对 B 树的改造且真包含平衡树。红黑两色与染色条件出自 Guibas 与 Sedgewick 1978 年的 FOCS 论文，全文 PDF 核到一手，末尾配一个把红黑树解码回 2-3-4 树的最小复现。"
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
  - "红黑树：五条性质"
  - "二叉搜索树与 AVL：三篇论文和两棵树"
related:
  - "AVL 还是红黑树"
  - "B 树与磁盘"
cpp_standard: [11]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 红黑树与 B 树：Bayer 的两篇

[二叉搜索树与 AVL：三篇论文和两棵树](21-history-bst-avl.md)收尾时留了一个话头，AVL 管得紧，标准库挑的却是管得松的红黑树。[红黑树：五条性质](14-red-black-tree.md)里咱们见过它的颜色位，也见过 libstdc++ 里 `_Rb_tree` 这个类型名，两篇都没问的问题是：红黑树是从哪儿来的，它的前身为什么挂着 B 这个字母，B 树自己又是为了什么麻烦想出来的。答案落在同一位作者名下，Rudolf Bayer 在 1970 到 1972 年间连着发表了三篇，1978 年 Guibas 与 Sedgewick 接过去给了颜色。这一篇按年把它们排开，哪句是一手哪句是转述，句句标着。

## 大索引要住在磁盘上

咱们把时钟拨回 1970 年前后的机房。一个动态随机访问文件的索引，大到内存装不下，只能搁在外部存储上。Bayer 与 McCreight 论文摘要开头的假设，笔者照摘要原文译给您 <RefLink :id="2" preview="Bayer 与 McCreight, Acta Informatica 1(3) 文章页，摘要与书目" />：索引必须保存在某种准随机访问的后备存储上，比如磁盘或者磁鼓。索引太大，内存容不下，这是当年绕不开的硬约束。

摘要把解决办法的承诺也写明了。检索、插入、删除都能在 log_k I 量级的时间内完成，I 是索引的规模，k 是一个跟设备有关的自然数，取到合适的值时方案接近最优，空间利用率至少百分之五十，一般还要高得多。摘要末尾还压着实测：索引做到过十万键，一万五千键的索引在 IBM 360/44 配 2311 磁盘上平均每秒维护九次事务，十万键也能到至少四次。名字出处就在摘要里，咱们照原文译给您，索引的页被组织成一种特殊的数据结构，所谓的 B-trees。

## 休斯敦的会议走在前头，期刊版晚近两年

B 树的初次公开是在会议上。1970 年 11 月 15 到 16 日，ACM SIGFIDET（后来的 SIGMOD）研讨会在得克萨斯州休斯敦开会，Bayer 与 McCreight 的同名报告收进了会议文集 <RefLink :id="3" preview="SIGFIDET '70 会议文集条目，Crossref 著录，休斯敦，1970 年 11 月 15 至 16 日" />。期刊版是今天大家惯引的版本，Acta Informatica 第 1 卷第 3 期 173 到 189 页，1972 年 9 月刊出，收稿日期期刊页写着 1971 年 9 月 29 日。两个年份指的是两种版本，一份会议一份期刊，咱们分开记。两位作者当时的单位也核到了，Bayer 在普渡大学计算机系，McCreight 在施乐帕洛阿尔托研究中心（Xerox PARC）。

B 树长什么样、页里放几个键、半满怎么约定，这些定义的细节在论文正文里，正文笔者没能取得，Springer 的全文要订阅，ACM 的档案库拦着外访，所以本篇关于 B 树的每句话都出自官方页的摘要和书目，正文里的定义一个字没引。机制本身的展开也不在本篇，本卷 [B 树与磁盘](30-b-tree-and-disk.md) 另有专文。

## 中间的台阶和对称二叉 B 树

B 树和红黑树之间还垫着两级台阶，都记在 Bayer 1972 年那篇单作者论文的参考文献表里。头一级是 1971 年 11 月圣迭戈的 SIGFIDET 会议，Bayer 单独署名的 Binary B-trees for virtual memory，二叉 B 树把多路的页压成了二叉的形式。再过一年，1972 年 12 月，Acta Informatica 第 1 卷第 4 期 290 到 306 页登出了 Symmetric binary B-trees: Data structure and maintenance algorithms，收稿日期是 1972 年 1 月 24 日，期刊页脚注写着这项工作部分受美国国家科学基金会（NSF）资助，当时作者在普渡大学 <RefLink :id="1" preview="Bayer, Symmetric binary B-Trees, Acta Informatica 1(4):290–306，1972 年 12 月，文章页摘要" />。题名有一处容易引错，官方页和 Crossref（给论文登记 DOI 和题名卷期的机构）的元数据里 structure 都是单数，别处的转引有写复数的，咱们照官方的单数来。

对称指的是什么，摘要自己有交代。这类树用来维护有序数据集，随机插入、删除、查找都能在 log N 量级时间内完成，接下来两句笔者照原文直译：对称 B 树是对 Bayer 与 McCreight 以前描述过的 B 树的一种改造，这一类树真包含平衡树。头一句把家谱写在明处，前身就是那篇 B 树论文，第二句把 AVL 一类的平衡树也收编了进来，Guibas 与 Sedgewick 后来的论文里还替这句做了注脚，Bayer essentially showed that every AVL tree is a 2-3-4 tree，Bayer 实质上证明了每棵 AVL 树都是一棵 2-3-4 树（每个节点装一到三个键的 B 树，后面细说）。

## 1978 年，红和黑进了场

颜色是六年后的 Palo Alto 加上去的。1978 年 10 月，计算机科学基础年会（Annual Symposium on Foundations of Computer Science）的第 19 届文集在 IEEE 的文集里收了 Guibas 与 Sedgewick 的 A dichromatic framework for balanced trees，8 到 21 页 <RefLink :id="4" preview="Guibas 与 Sedgewick, 1978, 计算机科学基础年会（FOCS）第 19 届，8–21 页，作者站点 PDF 全文" />。页眉里写着两人当时的单位，Guibas 挂帕洛阿尔托研究中心，与 McCreight 期刊版署名的单位是同一处，另挂卡内基-梅隆，Sedgewick 挂布朗大学。全文 PDF 从 Sedgewick 本人站点取到，是老扫描件，自带文字识别（OCR）的文字层把不少字母认错了，比如 symmetric 认成 sylnmetric、Bayer 认成 J3ayer，咱们引的每句都对过页面再誊。

框架的第二个定义特征，摘要里那句话咱们照录再译：框架允许每个节点多出一个二进位，叫做节点的颜色，用来存平衡信息，他们选用的两个颜色是红和黑。红黑树通行的五条性质，在论文里的形态是三条染色条件外加一条解码定理，条件一外部节点（就是[红黑树：五条性质](14-red-black-tree.md)里说的空指针叶子）是黑的，内部节点可红可黑，条件二从任一内部节点到外部节点，各条路径含同样多的黑链，条件三从内部节点到外部节点的路径上不许连续出现两条红链。论文还从条件直接推出了高度界，没有两条红能相邻，所以任一节点出发最长路径与最短路径之比至多是 2，N 个内部节点的树最长路径不超过 2 lg N，lg 就是以 2 为底的对数。您在[红黑树：五条性质](14-red-black-tree.md)里见过的高度上限 2log2(n+1)，和论文这里的 2 lg N 是同一个推论导出的两个上界，差一个加一，NIST 词典给的形式化定义 <RefLink :id="6" preview="NIST 算法词典 red-black tree 条目，二手，2019 年修订" />，源头就是这里推的界。

名字这一层咱们照 NIST 词典的措辞说，不敢说满。词典条目写着，这些结构最初被叫做对称二叉 B 树，红黑的命名与解释由 Guibas 与 Sedgewick 给出。论文自己的话也印证前身。正文里点了一句名，原话说这些树 have been called “symmetric binary B-trees”，by R. Bayer。翻过来，这些树被 Bayer 称作对称二叉 B 树。复合词 red-black tree 在论文里并没有作为一个术语出现，原文通篇说的是给节点和链染红或黑，所以红黑树这个名字出自他们的话要打个折扣，颜色是他们的，词是后来叫开的。

## 同一棵树，两副画法

论文里把对应关系讲得直白，咱们译给您。2-3 树是最简单的一类 B 树，把节点扩到 4 节点（三个键四个孩子），两条红链凑进去就是一个满的 4 节点，满足条件一、二、三的二叉树可以唯一地解码成 2-3-4 树。红黑树本身就是对称二叉 B 树，换了一副二叉的画法，红色链把二叉世界里的节点捆成 3 节点和 4 节点。对应要留意一个分寸，Sedgewick 本人 2008 年在左倾红黑树那篇论文里写明，所有红黑树都是在二叉树里实现 2-3 或者 2-3-4 树 <RefLink :id="5" preview="Sedgewick, Left-leaning Red-Black Trees, 2008，作者站点 PDF" />，不加约束时对应不必是一一，加上左倾之类的约束才谈得上一一对应。

解码这件事咱们落到手上跑了一遍，程序在 `code/examples/vol3/primer_22_hist_rb_btree.cpp`。它把 1 到 10 顺序插进一棵红黑树，按层打印带颜色的树，再把红链并回去打印出 2-3-4 的画法（本机 g++ 16.2.1 真跑）：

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

围栏咱们念给您听。红黑画法里 8 是红的，它和黑父亲 6 捆成装着 6 和 8 的 3 节点，10 也是红的，和黑父亲 9 捆成装着 9 和 10 的 3 节点，方括号一合并，五层的红黑树并成了三层的 2-3-4 树，有的节点只装一个键，有的装两个键。十来个 key 不算什么大阵仗，要紧的是合并的动作跟论文说的一模一样，红链就是 3 节点和 4 节点内部的连接，解开颜色，B 树就回来了。

## 没核到的照实交代

空档有三处，照实写。头一处，Bayer 1972 与 Bayer 与 McCreight 1972 两篇期刊论文的正文全文笔者都没取得，能核到一手的是 Springer 官方页的摘要、书目和参考文献表，B 树的定义细节没逐字核过，所以本篇没有引正文。第二处，1970 年会议版的页码没核到，Crossref 的 ACM 著录只给了一个 107，别的材料里有按别的页码引的，笔者没有打开原书，这里不写。第三处，题名里 B 这个字母取自什么，balanced 也好 Bayer 也好，两位作者本人在可取得的材料里没给解释，悬案照悬案挂，咱们不替他们回答。

回看这八年，1970 年的 B 树为磁盘上的大索引而生，1971 和 1972 两篇把它压成二叉，1978 年红黑两色定了下来，今天标准库里用的就是它。`std::map` 底下 `_Rb_tree` 那个颜色位，往上数，源头就是休斯敦会议文集里收录的索引方案。树上的结构到这儿讲完了，下面换一个只管谁最大谁最小的结构，堆的来历落在 1964 年的两位作者身上，咱们在 [堆：Williams 与 Floyd 的 1964](23-history-heap.md) 接着讲。

<ReferenceCard title="参考文献">
  <ReferenceItem
    :id="1"
    author="Rudolf Bayer"
    title="Symmetric binary B-Trees: Data structure and maintenance algorithms"
    publisher="Acta Informatica"
    :year="1972"
    chapter="1(4):290–306，1972 年 12 月刊出，收稿 1972-01-24，DOI 10.1007/BF00289509，Springer 官方文章页与 Crossref 元数据逐字段互证，正文全文未取得，引文出自官方页摘要"
    url="https://link.springer.com/article/10.1007/BF00289509"
  />
  <ReferenceItem
    :id="2"
    author="R. Bayer, E. M. McCreight"
    title="Organization and maintenance of large ordered indexes"
    publisher="Acta Informatica"
    :year="1972"
    chapter="1(3):173–189，1972 年 9 月刊出，收稿 1971-09-29，DOI 10.1007/BF00288683，Springer 官方文章页与 Crossref 元数据逐字段互证，正文全文未取得，引文出自官方页摘要"
    url="https://link.springer.com/article/10.1007/BF00288683"
  />
  <ReferenceItem
    :id="3"
    author="R. Bayer, E. McCreight"
    title="Organization and maintenance of large ordered indices"
    publisher="Proceedings of the 1970 ACM SIGFIDET (now SIGMOD) Workshop on Data Description, Access and Control"
    :year="1970"
    chapter="休斯敦，1970-11-15 至 11-16，DOI 10.1145/1734663.1734671，Crossref 的 ACM 著录，会议版正文与自印本页码未核到"
    url="https://doi.org/10.1145/1734663.1734671"
  />
  <ReferenceItem
    :id="4"
    author="Leo J. Guibas, Robert Sedgewick"
    title="A dichromatic framework for balanced trees"
    publisher="Proceedings of the 19th Annual Symposium on Foundations of Computer Science"
    :year="1978"
    chapter="8–21，IEEE，1978 年 10 月，DOI 10.1109/SFCS.1978.3，PDF 取自 Sedgewick 本人站点，扫描件一手，文字层 OCR 有错讹，引文均对过页面"
    url="https://sedgewick.io/wp-content/themes/sedgewick/papers/1978Dichromatic.pdf"
  />
  <ReferenceItem
    :id="5"
    author="Robert Sedgewick"
    title="Left-leaning Red-Black Trees"
    :year="2008"
    chapter="作者本人站点 PDF，一一对应需左倾约束的原话出处"
    url="https://sedgewick.io/wp-content/themes/sedgewick/papers/2008LLRB.pdf"
  />
  <ReferenceItem
    :id="6"
    author="Black, Paul E. (ed.)"
    title="red-black tree, Dictionary of Algorithms and Data Structures"
    publisher="NIST"
    :year="2026"
    chapter="2026 为访问年份，二手：命名与解释出自 Guibas 与 Sedgewick 的注记，条目 2019-11-12 修订"
    url="https://xlinux.nist.gov/dads/HTML/redblack.html"
  />
</ReferenceCard>

咱们跟您交个底。这篇的出处里，Bayer 两篇期刊核到的是 Springer 官方页的摘要和书目，会议版核到的是 Crossref 的著录，Guibas 与 Sedgewick 1978 读的是作者站点的全文扫描件，是本篇唯一读到正文的一篇，Sedgewick 2008 同样取自作者站点，NIST 词典一处是二手。两篇 1972 论文的正文、会议版页码、B 字母的含义，三件都没核到，正文里照空档交代了。
