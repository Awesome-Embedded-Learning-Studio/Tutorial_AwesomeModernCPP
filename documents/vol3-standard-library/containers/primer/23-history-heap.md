---
title: "堆：Williams 与 Floyd 的 1964"
description: "来历篇接在堆的机制之后：堆和堆排序出自同一年，Williams 1964 年 6 月发表 Algorithm 232: Heapsort，最小堆立在数组里，不用指针，Floyd 半年后用它做出就地排序的 Algorithm 245: Treesort 3，给了排序阶段约 2n(log₂n−1) 次比较的最坏计数。两篇原文经奥胡斯大学课程幻灯片的照片逐字摘录，ACM 原页没能打开，原文里没有大 O，线性建堆是后人归给 Floyd 的，各句几手都标在正文里，配一个照两篇原文记法各建一遍堆、数比较次数的最小程序。"
chapter: 7
order: 23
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
  - "堆：数组里的完全二叉树"
  - "二叉搜索树与 AVL：三篇论文和两棵树"
related:
  - "建堆为什么是线性的，为什么还吃缓存"
  - "怎么选：一张表收尾"
cpp_standard: [11]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 堆：Williams 与 Floyd 的 1964

堆管的是取当前最大。[堆：数组里的完全二叉树](15-heap.md)把数组记法、上浮与下沉、建堆的实测都讲完的时候留了句话，Williams 1964 年那篇论文的来历在后面有交代，就是这一篇。咱们回头问：堆和堆排序是谁在同一年想出来的，两个人各出了什么力，为什么一份两页的算法通讯能撑起今天标准库里的一个容器。答案落在 1964 年，两篇论文，半年之差，人物是 J. W. J. Williams 和 Robert W. Floyd。

## 麻烦写在首段里

Williams 的麻烦，咱们从他自己写下的首段里找。译文是这样的：这些过程与 TREESORT 一系同源，但 “avoid the use of pointers and so preserve storage space”，不用指针，因而保住了存储空间，全部操作作用在数组 A 的第 1 到 n 个元素上 <RefLink :id="1" preview="Williams, 1964, CACM 7(6):347–348，首段照片转载" />。麻烦是他自己说出口的，指针占地方。当年的机器内存紧张到什么地步，原文没有写，笔者不替他补动机。堆的定义紧跟着立起来，元素照堆的方式排布，A[1] 恒是堆里最小的元素，方向是最小堆。排布式那句的下标公式在照片转载里发虚，咱们只讲意思，每个父亲不大于它的孩子，缘由文末悬案里交代。亲戚的谱系首段也写了，Floyd 的 Treesort（1962 年的 Alg. 113）和 Kaupe 的 Treesort 1、2，Williams 说自己这套与它们同源，差别在去掉指针。

## 半年之差的两篇通讯

刊物是 Communications of the ACM 的算法栏目，一份算法通讯就是两三页的纸。Williams 那篇编号 232，题名 Heapsort，落款是 Elliott Bros. (London) Ltd.，原文头记着 1963 年 10 月 1 日收稿、1964 年 2 月 15 日改定，刊在 1964 年 6 月，第 7 卷第 6 期 347 到 348 页，卷期页码经 ACM 自家的 Crossref 元数据逐字段核对。Floyd 那篇编号 245，题名 Treesort 3，落款是 Wakefield 的 Computer Associates, Inc.，原文头记着 1964 年 6 月 22 日与 8 月 17 日两度收稿，刊在同年 12 月，第 7 卷第 12 期第 701 页。咱们看他怎么交代两篇的关系，原文逐字是 “TREESORT 3 is a major revision of TREESORT … suggested by HEAPSORT”，Treesort 3 是对 Treesort 的大改，改动由堆排序启发。差别他写得更直白，原话是 “being an in-place sort”，就地。预期他也给了，分作两截，一截是 “It is shorter and probably faster”，更短，多半也更快，另一截写 “requiring fewer comparisons”，比较更少，还写了 “only one division”，除法只用一次 <RefLink :id="2" preview="Floyd, 1964, CACM 7(12):701，原文头与首段照片转载" />。同年，半年之差，两份纸面文献就这么接上了。

## 两个人的堆方向相反

Williams 的堆是最小堆，根上恒是最小元。Floyd 排序循环的注记写的是 M[j÷2] ≥ M[j]，父亲不小于孩子，方向整个对调了。咱们把对调放回排序里看它落的位子，根上攒着当前最大元，循环里一轮取根与末尾交换，原文代码旁边逐字注明 “M[i:n] is fully sorted”，交换之后数组的尾段已经完全排好，最大元一轮一个沉到尾部，数组原地排成升序。建堆的次序也写在代码里，Floyd 让 i 从 n÷2 起逐个往前，把每个位置的值朝叶子方向送。

