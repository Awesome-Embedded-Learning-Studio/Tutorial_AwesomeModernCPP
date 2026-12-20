---
title: "flat 容器为什么做成适配器：底层容器的来由"
description: "flat_map 与 flat_set 在标准里的身份是容器适配器，跟 stack、queue 同类，底层容器是模板参数。本篇从提案 P0429 的原文讲这个设计冲着什么来：提案者为什么认为只许用 vector 是错的，为什么放宽到任何随机访问的序列容器，reserve 和 capacity 为什么在修订里被删掉，以及适配器身份带来的接口后果。"
chapter: 7
order: 8
tags:
  - host
  - cpp-modern
  - intermediate
  - 容器
difficulty: intermediate
platform: host
reading_time_minutes: 10
prerequisites:
  - "map 与 set 深入"
  - "flat_map 跟 map 不一样的地方：两条数组、代理引用与没有节点句柄"
related:
  - "换掉 flat 容器的底层容器：KeyContainer 与 MappedContainer"
  - "键和值为什么分两条数组：一场关于代理引用的争论"
cpp_standard: [23]
contributors:
  - github: Charliechen114514
    roles: [author, maintain]
    note:
      zh: "文章撰写与长期维护"
      en: "Article writing and ongoing maintenance"
---

# flat 容器为什么做成适配器：底层容器的来由

[下一篇](09-custom-underlying-container.md) 会带着您动手换底层容器。换之前有一个问题值得停下来想一想：`std::map` 的底层是一棵写死的红黑树，您换不掉，为什么标准偏偏给 flat 容器留了这个口子。答案写在它的身份里。cppreference 的 `std::flat_map` 页面 <RefLink :id="1" preview="cppreference, std::flat_map 页面" /> 给出的声明有五个模板参数，后两个是 `KeyContainer` 和 `MappedContainer`，默认都是 `vector`。标准把 `flat_map` 和 `flat_set` 归到容器适配器（container adaptor）一类，跟 `std::stack`、`std::queue` 坐在同一排：适配器自己不存数据，把存储外包给模板参数指定的容器，自己只在上面维护一份有序的不变量。这一篇咱们看这个设计是冲着什么来的，依据是提案 P0429（提案者 Zach Laine）的原文。

## 提案者为什么坚持做成适配器

容器适配器这个身份在提案里出现过两回。头一回在 P0429R0 的 3.2.2 节 <RefLink :id="2" preview="Zach Laine, A Standard flat_map, P0429R0, 2016" />，提案者把接口相对 `map` 的改动列出来，说其中两条是可选项：接受已排序序列的重载，以及把 `flat_map` 做成容器适配器。两条改动的动机他写的是同一句话：为了增加优化的机会。到了 3.2.3 节，他把理由讲开了，咱们把它翻成中文。

`vector` 当然是一个很好的候选，可是把 `flat_map` 的存储限定成只用 `vector` 就错了（原文是 would be a mistake），合适的选择还有不少，各自适合某一类用途。咱们看他举的例子，有三种。一种是用户手里已经有类似 `vector` 的小缓冲区实现，比如 LLVM 的 `SmallVector`，元素少的时候数据直接放在对象内部，不碰堆，比如 `boost::container::small_vector`。另一种是用户已经知道元素个数的上限 N，想完全避开堆分配，提案者说可以改用 `boost::container::static_vector`。他的收尾是，用户自己的性能要求决定哪一种最合适，这句话标准替他做不到，模板参数替他做得到。

还有一种更怪的用法，咱们看提案者单独写的一段。有些用户并不在意使用 `flat_map` 的那部分代码要不要保住强异常保证或者弱异常保证，对这些人来说，可以换一个一律用移动的底层容器，哪怕移动过程中可能抛异常也照用。这样一来，插入会快起来，性能曲线就能贴近提案前文基准图里 `<int, int>` 自定义 pair 排序数组的水平。提案者自己也承认这不是多数用户的需求，但他写明：这样的小众用途有很多，在底层存储写死的实现里得不到很好的照顾。

## 从只许连续容器到任何序列容器

适配器的口子开多大，提案自己也修过一回。P0429R0 的 3.2.3 节要求底层容器必须是连续容器（contiguous container），3.2.6 节还要求它支持 `capacity()`、`reserve()` 和 `shrink_to_fit()`。到了 P0429R9 的修订记录 <RefLink :id="4" preview="Zach Laine, A Standard flat_map, P0429R9, 2022" /> 里，R0 到 R1 的改动写着一句英文，Drop the requirement on container contiguity，sequence container will do，意思是放弃对容器连续性的要求，序列容器就够了。同一批改动还有一条，把 `capacity()`、`reserve()` 和 `shrink_to_fit()` 从容器要求和 `flat_map` 的接口里删掉，删 capacity 的事咱们下一节单独讲。

