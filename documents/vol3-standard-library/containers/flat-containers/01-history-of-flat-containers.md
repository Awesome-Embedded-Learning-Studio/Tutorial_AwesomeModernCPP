---
title: "flat 容器的来历：排好序的数组怎么等了二十年才进标准库"
description: "排好序的 vector 加二分查找是个比 C++11 还老的办法，Boost、Chromium 这些项目用了多年，标准库却到 C++23 才收。本篇顺着 Matt Austern 的文章、Loki 的 AssocVector、Boost.Container 的 flat_map、SG14 的 P0038 和 Zach Laine 写了六年的 P0429，讲清 flat 容器这个想法从哪来、在委员会里改了什么、又是怎么走进 C++23 的。"
chapter: 7
order: 1
tags:
  - host
  - cpp-modern
  - intermediate
  - 容器
  - map
difficulty: intermediate
platform: host
reading_time_minutes: 18
prerequisites:
  - "map 与 set 深入"
related:
  - "为什么要有 flat 容器：从红黑树节点跳转讲到连续数组上的二分"
  - "新标准容器：flat_map、inplace_vector 与 mdspan"
cpp_standard: [23]
contributors:
  - github: Charliechen114514
    roles: [author, maintain]
    note:
      zh: "文章撰写与长期维护"
      en: "Article writing and ongoing maintenance"
---

# flat 容器的来历：排好序的数组怎么等了二十年才进标准库

刚好！笔者这里计划稍微错开一点主题，之前的话写代码的时候突然注意到flat系列的容器进入了标准库！索性专门拿出来一个话题好好讲述一下！

如果您对 `std::map` 比较熟悉的话。。。

> 不太熟悉？去[map 与 set 深入](../06-map-set-deep-dive.md)看看！

我们就会知道每个元素住在堆上一个单独的节点里，查找顺着指针在节点之间跳。同一门算法课上您也学过另一条路：把数据放进一条排好序的数组，查找用二分。写起来不超过二十行代码，任何一本算法书都讲，比 C++11 还要老。

可标准库等到 C++23 才把它收进来，变成 `<flat_map>` 和 `<flat_set>`。这么简单的办法，业界用了那么多年，委员会为什么隔了这么久才动手？笔者谈不上一个C++历史专家，只是借助一下 LLM 搜集资料的能力，整理下咯！

## 起点在 2000 年：一篇劝您别用 set 的文章

我们这个小节的主题是 Boost，如果您熟悉Boost，可以知晓 Boost.Container 是 Boost 里管容器的那部分子库，它的非标准容器文档 <RefLink :id="1" preview="Boost.Container 文档，Non-standard containers" /> 开头引了一篇老文章，Matt Austern 的 “Why You Shouldn't Use set, and What You Should Use Instead”，2000 年 4 月发表在 C++ Report 上。文档里引了它的几段原话，意思很直接：**红黑树不是唯一能做到对数时间查找的结构，二分查找只要一条排好序的数组就够。**

Austern 在文章里给过数字，用 g++ 对一百万个元素做一百万次查找，排好序的 `vector<double>` 比 `set` 快，内存只用大概三分之一，代价是插入要从对数时间涨回线性时间。

<StructureTrace kind="sorted" />

## Boost.Container 的 flat_map：跑了十年的现成实现

`AssocVector` 把想法变成了能用的代码，把它变成大规模生产环境里现成实现的是 Boost。Zach Laine 在 2016 年的提案 P0429R0 <RefLink :id="4" preview="Zach Laine, A Standard flat_map, P0429R0, 2016" /> 里写道，这个提案代表的是广泛使用的现成实践，`Boost.FlatMap` 从 2011 年（Boost 1.48）起就可用了。

### 查找比标准关联容器快

单看 `find` 的复杂度，标准对两类容器要求的是同一个档，都是对数。差距出在每次比较之后找数据的那段时间。咱们跟着 `map` 的查找走一遍：每比较一次，代码就顺着一根指针跳到一个单独分配的节点上，这些节点散在堆里，一次跳转很可能就是一次缓存未命中。`flat_map` 的键住在一条排好序的连续数组上，二分就在数组上进行，数组紧凑，刚比较过的位置大多还留在缓存里。

> 我们还真比较过，当然，具体的比较放在后面的文章去了，留一点悬念~

### 迭代比标准关联容器快得多

