---
title: "键和值为什么分两条数组：一场关于代理引用的争论"
description: "Boost 的 flat_map 把键值对装在一条数组里，C++23 标准的 flat_map 却分成 keys() 和 values() 两条。本篇翻 P0429 各版提案，讲清这条岔路的来由：LEWG 不接受把非 const 键当成 const 键端出去，分开放的插入收益，以及两条数组带来的代理引用与 extract 的代价。提案观点来自 P0429R0、R2、R9 与 P1727R0，代理引用的 sizeof 来自 libstdc++ 上的实测。"
chapter: 7
order: 6
tags:
  - host
  - cpp-modern
  - intermediate
  - 容器
  - map
difficulty: intermediate
platform: host
reading_time_minutes: 10
prerequisites:
  - "map 与 set 深入"
  - "flat 容器怎么用：flat_map、flat_set 与 multi 版本"
related:
  - "flat_map 跟 map 不一样的地方：两条数组、代理引用与没有节点句柄"
  - "换掉 flat 容器的底层容器：KeyContainer 与 MappedContainer"
cpp_standard: [23]
contributors:
  - github: Charliechen114514
    roles: [author, maintain]
    note:
      zh: "文章撰写与长期维护"
      en: "Article writing and ongoing maintenance"
---

# 键和值为什么分两条数组：一场关于代理引用的争论

[上一篇](05-four-flat-containers-usage.md) 用完四个 flat 容器，细心的您可能已经注意到一件怪事：第三方库 Boost 的 `flat_map` 把键值对装在一条 `vector<pair<Key, T>>`（元素是键值对的 vector）里，C++23 标准里的 `flat_map` 却给了两个成员函数 `keys()` 和 `values()`，键一条数组、值一条数组。两条数组意味着每次解引用迭代器都要从两处凑数据，怎么看都多一道工序。标准库为什么要这么设计？咱们去翻提案 P0429 的几个版本 <RefLink :id="4" preview="Zach Laine, A Standard flat_map, P0429R9, 2022" />，把分两条数组的来由和代价都摆出来。

动笔之前，笔者交代两个组织名。库演进工作组（LEWG）管一个库特性往哪个方向设计，库工作组（LWG）管把定下来的设计写成条款，[来历那一篇](01-history-of-flat-containers.md)介绍过。P0429 在 LEWG 拿方向，在 LWG 磨文字，本篇讲的决定大多出自 LEWG 那一段。

## 一条数组存 pair 的方案长什么样

P0429 的第一版（R0，2016 年） <RefLink :id="2" preview="Zach Laine, A Standard flat_map, P0429R0, 2016" /> 走的就是 Boost 的存法。提案者 Zach Laine 在 R0 的设计一节写得明白：底层容器的元素类型是 `pair<Key, T>`，注意键不带 const，因为元素在插入和删除时要在数组里搬来搬去，带 const 就搬不动了。可是 flat_map 对外的 `value_type` 又得是 `pair<const Key, T>`，好跟 `map` 的接口对上，这中间就差一个 const。咱们去 R0 的设计一节看原话，它要求 flat_map 的迭代器改编自底层容器的迭代器（an iterator that adapts the underlying Container iterator），解引用的时候把不带 const 的键当成 `const Key` 交给您。

咱们把 Boost 的来历也交代一下。一条数组的存法不是提案者发明的，它是当时所有现成实现的做法：Boost 的 `flat_map` 从 2011 年就这么存。

## LEWG 不接受把非 const 键端出去

方案到了 LEWG 那里，咱们从 P0429R2（2017 年） <RefLink :id="3" preview="Zach Laine, A Standard flat_map, P0429R2, 2017" /> 的设计一节能读到遇上的反对。提案者的原话是：LEWG 强烈反对一个键不带 const 的 flat_map `value_type`，同样强烈反对把底层存储容器里的值（那里的键必然不带 const）包装成键带 const 的样子端出去，担心的是这样做离不开未定义或实现定义的行为。

为什么怕？咱们把 R0 那个改编迭代器想一遍就明白了。它拿到的是 `pair<Key, T>` 的真对象，却要交出 `pair<const Key, T>` 的样子。要是交出去的是引用，两个 pair 对象在内存里的布局对不上，编译器按 `pair<const Key, T>&` 去读一段按 `pair<Key, T>` 存的内存，标准说不出这么干会发生什么。绕开它得靠编译器扩展或者类型双关之类的操作，标准库自己的实现是不许依赖这些的。LEWG 的态度把 R0 的路走到头了：想在标准里做，键在存储里也不能当作可改的端出去。

## 分两条数组的收益

R0 走不通之后，R2 换了什么方向？您往下读就知道：键和值改成了各存一条容器。提案者在同一节列了这么做的理由，讲到性能收益，他的原话是：对小键小值类型，分开存储给 `insert()` 和 `erase()` 带来显著的性能收益，而且看不出分开存储有什么性能损失。

