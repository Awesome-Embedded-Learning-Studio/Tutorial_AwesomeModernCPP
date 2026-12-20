---
title: "flat 容器增删为什么慢：搬一个元素要付多少钱"
description: "flat_map 的键和值住在连续数组里，查找是二分，插入和删除就得搬元素。本篇实测插入前后值的地址变化，讲清线性搬移、整块字节搬与逐个移动构造的差别、noexcept 移动对性能的影响、异常保证为什么比 map 弱，以及 sorted_unique 标签和 insert_range 是为哪条算式准备的。"
chapter: 7
order: 4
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
  - "flat 容器查找为什么快：一次 find 碰了几次内存"
related:
  - "flat 容器怎么用：flat_map、flat_set 与 multi 版本"
  - "为什么要有 flat 容器：从红黑树节点跳转讲到连续数组上的二分"
cpp_standard: [23]
contributors:
  - github: Charliechen114514
    roles: [author, maintain]
    note:
      zh: "文章撰写与长期维护"
      en: "Article writing and ongoing maintenance"
---

# flat 容器增删为什么慢：搬一个元素要付多少钱

[上一篇](03-why-lookup-is-fast.md)咱们数过一次 `find` 要碰几次内存，flat 容器靠一条排好序的连续数组把查找做成了缓存友好的二分。数组这个存法是拿增删换来的：往数组中间塞一个元素，后面所有元素都得挪位置。[为什么要有 flat 容器](02-why-flat-containers.md)那一篇提到过这个代价，搬移的实验留给了这一篇，咱们在这里完整展开。

## 搬移长什么样：用地址把它拍到明处

咱们从一个小实验看起，只看 `flat_map`。容器装 `{1, 10}`、`{2, 20}`、`{4, 40}` 三个元素，记下键 4 的值住在哪，往中间插一个键 3，再看地址：

<OnlineCompilerDemo
  title="插入一个键，看后面的值地址挪了没有"
  source-path="code/examples/vol3/flat-containers/04_shift.cpp"
  description="装三个元素记下键 4 的值地址，往中间插键 3 再看。运行后能发现数组首地址没动，键 4 的值地址却往后挪了一格，末尾打印插入后的全部键值对。地址每次运行会变。"
  run-options="-O2 -std=c++23"
  allow-run
>

```cpp
#include <cstdio>
#include <flat_map>

int main()
{
    std::flat_map<int, int> flat{{1, 10}, {2, 20}, {4, 40}};

    int* addr4 = &flat.at(4);
    std::printf("插入前：值数组首地址=%p capacity=%zu，key 4 的值地址=%p\n",
                (void*)flat.values().data(), flat.values().capacity(), (void*)addr4);

    flat.insert({3, 30});

    std::printf("插入后：值数组首地址=%p，key 4 的值地址=%p\n", (void*)flat.values().data(),
                (void*)&flat.at(4));
    std::printf("key 4 的值地址变了: %d\n", addr4 == &flat.at(4));
    for (auto kv : flat) std::printf("(%d,%d) ", kv.first, kv.second);
    std::printf("\n");
}
```

</OnlineCompilerDemo>

```terminal
$ ./shift
插入前：值数组首地址=0x587b8c683060 capacity=4，key 4 的值地址=0x587b8c683068
插入后：值数组首地址=0x587b8c683060，key 4 的值地址=0x587b8c68306c
key 4 的值地址变了: 0
(1,10) (2,20) (3,30) (4,40)
```

数组首地址没动，`capacity` 是 4，三个元素插一个用不着重新分配。可键 4 的值还是从 `...68` 搬到了 `...6c`，往后挪了一个 `int`。键 3 要插在下标 2，下标 2 上原来的元素和它后面的全部往后让一格，这就是线性开销的样子。最坏情况发生在插到最前面：位置 0 进一个新元素，整个数组全部要搬。cppreference 写明 `insert` 的复杂度与 `size()` 成线性 <RefLink :id="1" preview="cppreference, std::flat_map::insert 页面" />，`erase` 同样是通常线性 <RefLink :id="2" preview="cppreference, std::flat_map::erase 页面" />。这边笔者只装了三个元素，搬一次是四个字节的事。装一百万个元素往最前面插，就是一百万次搬移，`map` 上同一个操作只花对数次。