Boost 文档写的是迭代比标准关联容器快得多，写到查找时只用了一个快字，多出来的两个字是 Boost 文档自己加的。咱们读提案者给的理由，在 P0429R0 的 2.5 节：对连续存储的版本，遍历便宜得多，任何基于节点的关联容器在遍历上永远比不过拍平的版本，遍历多的场景里，这一点可能就是决定运行时表现的那个考虑。P0429R0 的 2.2 节还补了一笔，除 `map` 和 `unordered_map` 以外，各版本的遍历都差不多，都比 `map` 快得多。

为什么连续数组扫起来这么便宜？咱们从硬件那一头说：顺序扫一条连续数组，是硬件预取器最拿手的访问模式，一个 64 字节的缓存行一次装得下 16 个 int，CPU 还在处理这一行，下一行已经取过来了。红黑树的中序遍历是另一个样子，每走一步都要顺着指针去找后继，节点散落在堆里，没有规律可以让预取器猜。

咱们量出来的数字收在 [查找为什么快](03-why-lookup-is-fast.md)那一篇：100 万个元素遍历一遍，`flat_map` 用时不到 `map` 的零头，五遍都在 18 倍上下。那一篇还把遍历和查找的区别说清了：查找的收益跟着缓存大小和键分布变，遍历的收益是存法本身给的，所以稳。

### 迭代器是随机访问的

`map` 的迭代器您只能让它一步一步走，cppreference 的 `std::map` 成员类型表写着，`iterator` 满足 BidirectionalIterator，能做的只有 `++` 和 `--`。`flat_map` 的迭代器满足 `random_access_iterator`，cppreference 的 `std::flat_map` 成员类型表 <RefLink :id="2" preview="cppreference, std::flat_map 页面" /> 这么写。[flat_map 跟 map 不一样的地方](07-flat-map-vs-map-differences.md)那一篇试得最直接，跑在 libstdc++ 上，`it + 2`、`it += 1`、`end() - begin()` 都过了，结果是 3，详情在那一篇。

这个能力从哪来？咱们追到底层：迭代器照着底层容器的迭代器来，底层是随机访问的序列容器，迭代器加 n 就是给数组下标加 n，随机访问是存法带出来的。

这个能力您用起来最直接，两个迭代器隔着几个元素，`flat_map` 一次减法就有答案，`map` 只能一步一步数。拿到 `lower_bound` 的结果以后，减去 `begin()` 直接就是目标元素在容器里的排名。

代价咱们也得认。迭代器解引用交回的是现拼的临时 pair，`auto& [k, v]` 绑不上，改值可以，改键不行。底层容器必须随机访问，因为二分每一步都要跳到区间的中点上，`std::list` 这样的容器进不来，[换掉底层容器](09-custom-underlying-container.md)那一篇讲的就是这个要求，迭代器能随机访问是跟着这个要求来的。

### 每个元素消耗的内存更少

每个元素占多少内存，咱们量地址差最直接。`map` 的每个元素住一个节点，节点里除了键和值，还有三个指针和颜色位，那是挂在树上的结构开销，节点长什么样，[map 与 set 深入](../06-map-set-deep-dive.md) 讲得很细。本机 libstdc++ 上，`map<int, int>` 相邻两个值的地址差 48 字节，8 字节的数据另外要 40 字节的结构开销。`flat_map` 的键和值各占一条数组，一个 `int` 就是 4 个字节。这组数字是 [为什么要有 flat 容器](02-why-flat-containers.md)那一篇地址实验的数。

分配的次数咱们也数一数。`map` 每插一个元素就分配一次堆，分配次数跟着元素个数走。`flat_map` 的数组按容量成倍增长，重新分配落在容量翻倍的那几回上，分配次数按整个容器算，是对数级的。

如今的 Boost 文档在内存消费的条目下还有半句，小对象上省得明显，大对象要调 `shrink_to_fit` 才省。P0429R0 引的条文里没有这半句，只剩 each element 的说法。道理笔者补在这儿：40 字节的结构对 8 字节的键值对是好几倍，对几千字节的大对象就是零头，而数组成倍增长会留出一截没用上的容量，大对象上这一截可能比节点的开销还多。

省的是每个元素那一头，容器自己省不出什么，笔者把那一篇量出的数借来一用：空对象的 `sizeof` 两者都是 48。开头引 Austern 那组数字里，内存只用大概三分之一，说的正是省内存。

### 缓存表现更好，数据在连续内存里

前两条快，原因都落在连续存储上。Boost 把它单列出来，咱们理解是因为它管的面更宽，凡是顺着元素走的操作都快，`lower_bound`、`equal_range`、遍历、从有序范围构造，全都算。