收益从哪来？咱们看 R2 的引言里的数字 <RefLink :id="3" preview="Zach Laine, A Standard flat_map, P0429R2, 2017" />：此前各版基准测试的结果显示，把键和值分开存之后，往 flat_map 里插入一个元素的线性开销，大约退还了一半，至少对小键小值类型是这样。道理不难想：往中间插一个元素，一条数组的方案要同时搬键和值，两条数组各自搬各自的，每次要移动的字节少了一截。

咱们看修订记录，它也能对上时间线。R9 的 Revisions 一节 <RefLink :id="4" preview="Zach Laine, A Standard flat_map, P0429R9, 2022" /> 就是提案的修订记录，它是倒着排的，Changes from R0 那一栏记的是从 R0 到下一版 R1 之间的改动，里面记着 R1 加入了分开存键和值的分析，原文是 `Add analysis of separated key and value storage`。另一栏 Changes from R1 记着 R2 把方案换了，原文是 `Split storage of keys and values`。也就是说提案者在 R1 做了分析，看到数据以后到 R2 才分开。查找那头的收益，P1727R0 替分开存储说了好话 <RefLink :id="5" preview="Denis Yaroshevskiy, Issues with current flat_map proposal, P1727R0, 2019" />：它说把键和值分进两条数组，目的是让键挤在一起、贴着缓存，从而提高查找速度。键挨着键，二分的每一步都在同一小段内存里跳，值再大也不拖累这一趟。

<StructureTrace kind="split" />

## 为什么不干脆做两个容器

既然各有各的好，留着两个名字行不行？一条数组的叫 flat_map，两条数组的叫 split_flat_map。提案者自己否了这个想法。R2 的原话是：分开的 flat_map 和 split_flat_map 做得出来，但用的时候很容易选到次优的那个，维护代码时尤其如此。他举的例子是，代码里原本写着 `flat_map<std::string, int>`，后来键上引入了哈希，要换成 `flat_map<int, int>`，这时候您就得记得 split_flat_map 才是更优的那个。这件事全凭记性，靠不住。只剩一个名字，用户就没有选错的机会了。

## 代价一：迭代器交回的是代理对象

收益的背面紧接着就跟上来。键在第 i 个位置，值也在第 i 个位置，容器里没有一个把两者装在一起的 pair 对象，迭代器解引用时只能现场拼一个出来。R2 当时的写法是 `value_type` 为 `pair<const Key&, T&>`，迭代器是代理迭代器（proxy iterator）。到了 R2 改 R3 的修订记录里又改了一次：`value_type` 现在是 `pair<const Key, T>`。咱们去 R9 定稿里查成员类型的最终写法 <RefLink :id="4" preview="Zach Laine, A Standard flat_map, P0429R9, 2022" />，`reference` 一行是：

```cpp
using reference = pair<const key_type&, mapped_type&>;
```

定下来的方案是：`value_type` 是一个真 pair 对象（键不带 const），`reference` 是解引用时现场拼的临时 pair，里面装着两个引用。它的后果您会在 [flat_map 跟 map 不一样的地方](07-flat-map-vs-map-differences.md) 见到，`auto& [k, v]` 编不过，根源就是它。用 sizeof 看一眼它有多临时：

<OnlineCompilerDemo
  title="比较两个容器解引用结果的大小"
  source-path="code/examples/vol3/flat-containers/06_proxy_vs_map.cpp"
  description="运行后输出两个 sizeof。flat_map 是 16 字节，正好是两个引用，解引用时现场拼的临时对象，map 是 40 字节，是节点里那个真实存在的 pair。"
  run-options="-std=c++23"
  allow-run
>

```cpp
#include <flat_map>
#include <map>
#include <print>
#include <string>

int main()
{
    std::flat_map<int, std::string> fm;
    std::map<int, std::string> tm;
    std::println("flat_map sizeof(*it) = {}", sizeof(*fm.begin()));
    std::println("map      sizeof(*it) = {}", sizeof(*tm.begin()));
}
```

</OnlineCompilerDemo>

```terminal
$ ./proxy_vs_map
flat_map sizeof(*it) = 16
map      sizeof(*it) = 40
```

`map` 的 40 字节是节点里那个真 pair 对象本身，一个 int 加一个 string。flat_map 的 16 字节正好是两个引用，8 字节指键数组，8 字节指值数组，它是现拼出来的临时对象，容器里找不到它。详细的编不过现场，您到 [flat_map 跟 map 不一样的地方](07-flat-map-vs-map-differences.md) 去看完整的报错。

## 代价二：extract() 交回的是两条容器