<StructureTrace kind="shift" />

## 搬一个 int 和搬一个 string 花的力气不一样

上面实验里的元素是两个 `int`，实现搬它就是按字节挪。元素换成带资源的类型，事情变了。标准给类型分了两类，判据是 `std::is_trivially_copyable` <RefLink :id="3" preview="cppreference, std::is_trivially_copyable 页面" />，咱们直接问编译器：

<OnlineCompilerDemo
  title="问编译器 int 和 string 是不是平凡可拷贝"
  source-path="code/examples/vol3/flat-containers/04_trivial.cpp"
  description="运行后输出两个判断结果，int 是 1，string 是 0。平凡可拷贝的类型能整块按字节搬，不平凡的只能走移动构造，这是搬移快慢的分界。"
  run-options="-std=c++23"
  allow-run
>

```cpp
#include <cstdio>
#include <string>
#include <type_traits>

int main()
{
    std::printf("is_trivially_copyable_v<int>=%d\n", std::is_trivially_copyable_v<int>);
    std::printf("is_trivially_copyable_v<std::string>=%d\n",
                std::is_trivially_copyable_v<std::string>);
}
```

</OnlineCompilerDemo>

```terminal
$ ./trivial
is_trivially_copyable_v<int>=1
is_trivially_copyable_v<std::string>=0
```

`int` 是平凡可拷贝的，它的内存表示就是四个字节，按字节搬到新位置，搬完照用。`std::string` 不平凡，它里面躺着指向堆上字符缓冲的指针，把这段字节原样复制过去，两个对象会指着同一块缓冲，一析构就出事。所以带资源的类型搬移只能走移动构造或移动赋值，把堆上资源的所有权从旧对象转给新对象，一次搬一个，搬不快。标准没有规定实现用哪种搬法，可平凡与否决定了能不能整块字节搬。咱们平时拿 `flat_map` 存 `{int, int}` 这类小而平的类型，搬移就便宜，换 `std::string` 做键，每插一个元素搬移就是一串移动构造。

## noexcept 移动到底差多少

这里有个容易被忽略的地方：同样是移动构造，标不标 `noexcept` 会改变实现选哪条路。往 vector 中间插入时，标准库的通用写法是拿一段临时空间当缓冲，把插入点之后的元素挪过去，挪的手法跟容器对类型抛异常的预期有关。类型承诺移动不抛，实现敢放心地一路移动，移动可能抛的话，为了保住强异常保证（操作要是失败，容器得退回操作前的样子），实现得改走拷贝或者别的慢路。咱们写 `std::string` 做元素的 `vector` 时，这层差距是真实的。

提案者在这上面有过一段发现。咱们翻 P0429R0 的 2.5 节 <RefLink :id="4" preview="Zach Laine, A Standard flat_map, P0429R0, 2016" /> 写的是，基准里存自定义结构体的有序 vector 表现得比存 `vector<pair<int, int>>` 好一大截，原因看起来是这个自定义类型的特殊成员函数都不抛（原文说的 nothrow special functions），把每个特殊成员函数都补上、再标成会抛，两个版本的表现就一样了。提案者当年测的平台是 MSVC 2015、Clang 3.8 加 libc++、g++ 4.8 加 libstdc++，都是 2015、2016 年的编译器。

咱们在本机上复现一次这个实验。两个排好序的 `vector`，一个存 `std::pair<int, int>`，一个存自定义的 `NothrowPair`，它的构造、拷贝、移动全部标 `noexcept`，各自从空开始按同一份随机顺序插入 20 万个元素，用 `<chrono>` 计时，跑五遍：

```terminal
$ g++ -std=c++23 -O2 -o noexcept_bench noexcept_bench.cpp && ./noexcept_bench
第1遍 pair<int,int>=1937ms NothrowPair=1932ms
第2遍 pair<int,int>=1934ms NothrowPair=1903ms
第3遍 pair<int,int>=1911ms NothrowPair=1948ms
第4遍 pair<int,int>=1916ms NothrowPair=1962ms
第5遍 pair<int,int>=1936ms NothrowPair=1909ms
五遍最优：pair<int,int>=1911ms NothrowPair=1903ms
```