放宽之后要求剩什么，P0429R6 的正文 <RefLink :id="3" preview="Zach Laine, A Standard flat_map, P0429R6, 2019" /> 里有一句现成的答案：任何支持随机访问迭代的序列容器都能拿来实例化 `flat_map`，提案还特意写了 `vector` 和 `deque` 都可以用。cppreference 今天对 `KeyContainer` 和 `MappedContainer` 的要求 <RefLink :id="1" preview="cppreference, std::flat_map 页面" /> 跟这句一致，另外加了一条对 `flat_map` 特有的：两个底层容器的 `size()` 和 `max_size()` 不抛异常。所以口子放宽以后，`vector` 和 `deque` 稳稳能用，`std::list` 是序列容器但迭代器只有双向的能力，跳不到二分要找的中点，进不来，`std::string` 能不能进要看它的元素类型 `char` 跟键类型对不对得上。这些要求哪一条在卡着、报错长什么样，[下一篇](09-custom-underlying-container.md)逐个换给您看，咱们这篇不展开实验。

提案早期走的是 LEWG 评审，咱们从 R9 的修订记录里看得到后期交给 LWG 把关措辞，两个组各管什么[来历那一篇](01-history-of-flat-containers.md)介绍过。

## reserve 和 capacity 的删与回

刚才的修订还留了一个尾巴值得您注意。R0 的设计里，`flat_map` 是带着 `capacity()`、`reserve()` 和 `shrink_to_fit()` 的，语义照 `vector` 的同名成员。R1 把三个一起删了，从容器要求里删，也从 `flat_map` 的接口里删。所以 C++23 的 `flat_map` 没有它们，出处就在 R1 的修订记录里，提案者是主动拿掉的。拿掉的理由他在这批改动里没有展开写，咱们不替他补。

本机的实现也确实没有。咱们写两行探测代码，一个调 `m.reserve(100)`，一个调 `m.capacity()`，libstdc++ 下编不过：

```terminal
$ g++ -std=c++23 -o fm_reserve_probe fm_reserve_probe.cpp
fm_reserve_probe.cpp:6:7: error: 'class std::flat_map<int, int>' has no member named 'reserve'
    6 |     m.reserve(100);
      |       ^~~~~~~
$ g++ -std=c++23 -o fm_cap_probe fm_cap_probe.cpp
fm_cap_probe.cpp:5:23: error: 'class std::flat_map<int, int>' has no member named 'capacity'
    5 |     std::size_t c = m.capacity();
      |                       ^~~~~~~~
```

C++26 有没有把它们加回来，咱们写这篇的时候看了 cppreference 的 `std::flat_map` 页面 <RefLink :id="1" preview="cppreference, std::flat_map 页面" />（2026 年 12 月看的，页面版本号 191364）：Capacity 一栏列的成员只有 `empty`、`size`、`max_size`，页面上标记 C++26 的改动是 constexpr 支持和一个追回 C++23 的缺陷修正（P3567R2，修的是 flat 容器适配器多个成员函数的行为），没有 `reserve` 和 `capacity` 回归的迹象。想在容量上做文章，现在能走的就是适配器这个口子本身，比如[下一篇](09-custom-underlying-container.md)里用 `std::array` 当底层容器，容量在编译期就定下来了，根本不需要 `reserve`。

## 适配器身份带来的其余后果

两条底层容器可以是不同的类型。`KeyContainer` 和 `MappedContainer` 是两个独立的模板参数，标准没有要求它们是同一个类型，这在 P0429R2 把存储分成两条的时候就定了，适配器管的就是两个各自独立的存储。实际写代码时键常常是小的可平凡拷贝类型，留在 `vector` 上对二分最友好，值可能是大对象，您想换个存法完全可以各填各的。[下一篇](09-custom-underlying-container.md)里有一个键用 `vector`、值用 `deque` 的能编译的例子。

咱们再看 `extract` 和 `replace`，它们搬的是整个底层容器。P0429R0 的 3.2.4 节写了一处接口改动：`map` 里一次挪一个节点的 `extract()` 被替换成搬走整个存储的版本，`insert` 接收节点的重载被替换成 `replace`，把一整套底层容器移动进来。提案者给的理由是批量插入的算式（N 是容器原有的元素个数，M 是要插进去的个数），逐个插是 O(M·log(N+M))，追加以后再排一次接近 O(N)，[增删为什么慢](04-why-insert-is-slow.md)里咱们完整算过。适配器把存储整个交给了底层容器，所以 `replace` 搬整个底层容器是合法的，把同样的优化机会交回用户手里，又不用破坏容器自己的有序不变量。