机制咱们摊开看。CPU 从内存搬数据的最小单位是缓存行，本机的缓存行 64 字节。地址相邻的数据，第二次访问大概率还在缓存里，这叫空间局部性，硬件预取器还会顺着访问规律，把后面的数据赶在 CPU 要它之前搬过来。`map` 的一个节点 48 字节，一行装不下两个，比较一次就碰一块大概率不在缓存里的内存。二分的头几步下标跳得远，范围每比一次减半，到后面几步，下标就挤在少数几行里了。

[查找为什么快](03-why-lookup-is-fast.md)那一篇用 `perf` 量过 100 万个 `int` 键每个查一遍的情形：一级数据缓存的未命中，`map` 比 `flat_map` 多出四成上下，末级缓存的未命中两边接近，说明大头差在离 CPU 最近的那一层。整个程序的总耗时差出六倍多。倍数和趋势是咱们能带走的，原样的计数都留在那一篇的 terminal 块里。

C++23 还做了一件事：键和值分成了两条数组，键挤得更紧，二分只碰存放键的一条数组，值再大也不拖累这一趟。分开存的目的之一就是让键贴着缓存，咱们在 [键和值为什么分两条数组](06-why-keys-values-split.md)那一篇读到的提案原话，说的就是这个。

### 迭代器不稳定，插入和删除会让迭代器失效

咱们看付出去的代价里头一条，引用不再稳了。往排好序的数组中间插一个元素，插入点后面的元素全部往后挪一格，原来指向第 k 个元素的迭代器、指针、引用，现在指着的是挪进这个格子的别的东西。数组要是因此重新分配了，全部迭代器和引用一起悬空。删除反过来，元素往前挪，删除点及其之后的迭代器和引用统统失效。躲不开的，它跟着元素住在连续数组里一起来，想不失效只能不搬元素，那就不是 flat 容器了。

P0429R9 <RefLink :id="5" preview="Zach Laine, A Standard flat_map, P0429R9, 2022" /> 出现在 2022 年 6 月 17 日，是提案的最后一版，后来进 C++23 的就是它。咱们看它写明的：flat_map 不满足迭代器失效方面的要求，标准把 flat_map 归在容器适配器一类，同一份条文在讲容器适配器通用要求的地方举了例子，一次 `insert` 可以让全部迭代器失效。cppreference 的 `insert` 页 <RefLink :id="6" preview="cppreference, std::flat_map::insert 页面" /> 写的是失效规则跟底层容器走，通常全部迭代器（含 `end()`）和全部引用失效，`erase` 页 <RefLink :id="7" preview="cppreference, std::flat_map::erase 页面" /> 写的是删除点及其之后的失效。

`map` 为什么能保住引用？咱们回到它的存法上：元素住在各自的节点上，插入只改几根指针，cppreference 的 `std::map::insert` 页 <RefLink :id="3" preview="cppreference, std::map::insert 页面" /> 写明 No iterators or references are invalidated，删除也只失效被删的那个。

光搬移就够让引用失效，不用等到重新分配，实物证据在 [增删为什么慢](04-why-insert-is-slow.md)那一篇的搬移实验里：装三个元素的容器 `capacity` 是 4，再插一个用不着重新分配，键 4 的值还是从 `...68` 挪到了 `...6c`。落到咱们日常的代码上，`find` 之后存下引用，中间插过一次再通过它改值，在 `map` 上是日常，在 `flat_map` 上是未定义行为，那一篇结尾的建议是插过就当全部失效。

### 不能拷贝也不能移动的类型存不进去

为什么存不进去？咱们从搬元素的代价看起。搬一个元素，是在新位置做一次移动或拷贝的构造，或者把元素赋给目标位置上已有的对象，再把旧位置的对象析构掉。一个类型既不能拷贝也不能移动，就哪儿也搬不动，搬不动的类型放不进一条要搬元素的数组。`map` 的元素在节点里原地构造一次，往后就不再动，挂树只改指针，所以 `map` 存得下这类类型。这个限制离咱们也不远，设想一个很自然的用法：给每个键配一把锁，`std::mutex` 既不能拷贝也不能移动。

咱们编两个小程序给您看。头一个把锁存进 `std::map`，第二个存进 `std::flat_map`，源码和编译命令都在下面。