五遍里两者咬得死紧，谁也没有稳定占优，本机没有复现出提案里平了一大截的曲线。笔者认为原因不难找：提案者看到差距，前提是两个版本走的路不一样。在本机的 libstdc++ 上，`pair<int, int>` 的移动构造和移动赋值本来就不抛，咱们可以打印出来验证：

<OnlineCompilerDemo
  title="检查 pair 的移动操作标没标 noexcept"
  source-path="code/examples/vol3/flat-containers/04_noexcept_probe.cpp"
  description="运行后输出三个 1，说明 pair 的移动赋值和移动构造都不抛，成员换成 string 也一样。这解释了为什么实验里 NothrowPair 没有跑出提案里的差距。"
  run-options="-std=c++23"
  allow-run
>

```cpp
#include <cstdio>
#include <string>
#include <type_traits>
#include <utility>

int main()
{
    std::printf("pair<int,int> 移动赋值不抛: %d\n",
                noexcept(std::declval<std::pair<int,int>&>() =
                             std::declval<std::pair<int,int>&&>()));
    std::printf("pair<int,int> 移动构造不抛: %d\n",
                std::is_nothrow_move_constructible_v<std::pair<int,int>>);
    std::printf("pair<string,string> 移动赋值不抛: %d\n",
                noexcept(std::declval<std::pair<std::string,std::string>&>() =
                             std::declval<std::pair<std::string,std::string>&&>()));
}
```

</OnlineCompilerDemo>

```terminal
$ ./noexcept_probe
pair<int,int> 移动赋值不抛: 1
pair<int,int> 移动构造不抛: 1
pair<string,string> 移动赋值不抛: 1
```

三个都是 1。`pair` 的移动操作按成员逐个推导 `noexcept`，成员是 `int` 自然不抛，成员是 `std::string` 也一样，因为 `string` 自己的移动构造是 `noexcept` 的。所以本机上 `pair<int, int>` 和 `NothrowPair` 走的是同一条不抛的路，差距没有出场的机会。提案者当年的编译器上 `pair` 走没走同一条路，笔者没有核到，只能说到这儿。实验给您的启发落在做法上：想让搬移走最快的路，给您的类型的移动操作标 `noexcept`，让实现敢用它。

## 异常保证比 map 弱

性能之外还有一层更隐蔽的差别。P0429R0 的 3.1 节引了 Boost.Container（Boost 这个第三方库里管容器的子库）文档对节点容器和 flat 容器的九条取舍总结，其中一条是：flat 关联容器的异常安全比标准关联容器弱，插入和删除搬移元素时，拷贝或移动构造可能抛异常。咱们把它展开讲。

`map` 插入一个元素，节点是在容器外面构造完毕才挂进去的，构造抛了，容器连碰都没被碰，插入要么成要么不成，容器保持原样。`flat_map` 不一样，插入要把插入点之后的一串元素搬到新位置，搬到一半某个移动构造抛了，数组就停在中间状态：一部分元素已经挪走，一部分还在原地，容器的不变量被打破了。平凡类型不抛，没有这个问题。您要是用带资源、移动操作可能抛的类型，就得想清楚用 `flat_map` 的代码在异常路径上还剩什么保证。这个话题 [为什么做成适配器](08-why-container-adaptor.md)那一篇讲适配器身份时还会提到。

## sorted_unique 和 insert_range 是为哪条算式准备的

逐个插入慢，可很多时候咱们要插的是一大批，提案者在 P0429R0 里记下了一条算式：往大小为 N 的 map 里插 M 个元素，逐个插是 O(M·log(N+M))。M 已知的话，还有另一条路，把 M 个元素追加到数组尾部，再整体重排一次，这样接近 O(N)，快慢取决于排序的实现。提案者接着写道，不少用户早就盼着 Boost 的 `flat_map` 能有这样一个接口。