第二条代价也写在 R2 的设计一节末尾。提案者的原话是：据他所知，分开存储唯一明显的坏处是，抽取和替换底层存储不再那么有用了，比如 `extract()` 的结果不再能交给大多数标准算法，因为它分成了两条容器。咱们想一想一条数组的情形：`extract()` 掏出一个排好序的 `vector<pair<Key, T>>`，`std::sort`、`std::find_if` 拿来就能用。两条数组之后掏出来的是键容器加值容器，标准算法要的单一序列没了。现在 flat_map 的 `extract()` 是对右值调、交回 `keys` 和 `values` 两个成员的写法，用法和它跟 `replace()`（把一整套底层容器整个换进来的操作）的配合，[flat_map 跟 map 不一样的地方](07-flat-map-vs-map-differences.md) 的 extract 一节有代码，您从那里看。

## 反对声也进了提案：P1727R0

这个设计在委员会里也有人正面反对。2019 年，Denis Yaroshevskiy 写了 P1727R0 <RefLink :id="5" preview="Denis Yaroshevskiy, Issues with current flat_map proposal, P1727R0, 2019" />，标题就叫 `Issues with current flat_map proposal`。咱们读它的引言，反对的思路是这样的：基于两条容器的适配器要求引用类型是代理对象，标准库里试过这样的做法不止一次，最有名的就是 `vector<bool>`，multi-span 和音频提案都因为同样的问题没敢这么做，前者是当年提议进标准的多维跨度类型，后者是提议给标准库加音频缓冲类型的提案，两者都靠代理引用，委员会都没有收。他说得更进一步，从 ranges 提案的某一版起，委员会删掉了 zip_view，也就是同时遍历多条容器的通用视图，而那正是 flat_map 迭代真正需要的东西。所以他的建议是，在 zip_view 定下来之前，别把一个明知有缺陷的设计放进标准。

反对没有拦住 P0429，咱们从 R9（2022 年 6 月）的修订记录里看得到：R5 之后各版还在按 LWG 的意见持续磨措辞，同年它随 C++23 进了标准。cppreference 的 std::flat_map 页面 <RefLink :id="1" preview="cppreference, std::flat_map 页面" />，也把它标成 C++23。代理引用的争论倒是留在了语言那一侧，zip_view 后来进了 C++23 的范围适配器，`vector<bool>` 的名声也没变好过。

::: warning
代理引用不是 flat_map 独有的毛病。`vector<bool>` 的 `operator[]` 交回的也是代理对象，咱们写泛型代码时对 `*it` 做引用绑定、取地址、按值捕获，两头都要留心。flat_map 这边的具体报错样子，看 [flat_map 跟 map 不一样的地方](07-flat-map-vs-map-differences.md)。
:::

## 到此为止，编不过的那些行就都讲得通了

键和值分两条数组，是 LEWG 否掉非 const 键之后，提案者拿插入收益换来的决定，他顺带不想给用户选错的机会。代价是代理引用和残缺的 `extract()`。知道了来由，您再看 [下一篇](07-flat-map-vs-map-differences.md) 里那些从 `map` 搬过来编不过的写法，眼前每个报错都能落到同一个决定上。

<ReferenceCard title="参考文献">
  <ReferenceItem
    :id="1"
    author="cppreference.com"
    title="std::flat_map"
    publisher="cppreference.com"
    chapter="成员类型表里 reference 与 value_type 的最终写法"
    url="https://en.cppreference.com/w/cpp/container/flat_map"
  />
  <ReferenceItem
    :id="2"
    author="Zach Laine"
    title="A Standard flat_map (P0429R0)"
    publisher="WG21"
    :year="2016"
    chapter="一条数组存 pair 的设计，改编自底层容器迭代器的写法"
    url="https://www.open-std.org/jtc1/sc22/wg21/docs/papers/2016/p0429r0.pdf"
  />
  <ReferenceItem
    :id="3"
    author="Zach Laine"
    title="A Standard flat_map (P0429R2)"
    publisher="WG21"
    :year="2017"
    chapter="LEWG 的反对、分开存储的三条理由与 extract 变难用的那段"
    url="https://www.open-std.org/jtc1/sc22/wg21/docs/papers/2017/p0429r2.pdf"
  />
  <ReferenceItem
    :id="4"
    author="Zach Laine"
    title="A Standard flat_map (P0429R9)"
    publisher="WG21"
    :year="2022"
    chapter="成员类型定稿，修订记录在 0.1 节"
    url="https://www.open-std.org/jtc1/sc22/wg21/docs/papers/2022/p0429r9.pdf"
  />
  <ReferenceItem
    :id="5"
    author="Denis Yaroshevskiy"
    title="Issues with current flat_map proposal (P1727R0)"
    publisher="WG21"
    :year="2019"
    chapter="对两条数组设计的正面反对"
    url="https://www.open-std.org/jtc1/sc22/wg21/docs/papers/2019/p1727r0.pdf"
  />
</ReferenceCard>
