---
title: "数据结构 primer：容器底下的结构"
sidebar_order: 0
---

# 数据结构 primer：容器底下的结构

本卷直接讲 STL 容器的内存布局与失效规矩，可容器不是凭空来的：`vector` 背后是动态数组，`map` 背后是红黑树，`unordered_map` 背后是哈希表。没摸过这些结构本身，读实现层的文章就像没见过地基先看二楼。这个子系列把它们一个个讲清楚：每篇只回答一个问题，讲它解决什么麻烦、代价在哪里，配证据与示意图；讲完把它交还给对应的容器深讲与手搓实战。

子系列按三部分排下来，咱们顺着读就行。排在最前的是数据结构本身，从一块会搬家的内存一路讲到怎么在它们中间做选择。再往后是来历，讲这些结构是哪一年、被谁、为了什么麻烦想出来的。最后是原理和论文，把前面只说了现象的地方，拿实测和原始论文给咱们讲到底。

## 数据结构

<ChapterNav variant="sub">
  <ChapterLink href="01-dynamic-array">动态数组：一块会搬家的内存</ChapterLink>
  <ChapterLink href="02-node-and-pointer">节点与指针：把连续拿掉</ChapterLink>
  <ChapterLink href="03-linked-list-insert-erase">插删只改指针</ChapterLink>
  <ChapterLink href="04-linked-list-three-costs">三份代价：没有下标、缓存、指针开销</ChapterLink>
  <ChapterLink href="05-stable-address-and-splice">地址不变与 splice</ChapterLink>
  <ChapterLink href="06-stack-and-queue">栈与队列：收窄接口的数组</ChapterLink>
  <ChapterLink href="07-ring-buffer">环形缓冲区：绕一圈的数组</ChapterLink>
  <ChapterLink href="08-deque-blocks">deque 的分块</ChapterLink>
  <ChapterLink href="09-hash-function">哈希函数：把 key 算成下标</ChapterLink>
  <ChapterLink href="10-hash-collision">冲突：链地址与开放寻址</ChapterLink>
  <ChapterLink href="11-load-factor-and-rehash">装填因子与 rehash</ChapterLink>
  <ChapterLink href="12-binary-search-tree">二叉搜索树：有序为什么要长在树上</ChapterLink>
  <ChapterLink href="13-rotation-avl">旋转：把歪的树扶正</ChapterLink>
  <ChapterLink href="14-red-black-tree">红黑树：五条性质</ChapterLink>
  <ChapterLink href="15-heap">堆：数组里的完全二叉树</ChapterLink>
  <ChapterLink href="16-how-to-choose">怎么选：一张表收尾</ChapterLink>
</ChapterNav>

## 来历

<ChapterNav variant="sub">
  <ChapterLink href="17-history-dynamic-array">伸缩数组与摊还的来历</ChapterLink>
  <ChapterLink href="18-history-linked-list">链表：1955 到 1956 年的表处理</ChapterLink>
  <ChapterLink href="19-history-stack-queue">栈与队列的来历</ChapterLink>
  <ChapterLink href="20-history-hashing">哈希：1953 年 Luhn 的备忘录</ChapterLink>
  <ChapterLink href="21-history-bst-avl">二叉搜索树与 AVL：三篇论文和两棵树</ChapterLink>
  <ChapterLink href="22-history-red-black-b-tree">红黑树与 B 树：Bayer 的两篇</ChapterLink>
  <ChapterLink href="23-history-heap">堆：Williams 与 Floyd 的 1964</ChapterLink>
</ChapterNav>

## 原理与论文

<ChapterNav variant="sub">
  <ChapterLink href="24-cache-line-prefetch-locality">缓存行、预取与局部性</ChapterLink>
  <ChapterLink href="25-universal-hashing-and-dos">通用哈希与哈希 DoS</ChapterLink>
  <ChapterLink href="26-cuckoo-hashing">Cuckoo 哈希</ChapterLink>
  <ChapterLink href="27-python-compact-dict">Python 字典为什么变小了</ChapterLink>
  <ChapterLink href="28-avl-vs-red-black">AVL 还是红黑树</ChapterLink>
  <ChapterLink href="29-linear-time-heapify">建堆为什么是线性的，为什么还吃缓存</ChapterLink>
  <ChapterLink href="30-b-tree-and-disk">B 树与磁盘</ChapterLink>
</ChapterNav>

## 实验环境

各篇里的程序和输出，除非当篇另说，都是同一套环境跑出来的：g++ 16.2.1，标准库是 libstdc++，编译加 `-std=c++23 -O2`。沿用旧稿的几篇（01、03、04、05）的输出来自 64 位环境，其中 01、03 是 MSVC。正文里只保留实现名，而且只在结果依赖它的时候，比如“在 libstdc++ 上编不过”。编译器版本和选项不再每篇重复，您要复现的时候对着这里配就行。

## 相邻内容

- [vol3 容器卷](../index.md)：std 容器的概念层，本系列的下游
- [vol8 mini STL 实战](../../../vol8-domains/data-structure/index.md)：亲手手搓容器，本系列的实战延伸