适配器不满足 allocator-aware 容器的要求。P0429R0 的 3.2.5 节原话是，只有底层容器是感知分配器的（allocator-aware，也就是带分配器模板参数、内存的申请和释放都交给分配器管的那类容器），关于感知分配器的标准条款对 `flat_map` 本身不适用。这句话的分量在后头跟着的两句里：底层容器被改动的时候，`flat_map` 迭代器的有效性不做保证，关联容器那一整套异常安全保证也不适用于它。您给 `flat_map` 挑底层容器的时候，分配器、异常安全这些事跟着容器走，容器选了什么，`flat_map` 就继承什么，适配器自己不再兜底。

## 适配器里真的有两个容器对象

适配器里是不是真的躺着两个容器对象，咱们用类型断言和地址把它照出来。`static_assert` 在编译期检查 `key_container_type` 和 `mapped_container_type` 就是 `std::vector<int>`，运行期把 `keys().data()` 和 `values().data()` 两个首地址打出来：

<OnlineCompilerDemo
  title="确认适配器里躺着两个独立的容器对象"
  source-path="code/examples/vol3/flat-containers/08_adaptor_members.cpp"
  description="运行后看两个类型断言都通过，确认底层容器就是声明里默认的那个 vector，再看键数组和值数组的首地址是两个不同的值。地址每次运行会变。"
  run-options="-Wextra -Wall -std=c++23"
  allow-run
>

```cpp
#include <flat_map>
#include <iostream>
#include <type_traits>
#include <vector>

int main() {
    static_assert(std::is_same_v<std::flat_map<int, int>::key_container_type, std::vector<int>>);
    static_assert(std::is_same_v<std::flat_map<int, int>::mapped_container_type, std::vector<int>>);
    std::flat_map<int, int> m;
    m.emplace(1, 10);
    m.emplace(2, 20);
    std::cout << "key_container_type 是 vector<int>: "
              << std::is_same_v<std::flat_map<int, int>::key_container_type, std::vector<int>> << '\n';
    std::cout << "mapped_container_type 是 vector<int>: "
              << std::is_same_v<std::flat_map<int, int>::mapped_container_type, std::vector<int>> << '\n';
    std::cout << "keys().data()=" << (void*)m.keys().data()
              << " values().data()=" << (void*)m.values().data() << '\n';
}
```

</OnlineCompilerDemo>

```terminal
$ ./adaptor_members
key_container_type 是 vector<int>: 1
mapped_container_type 是 vector<int>: 1
keys().data()=0x61d8288fe060 values().data()=0x61d8288fe020
```

`static_assert` 那两行没有在终端里留下任何痕迹，编译通过本身就是它们的输出。两个 `data()` 地址不同，说明键和值确实是两个各自独立的容器对象，地址相邻只是分配器碰巧把它们放在了同一块内存里，您那边跑出来的具体数值会不一样，有两个不同的地址就够了。

<StructureTrace kind="adaptor" />

<ReferenceCard title="参考文献">
  <ReferenceItem
    :id="1"
    author="cppreference.com"
    title="std::flat_map"
    publisher="cppreference.com"
    chapter="容器适配器身份、模板参数要求、成员列表"
    url="https://en.cppreference.com/w/cpp/container/flat_map"
  />
  <ReferenceItem
    :id="2"
    author="Zach Laine"
    title="A Standard flat_map (P0429R0)"
    publisher="WG21"
    :year="2016"
    chapter="3.2.2 到 3.2.6 节，容器适配器的动机与早期的连续容器要求"
    url="https://www.open-std.org/jtc1/sc22/wg21/docs/papers/2016/p0429r0.pdf"
  />
  <ReferenceItem
    :id="3"
    author="Zach Laine"
    title="A Standard flat_map (P0429R6)"
    publisher="WG21"
    :year="2019"
    chapter="随机访问序列容器都能实例化的那句"
    url="https://www.open-std.org/jtc1/sc22/wg21/docs/papers/2019/p0429r6.pdf"
  />
  <ReferenceItem
    :id="4"
    author="Zach Laine"
    title="A Standard flat_map (P0429R9)"
    publisher="WG21"
    :year="2022"
    chapter="修订记录在 0.1 节，R9 的这一节与 R8 逐字相同，没有单独的 R8 栏"
    url="https://www.open-std.org/jtc1/sc22/wg21/docs/papers/2022/p0429r9.pdf"
  />
</ReferenceCard>