<OnlineCompilerDemo
  title="把 mutex 存进 map，能编能跑"
  source-path="code/examples/vol3/flat-containers/01_mutex_map.cpp"
  description="运行后退出码是 0。map 的元素在节点里原地构造一次，往后不再搬动，所以既不能拷贝也不能移动的 mutex 存得进去。"
  run-options="-std=c++23"
  allow-run
>

```cpp
#include <map>
#include <mutex>

int main()
{
    std::map<int, std::mutex> locks;
    locks.try_emplace(1);
    locks.try_emplace(2);
    return locks.size() == 2 ? 0 : 1;
}
```

</OnlineCompilerDemo>

<OnlineCompilerDemo
  title="把 mutex 存进 flat_map 就编不过"
  source-path="code/examples/vol3/flat-containers/01_mutex_flat.cpp"
  description="这段编不过，运行后看报错，位置落在 vector 搬元素的代码里，原因是 mutex 的拷贝赋值已删除。插入第二个元素要给数组腾位置，mutex 搬不动。"
  run-options="-std=c++23"
  allow-run
>

```cpp
#include <flat_map>
#include <mutex>

int main()
{
    std::flat_map<int, std::mutex> locks;
    locks.try_emplace(1);
    return locks.size() == 1 ? 0 : 1;
}
```

</OnlineCompilerDemo>

```terminal
$ ./mutex_map; echo "退出码 $?"
退出码 0
$ g++ -std=c++23 -o mutex_flat mutex_flat.cpp 2>&1 | grep -E "error:|^mutex_flat"
mutex_flat.cpp:7:22:   required from here
/usr/include/c++/16/bits/vector.tcc:447:19: error: use of deleted function ‘std::mutex& std::mutex::operator=(const std::mutex&)’
mutex_flat.cpp:7:22:   required from here
/usr/include/c++/16/bits/stl_construct.h:129:28: error: no matching function for call to ‘construct_at(std::mutex*&, std::mutex)’
/usr/include/c++/16/bits/stl_construct.h:133:7: error: use of deleted function ‘std::mutex::mutex(const std::mutex&)’
```

咱们把两个结果摆在一起。`std::map<int, std::mutex>` 能编能跑，`std::flat_map<int, std::mutex>` 连头一个元素都插不进去，编译这一关就过不去。三个报错都出在搬元素的路径上，调用方是 `<vector>`：一处要把新元素赋值到腾出来的格子上，两处要把已有元素拷到新位置，而 `std::mutex` 的拷贝赋值和拷贝构造都是删除的。哪怕容器是空的、插的是头一个元素，搬元素的那段代码照样要实例化，照样编不过。

类似的限制也不是 flat_map 独有的，`std::vector<std::mutex>` 同样编不过，限制是从底层容器继承来的，[为什么做成适配器](08-why-container-adaptor.md)那一篇讲了存储怎么交给底层容器，您可以去翻。绕开的办法是把不能动的东西放到会动的指针后面，`std::flat_map<int, std::unique_ptr<std::mutex>>` 能编能跑。

### 异常安全比标准关联容器弱

`map` 给的保证您翻条文就能看到，cppreference 的 `std::map::insert` 异常一栏写的是，任何操作抛了异常，插入都没有效果。节点是在树外面构造好了才挂上去的，构造抛了，容器没被碰过，要么成，要么不成。删除更是碰不到别的元素。

咱们看 `flat_map` 弱在哪。插入的时候，二分找出该去的位置，然后把插入点之后的一串元素搬到新位置，再在空出来的格子上构造新元素。搬到一半，某个移动或拷贝抛了，一部分元素已经挪走，一部分还在原地。标准对此只承诺到 P0429R9 条文里那一句，任何成员函数抛异常退出，不变量会被恢复，条文注释里补了一句，恢复不变量可能让 flat_map 整个被清空。条文保证到容器还能接着用为止，里面的元素可能已经没了。P0429R0 的 3.2.5 节写得更直接，关联容器那套异常安全保证对 flat_map 不适用。

### 插入和删除比标准关联容器慢，元素不可移动时尤其慢

慢，慢在搬元素，咱们把两边的插入过程各过一遍。`map` 插入是沿着树比 log₂N 次、分配一个节点、改几根指针，别的元素一个不碰。`flat_map` 插入是二分找位置，这部分是对数的，再加上把插入点之后的元素全部挪一格，这部分是线性的。删除反过来挪。P0429R9 的条文把这一点写明了，插入或删除单个元素的操作，时间复杂度是线性的，带插入位置提示的那些重载也是线性的，因为提示省掉的只是找位置那一步，搬元素的功夫一点没省。cppreference 的 `insert` 和 `erase` 页写的同样是与 `size()` 成线性，[增删为什么慢](04-why-insert-is-slow.md)那一篇都引过。