还有一个名字要给您提个醒。Floyd 把从根往叶子方向挪值的动作叫 siftup，名字与方向相反，您在别的材料里见到它，别照字面想成往根上浮。[堆：数组里的完全二叉树](15-heap.md)里写的上浮是插入时的动作，方向真的朝上，两边的用词不通用。下标记法倒是同一路数，两篇都从 1 数起，父亲是 j÷2，孩子是 2j 与 2j+1，今天 C++ 的下标从 0 数起，父亲是 (i−1)/2，孩子是 2i+1 与 2i+2，差一个平移，推导在讲堆机制的那篇里做过。

## Williams 自己给的谱系，一场联姻

谱系的话 Williams 自己也留了，咱们把他那句翻译过来。他说 Iverson 书里的锦标赛排序是 “a top to bottom method”，从顶到底的方法，Treesort 一系是 “a bottom to top method”，从底到顶的方法，而 HEAPSORT 可以看成 “a marriage of these two methods”，两种方法的联姻 <RefLink :id="1" preview="Williams 首段之后的定位句，照片转载" />。联姻的双方他都写了名字，一边是 Iverson 1962 年那本书的锦标赛排序，一边是 Treesort，他给自己的存储排布和初始化写的是 improved，改良过的。两页纸装下的零件，他自己数过一遍，您到原文里能一一对上。

## 纸面上只有具体计数

Floyd 在原文注释里给的是一份具体计数，逐字摘下来是 “requiring no more than 2×(2↑p−2)×(p−1), or approximately 2×n×(log₂(n)−1) comparisons and half as many exchanges in the worst case to sort n = 2↑p−1 items”，排 n = 2 的 p 次方减一那么多个元素，最坏情形比较不超过约 2n(log₂n−1) 次，交换是它的一半。咱们提请您留意它说的是哪一段，计数讲的是排序那一程，原文里没有大 O 记号，也没有给建堆的界。今天常说的建堆是线性，在原文里找不到明示句，记到 Floyd 名下靠的是后人的追认：奥胡斯大学 Brodal 的幻灯第 6 页写着 Construction O(n) Floyd (1964)，同页把 Insert 与 ExtractMin 的 O(log n) 记给 Williams，那页连他的姓都拼成了 Willliams，多一个 l，二手材料的笔误咱们原样端给您 <RefLink :id="3" preview="Brodal 幻灯第 6 页，二手追认" />。追认不止一处，哥本哈根大学 2016 年的一份堆构建报告把 Floyd 当年的 Algol 程序转成 C++，当后来实现的对照基准 <RefLink :id="4" preview="Edelkamp–Elmasry–Katajainen, CPH STL Report 2016-2，二手" />。Williams 的原文注释里同样没有渐近界，他给自己的定位是另一句话，这套过程可用于替换选择排序，可用于排数组的元素，也可用于挑选任意集合的当前最小元，新元素不时添进来也没有关系。所以最稳的写法是，Floyd 给出了建堆代码，后人核出线性，推导本身留到后面那篇 [建堆为什么是线性的，为什么还吃缓存](29-linear-time-heapify.md) 里讲。

## 两种建法放到手上称一称

来历讲完，咱们照两篇原文的记法搭一遍，程序在 `code/examples/vol3/primer_23_hist_heapsort.cpp`。下标从 1 数起，同一批升序输入 1 到 100000，Williams 一边从空堆起逐个插入建最小堆，每插一个数一数比较，Floyd 一边照他从 n÷2 到 2 为止的次序建最大堆，再跑完就地排序，逐对验证升序：

```terminal
$ g++ -std=c++23 -O2 primer_23_hist_heapsort.cpp -o primer23
$ ./primer23
n = 100000, input 1..100000 ascending
Williams (Alg. 232) insert one by one, min-heap : 99999 comparisons
  A[1], the least element = 1
Floyd (Alg. 245) from n/2 down to 2, max-heap    : 199946 comparisons
  M[1] after build = 1
  (Floyd's build loop stops at i = 2, the root is repaired at the first sort step)
Floyd sort phase: 2912571 comparisons, ascending order: yes
  M[n] after sort = 100000
```

围栏咱们逐行念。Williams 一边 99999 次，正好 n 减 1，升序输入对最小堆的逐个插入是顺局，每个新元素都比堆里所有元素大，跟父亲比一回就停，一回不多花。Floyd 一边建堆 199946 次，两个数差着一倍。建堆循环照原文写到 2 为止，根上要等排序循环的首次 siftup 才修好，程序把建堆后根上的值 1 照实打了出来，没替它圆场。方向要是掉过来，拿最大堆逐个插入升序输入，[堆：数组里的完全二叉树](15-heap.md)量过，比较次数涨到 147 万，输入是升序还是乱序，对比较次数的影响比选哪种建法更大。Floyd 的排序循环跑了 2912571 次比较，n = 100000 时，约 2n(log₂n−1) 折出来是 312 万，291 万落在它之内。末两行，ascending order: yes 是程序逐对验出来的，M[n] 的 100000 是排完后的尾格。

## 从算法通讯到标准库

