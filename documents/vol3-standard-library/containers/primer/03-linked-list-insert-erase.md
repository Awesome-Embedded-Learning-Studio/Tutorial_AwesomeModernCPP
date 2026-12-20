---
title: "插删只改指针"
description: "数据结构 primer 第三篇。上一篇搭好了节点和纸条，本篇回答插删要动谁：头插只改两张纸条，老节点一个不搬，10 万元素头插实测 vector 与 list 差出百倍上下。还讲一条限定：O(1) 说的是已经站在那个位置上的插删，链表没有下标，走过去本身要花 O(n)。"
chapter: 7
order: 3
tags:
  - host
  - cpp-modern
  - 容器
  - 基础
  - 入门
  - beginner
difficulty: beginner
platform: host
reading_time_minutes: 7
prerequisites:
  - "动态数组：一块会搬家的内存"
  - "节点与指针：把连续拿掉"
related:
  - "三份代价：没有下标、缓存、指针开销"
  - "deque、list 与 forward_list：vector 之外的三个选择"
cpp_standard: [11]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 插删只改指针

上一篇咱们把动态数组的连续格子拿掉了，数据住进散落堆上的节点，`next` 是写着下一家在哪的纸条，`head` 是攥在手里的入口。链子搭好了，咱们回头收上一篇留下的搬家问题：往头部插一个元素，vector 得让全体老元素右移一格，插得越靠前挪得越多。链表这边答案是两行代码，咱们从它说起。

补充一句身世：`std::list` 是标准库给出的双向链表 <RefLink :id="1" preview="cppreference, std::list 页面" />。正式用法与容器间的取舍，咱们往后放，在本卷 [deque、list 与 forward_list](../05-deque-list-forward-list.md) 里展开。本篇拿手工链表把插删的动作看清楚，末尾再拿 `std::list` 跑一轮计时。

## 头插：改两张纸条，没人搬家

往链表头部插一个 99，要动谁？咱们把上一篇搭好的链子拿出来，写个 `push_front`：

```cpp
void push_front(Node*& head, int x) {
    Node* n = new Node{x, head};  // 新节点的 next 指向原来的头节点
    head = n;                     // head 改指新节点
}
```

两行，完事。新节点搬进来的时候就把纸条写好了，上面写着原来第一家的地址，然后入口 `head` 改口，指向新节点。老节点们呢？咱们挨个去问，答案都是：不知道、不关心、不动窝，它们手里纸条上的地址一个都没变。下图把两步画了出来，步骤一新纸条指向旧的头节点，步骤二 `head` 改指新家，绿色的 10、20、30 从头到尾没被碰过。

![头插 99：新节点把纸条写给原来的头节点，head 再改指新家，老节点没人搬家](./asset/03-linked-list-insert-erase/front-insert.drawio)

删除是同一件事倒过来做。要拿掉链子中间的一家，咱们只需要它的前一家把纸条改写，从指向它改成指向它的下一家，然后 `delete` 掉它。前后两家重新牵手，中间那户的房子退掉，其余节点照旧过日子。写出来同样短，`erase_after` 接过前驱 `prev`，拿掉它后面那个节点，开头判了空链：

```cpp
void erase_after(Node* prev) {
    if (prev == nullptr || prev->next == nullptr) {
        return;  // 空链，或者 prev 已经是最后一个节点，没有可删的
    }
    Node* victim = prev->next;
    prev->next = victim->next;  // 前一家把纸条改写给下一家
    delete victim;
}
```

咱们串起 10、20、30 三个节点，拿掉 20，再传一个空指针进去确认判空生效。完整程序在 `code/examples/vol3/primer_03_erase_after.cpp`，上面只列了函数本体：

```terminal
$ g++ -std=c++23 -O2 primer_03_erase_after.cpp -o erase_after_demo
$ ./erase_after_demo
10
30
10
30
```

四行输出咱们念完了：前两行是拿掉 20 之后的遍历，只剩 10 和 30，中间那户退了房，链子没断。后两行是传进去空指针之后的遍历，输出原样再来一遍，判空把空指针和没有可删的情况都拦在了函数门口。

<StructureTrace kind="front" />

## 亲手跑一遍

头插的动作您可以亲手跑。咱们把它放到了在线编译器，里面有三个节点的手工串链、`push_front` 插一个 99、遍历打印、逐个释放这几步，您还可以自己在编辑器里加一段中间插入的代码，体会只改指针的插法：

<OnlineCompilerDemo
  title="手工串链与头插"
  source-path="code/examples/vol3/primer_02_node_chain.cpp"
  description="三个节点手工串起来，push_front 插一个 99，遍历打印，最后逐个释放。您还可以在编辑器里自己加一段中间插入的代码，体会只改指针的插法。"
  allow-run
/>

## 头插计时：O(n) 对 O(1)

纸条换来的差距有多大？咱们拿 `std::list` 跟 `std::vector` 对着跑，各自往头部插 10 万元素，三轮计时：

```text
run 1: front-insert 100000 elems | vector =   317366 us | list =   2783 us
run 2: front-insert 100000 elems | vector =   316133 us | list =   2785 us
run 3: front-insert 100000 elems | vector =   317236 us | list =   2546 us
```

咱们看三轮的趋势，稳稳当当，vector 是 list 的百倍上下。差距有出处，而且上一篇就拆过。vector 每次头插都要挪走当时已有的全部元素，已有的越多单次挪得越多，单次就是 O(n)，插满 10 万次下来，总共约 50 亿次元素移动。list 每次头插都是分配一个节点加改两张纸条，常数个动作，跟链上已经住了多少人没有关系，这是 O(1) <RefLink :id="1" preview="cppreference, std::list 页面" />。

## O(1) 的主语是什么

不过咱们得把话说细。“链表插删 O(1)”这句话省略了主语，完整的说法是：在**已知位置**插删，才是 O(1)。头插为什么够快？因为 `head` 就在咱们手里，位置是现成的。删除同理，上面 `erase_after` 那一段里能删得那么轻巧，是因为咱们手里攥着指向它的前驱。

链表没有下标，中间的任何位置都得从头一家一家走过去，走 i 步就是 i 步，这段路程本身是 O(n)。所以位置在链表的世界里是要花 O(n) 去买的：买到手之后，在它上面插删确实只花常数个动作，可买位置的钱一分没省。往后您读到任何“链表插删比数组快”的说法，咱们建议您补一句问：位置是现成的，还是现走的？

⚠️ 把链表的插删 O(1) 跟 vector 的下标访问 O(1) 放在一起比，比的根本不是同一件事。前者说的是站到位置以后的插删，后者说的是走到位置本身不用走，咱们比之前得分清。

## 本篇收在哪

本篇比的是头插，也就是两家结构各自的贵项对便宜项：vector 的头插要搬全体，list 的头插只写两张纸条。所以它说明不了综合胜负，list 自己的代价还有三份没有算，分别是没有下标、吃缓存的亏、每个节点多背的指针开销。咱们下一篇挨个算，见 [三份代价：没有下标、缓存、指针开销](04-linked-list-three-costs.md)。

对照组 [动态数组：一块会搬家的内存](01-dynamic-array.md) 讲的是连续存储的搬运义务，节点和纸条的来历在 [节点与指针：把连续拿掉](02-node-and-pointer.md)，没读过的您可以回头翻一翻。

<ReferenceCard title="参考文献">
  <ReferenceItem
    :id="1"
    author="cppreference.com"
    title="std::list"
    publisher="cppreference.com"
    chapter="复杂度承诺与 push_front、erase 的语义"
    url="https://en.cppreference.com/w/cpp/container/list"
  />
</ReferenceCard>