提案者的基准也指向这里，咱们看两节。P0429R0 的 2.1 节写道，插入在连续存储的实现上更慢并不意外，Boost.FlatMap 和排好序的 `vector<pair<int, int>>` 的增长曲线最陡。P0429R0 的 2.4 节还补了一句，删除的表现和插入几乎一样。

标题里那句元素不可移动时尤其慢，咱们把代价算一算就明白了。搬可移动的类型是交接资源，`string` 的移动是把指向字符缓冲的指针接过来，不分配内存。搬不可移动的类型只能拷贝，`string` 的拷贝是一次堆分配加一次复制，往 100 万元素的数组前面插一个，就是 100 万次拷贝、100 万次分配。如今的 Boost 文档在九条前面还写了一句，move 语义进来以后，插入和删除快了不少，反过来说，留下的慢路就是不可移动的这一类。还有一层压在上面：元素的移动可能抛异常时，实现在重新分配时不敢用移动，退回更慢的拷贝，那一篇讲 noexcept 的一节说的就是这个。提案者在 P0429R0 的 2.5 节说，特殊成员函数不抛的自定义类型快出一大截，那一篇把实验重跑了一遍，本机两组数字相差很小，没有量出提案里那个差距，原因那一篇自己做了分析。

## 标准之外：名字带 flat 的各是各

标准定下来的时候，外面早就有一圈现成实现，各家不完全一样。Boost.Container 的 `flat_map` 咱们已经讲过，C++23 的 `std::flat_map` 和它还不太一样，Boost 存的是一条装 `pair` 的数组，标准版是键值两条平行容器。

Chromium 是 Chrome 浏览器背后的开源工程，它的基础库 base 里有自己的 `base::flat_map`，卷九有一套逐文件读它源码的系列，入口是 [flat_map 前置知识（零）](../../../vol9-open-source-project-learn/chrome/03_flat_map/full/pre-00-flat-map-ordered-assoc-container-intro.md)，您从那里进。

## 我们的历史和选择原因就到这里

是的，先讲这么多，我们下一篇看看，为什么一些场景下选择 `flat_*`类型的容器。

<ReferenceCard title="参考文献">
  <ReferenceItem
    :id="1"
    author="Boost"
    title="Boost.Container 文档：Non-standard containers"
    publisher="boost.org"
    chapter="开头引 Matt Austern 2000 年 C++ Report 文章的几段原话"
    url="https://www.boost.org/doc/libs/latest/doc/html/container/non_standard_containers.html"
  />
  <ReferenceItem
    :id="2"
    author="cppreference.com"
    title="std::flat_map"
    publisher="cppreference.com"
    chapter="成员类型表"
    url="https://en.cppreference.com/w/cpp/container/flat_map"
  />
  <ReferenceItem
    :id="3"
    author="cppreference.com"
    title="std::map::insert"
    publisher="cppreference.com"
    chapter="迭代器失效一栏"
    url="https://en.cppreference.com/w/cpp/container/map/insert"
  />
  <ReferenceItem
    :id="4"
    author="Zach Laine"
    title="A Standard flat_map (P0429R0)"
    publisher="WG21"
    :year="2016"
    chapter="2.1、2.4、2.5 节的基准讨论，3.2 节的设计"
    url="https://www.open-std.org/jtc1/sc22/wg21/docs/papers/2016/p0429r0.pdf"
  />
  <ReferenceItem
    :id="5"
    author="Zach Laine"
    title="A Standard flat_map (P0429R9)"
    publisher="WG21"
    :year="2022"
    chapter="进 C++23 的定稿，修订记录在 0.1 节"
    url="https://www.open-std.org/jtc1/sc22/wg21/docs/papers/2022/p0429r9.pdf"
  />
  <ReferenceItem
    :id="6"
    author="cppreference.com"
    title="std::flat_map::insert"
    publisher="cppreference.com"
    chapter="线性复杂度与迭代器失效说明"
    url="https://en.cppreference.com/w/cpp/container/flat_map/insert"
  />
  <ReferenceItem
    :id="7"
    author="cppreference.com"
    title="std::flat_map::erase"
    publisher="cppreference.com"
    chapter="失效范围为删除点及其之后"
    url="https://en.cppreference.com/w/cpp/container/flat_map/erase"
  />
</ReferenceCard>