两页纸到今天走了多远，路标是现成的，咱们挨个指给您。数组加下标算术成了 `<algorithm>` 里的 `std::make_heap`、`std::push_heap`、`std::pop_heap`。`std::priority_queue` 把出入堆包成 push 和 pop，底下的等效调用，讲堆机制那篇照 cppreference 对过。用法细节、换底层容器的办法，[容器适配器：stack、queue、priority_queue](../09-container-adapters.md)里收着。1964 年的两份建法咱们这篇各称了一遍，一把建好与逐个插入的价钱差，讲机制那篇的本机实测给的是十倍，来源是一样的结构。挑结构看场景的总表收在[怎么选：一张表收尾](16-how-to-choose.md)。

来历到这里讲完。咱们这个系列从下一篇起换个问法，不再问谁发明了什么，拿实测和原始论文把前面只说了现象的地方讲到底，头一篇是 [缓存行、预取与局部性](24-cache-line-prefetch-locality.md)，数组比链表快的那部分底气，在那儿见分晓。

## 没核到的照实交代

空档照实交代。头一件，ACM 的两个论文页被反爬拦着，笔者没能打开，两篇原文的首段、代码与注释都是从奥胡斯大学课程页上一份叫 IanFest 2013 的讲义幻灯片第 5 页的照片转载逐字摘来的，一手文本隔了一层照片，Williams 定堆性质的那句下标式在照片里发虚，正文只讲了意思，没有引公式。第二件，Williams 原文里有没有 O(n log n) 或任何渐近界，没核到。第三件，Floyd 原文里没有建堆线性的明示句，线性建堆记在他名下靠的是二手追认，正文里按追认标了。书目上有两处出入咱们也原样并记：NIST 算法词典的 heapsort 条目把 Williams 的页码写成 7(6):378-348 <RefLink :id="5" preview="NIST 词典 heapsort 条目，页码作 378-348" />，ACM 自家 Crossref 给的是 347-348，正文引页码从 Crossref。另一处在 Floyd 的题名上，Crossref 录成没有 3 的 Treesort，原文头写的是 TREESORT 3，正文引名从原文头。

<ReferenceCard title="参考文献">
  <ReferenceItem
    :id="1"
    author="J. W. J. Williams"
    title="Algorithm 232: Heapsort"
    publisher="Communications of the ACM"
    :year="1964"
    chapter="7(6):347–348，同年 6 月；卷期页码经 ACM Crossref 元数据逐字段核对，首段与联姻句经奥胡斯大学 Brodal 幻灯片第 5 页照片转载逐字摘录，ACM 原页被反爬拦下未打开"
    url="https://doi.org/10.1145/512274.3734138"
  />
  <ReferenceItem
    :id="2"
    author="Robert W. Floyd"
    title="Algorithm 245: Treesort 3"
    publisher="Communications of the ACM"
    :year="1964"
    chapter="7(12):701，同年 12 月；Crossref 题名录作 Treesort（无 3），原文头写 TREESORT 3 [M1]，原文头、首段与建堆代码经 Brodal 幻灯片第 5 页照片转载逐字摘录"
    url="https://doi.org/10.1145/355588.365103"
  />
  <ReferenceItem
    :id="3"
    author="Gerth Stølting Brodal"
    title="IanFest 2013 讲义幻灯片"
    publisher="奥胡斯大学课程页"
    :year="2013"
    chapter="第 5 页照片转载两篇 1964 年原文，第 6 页文字层把 Insert、ExtractMin 的 O(log n) 记给 Williams、Construction O(n) 记给 Floyd（1964），二手"
    url="https://cs.au.dk/~gerth/slides/ianfest13.pdf"
  />
  <ReferenceItem
    :id="4"
    author="Stefan Edelkamp, Amr Elmasry, Jyrki Katajainen"
    title="Heap-Construction Programs"
    publisher="CPH STL Report 2016-2，哥本哈根大学"
    :year="2016"
    chapter="二手：把 Floyd 1964 年的 Algol 程序转成 C++ 当对照基准，此处只取历史引注，未取报告里的基准数字"
    url="https://curis.ku.dk/ws/portalfiles/portal/178451788/doc.pdf"
  />
  <ReferenceItem
    :id="5"
    author="Paul E. Black (ed.)"
    title="heapsort, Dictionary of Algorithms and Data Structures"
    publisher="NIST"
    :year="2026"
    chapter="2026 为访问年份；条目把 Williams 的页码写成 7(6):378-348，与 ACM Crossref 的 347-348 冲突，正文引页码从 Crossref"
    url="https://www.nist.gov/dads/HTML/heapSort.html"
  />
</ReferenceCard>

咱们跟您交个底。两篇 1964 年原文的文字都经大学课程幻灯片的照片转载逐字摘录，隔了一层照片，ACM 原页没能打开，Crossref 的书目字段是一手记录，Brodal 幻灯与哥本哈根报告按二手标，NIST 的条目页笔者打开看过，页码笔误原样并记。Williams 的原文渐近界与 Floyd 的建堆线性明示句没核到，正文里照空档写了，公式只讲了意思，没有引。