C++23 里，上面提到的思路对应两个东西。一个是 `std::sorted_unique` 标签，您把它递给构造函数或 `insert`，等于向容器保证这批数据已经排好序、没有重复键，容器省掉排序和去重，直接收下。另一个是 `insert_range` 成员，C++23 给关联容器补上的批量灌数据接口 <RefLink :id="5" preview="cppreference, std::flat_set::insert_range 页面" />，flat 版本拿到一批数据后追加到底层容器尾部，再对这一段排序、跟原有部分归并，省掉了逐个插入时每次都在中间搬位置的功夫。同样的 1 万个元素，逐个 `emplace` 和带 `sorted_unique` 标签的 `insert_range` 各跑三遍：

```terminal
$ g++ -std=c++23 -O2 -o bulk_insert bulk_insert.cpp && ./bulk_insert
逐个 emplace 10000 个=1344 微秒，sorted_unique insert_range 10000 个=27 微秒
逐个 emplace 10000 个=1250 微秒，sorted_unique insert_range 10000 个=18 微秒
逐个 emplace 10000 个=1279 微秒，sorted_unique insert_range 10000 个=19 微秒
```

三遍都在一个数量级上，逐个插入是几十倍的时间。数据要是本来就是有序的，别一个一个塞，批量接口在那儿等着。`sorted_unique` 和 `insert_range` 的具体写法、标签背后您替容器做了什么保证，[flat 容器怎么用](05-four-flat-containers-usage.md)那篇有完整的例子，笔者不在这边重复。

## 拿到引用以后，插一次就当它失效

搬移还有一个跟性能无关的后果，[为什么要有 flat 容器](02-why-flat-containers.md)那一篇提过。cppreference 在 `insert` 页 <RefLink :id="1" preview="cppreference, std::flat_map::insert 页面" /> 写的是，迭代器和引用的失效规则跟底层容器一致，通常是全部迭代器（包括 `end()`）和全部引用失效，`erase` 页 <RefLink :id="2" preview="cppreference, std::flat_map::erase 页面" /> 写的是删除点及其之后的迭代器和引用失效。咱们在上面做过的地址实验就是这件事的实物证据，键 4 的引用在插入后指向的位置已经躺着别的数据了。`map` 没有这个问题，它的元素住在各自的节点上，插别的键动不到这个节点。

::: warning
咱们从 `flat_map` 拿到引用或迭代器以后，中间只要插过一次元素，就把它们全部当失效处理。要改值，找到以后立刻改，或者把键留下来回头重新 `find`。删除也一样，删过之后手里指向删除点及之后位置的引用一个都别再用。
:::

所以笔者建议您，把 flat 容器用在数据建好以后主要拿来查、偶尔成批地改的地方。接下来咱们看[flat 容器怎么用](05-four-flat-containers-usage.md)，四个容器的声明、标签和批量接口在那边讲全。

<ReferenceCard title="参考文献">
  <ReferenceItem
    :id="1"
    author="cppreference.com"
    title="std::flat_map::insert"
    publisher="cppreference.com"
    chapter="线性复杂度与迭代器、引用失效说明"
    url="https://en.cppreference.com/w/cpp/container/flat_map/insert"
  />
  <ReferenceItem
    :id="2"
    author="cppreference.com"
    title="std::flat_map::erase"
    publisher="cppreference.com"
    chapter="失效范围为删除点及其之后"
    url="https://en.cppreference.com/w/cpp/container/flat_map/erase"
  />
  <ReferenceItem
    :id="3"
    author="cppreference.com"
    title="std::is_trivially_copyable"
    publisher="cppreference.com"
    chapter="平凡可拷贝的判据"
    url="https://en.cppreference.com/w/cpp/types/is_trivially_copyable"
  />
  <ReferenceItem
    :id="4"
    author="Zach Laine"
    title="A Standard flat_map (P0429R0)"
    publisher="WG21"
    :year="2016"
    chapter="2.5 节 noexcept 基准发现，3.1 节 Boost 九条取舍，批量插入的算式"
    url="https://www.open-std.org/jtc1/sc22/wg21/docs/papers/2016/p0429r0.pdf"
  />
  <ReferenceItem
    :id="5"
    author="cppreference.com"
    title="std::flat_set::insert_range"
    publisher="cppreference.com"
    chapter="批量追加、排序、归并的描述"
    url="https://en.cppreference.com/w/cpp/container/flat_set/insert_range"
  />
</ReferenceCard>
