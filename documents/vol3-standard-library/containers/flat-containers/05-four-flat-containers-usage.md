---
title: "flat 容器怎么用：flat_map、flat_set 与 multi 版本"
description: "四个 flat 容器的头文件怎么分、sorted_unique 与 sorted_equivalent 标签怎么省掉一次排序、insert_range 怎么批量灌数据，flat_map 上 insert、insert_or_assign、try_emplace、at、contains 各自的返回，以及 flat_multimap、flat_multiset 上 equal_range、count、erase(key) 的用法。输出原样贴在代码后面。"
chapter: 7
order: 5
tags:
  - host
  - cpp-modern
  - intermediate
  - 容器
  - map
difficulty: intermediate
platform: host
reading_time_minutes: 12
prerequisites:
  - "map 与 set 深入：红黑树、异构查找与节点句柄"
  - "为什么要有 flat 容器：从红黑树节点跳转讲到连续数组上的二分"
related:
  - "新标准容器：flat_map、inplace_vector 与 mdspan"
  - "为什么要有 flat 容器：从红黑树节点跳转讲到连续数组上的二分"
cpp_standard: [23]
contributors:
  - github: Charliechen114514
    roles: [author, maintain]
    note:
      zh: "文章撰写与长期维护"
      en: "Article writing and long-term maintenance"
---

# flat 容器怎么用：flat_map、flat_set 与 multi 版本

[为什么要有 flat 容器](02-why-flat-containers.md)和[增删为什么慢](04-why-insert-is-slow.md)两篇把 flat 容器的代价交换讲清了：查找和遍历换来连续数组上的二分，增删变成线性搬移，迭代器说失效就失效。这一篇咱们把四个容器本身的用法过一遍，从声明和构造讲起，再看批量灌数据，以及单个插入的几种写法，multi 版本上怎么处理等价键（也就是比较器认为相等的键）也放在后面。跟 `map` 不一样的几处，放在[flat_map 跟 map 不一样的地方](07-flat-map-vs-map-differences.md)那一篇讲。

## 四个容器，两个头文件

`flat_map` 和 `flat_multimap` 住在 `<flat_map>` 里，`flat_set` 和 `flat_multiset` 住在 `<flat_set>` 里。这个分法跟 `map`、`set` 的头文件是对应的，不过笔者自己写的时候还是会顺手只写一个 `#include`，然后看编译器报错。只包含 `<flat_map>` 就去声明 `flat_multiset`，g++ 的输出是这样的：

```cpp
#include <flat_map>

std::flat_multiset<int> s;

int main() { return 0; }
```

```terminal
$ g++ -std=c++23 -c h.cpp
h.cpp:3:6: error: ‘flat_multiset’ in namespace ‘std’ does not name a template type; did you mean ‘flat_multimap’?
```

报错里 `did you mean 'flat_multimap'` 这一句说明 `<flat_map>` 只带进了两个 map 版本，另外两个要您自己把 `<flat_set>` 加上。这一篇咱们全用默认底层 `std::vector`，怎么换掉它是[换底层容器那一篇](09-custom-underlying-container.md)的事。

## 构造：数据从哪来，排没排好

最常见的来源是初始化列表，跟 `std::set` 一样，您给它乱序的值，它自己排好：

```cpp
std::flat_set<int> s{3, 1, 2};
std::flat_multiset<int> ms{3, 1, 3, 2};
```

手里已经有一个范围的时候，`std::from_range` 这个标签能用上，省得您写 `begin()`、`end()` 两个迭代器。咱们把同一份带重复的数据分别灌进 `flat_set` 和 `flat_multiset`，顺便用 `sorted_unique` 标签从两条 `vector` 拼一个 `flat_map`：

<OnlineCompilerDemo
  title="用初始化列表、from_range 和 sorted_unique 构造三个容器"
  source-path="code/examples/vol3/flat-containers/05_a.cpp"
  description="运行后打印三行。第一行是带 sorted_unique 标签从两条 vector 拼出的 flat_map，第二行是 from_range 灌进 flat_set 的去重结果，第三行是同一份数据灌进 flat_multiset 的保留重复结果。"
  run-options="-std=c++23"
  allow-run
>

```cpp
#include <flat_map>
#include <flat_set>
#include <print>
#include <string>
#include <vector>

int main() {
    std::vector<int> keys{1, 2, 3};
    std::vector<std::string> values{"one", "two", "three"};
    std::flat_map<int, std::string> m(std::sorted_unique, keys, values);

    std::vector<int> dup{3, 1, 2, 3, 1};
    std::flat_set<int> unique_set(std::from_range, dup);
    std::flat_multiset<int> multi_set(std::from_range, dup);

    for (auto const& [k, v] : m) std::print("({},{}) ", k, v);
    std::println();
    for (int x : unique_set) std::print("{} ", x);
    std::println("size={}", unique_set.size());
    for (int x : multi_set) std::print("{} ", x);
    std::println("size={}", multi_set.size());
    return 0;
}
```

</OnlineCompilerDemo>

```terminal
$ ./a
(1,one) (2,two) (3,three)
1 2 3 size=3
1 1 2 3 3 size=5
```

同一份 `{3, 1, 2, 3, 1}`，`flat_set` 排完以后把重复的 1 和 3 各去掉一个，剩 3 个元素，`flat_multiset` 全留着，5 个。`flat_map` 那一行走的是另一条路，它接收的是两条已经排好序的 `vector`，一条键一条值，然后带上 `std::sorted_unique` 标签。这个标签的意思是“笔者向您保证这些数据已经按比较规则排好、而且没有重复键，您别再排一遍了”。cppreference 写得很直接 <RefLink :id="1" preview="cppreference, std::flat_set 构造函数 页面" />：带 `sorted_unique` 标签的构造是常数时间，不带标签的那版要自己排序再去重，N 个元素是 N log N。

跟 `sorted_unique` 配对的是 `sorted_equivalent`，用在 multi 版本上：数据已经排好，但允许有等价键，不用去重。对默认的 `std::less<int>` 来说，等价键就是值相同的键。两个标签都是 C++23 新加的。笔者自己的取舍是，只有数据确实是从别的有序容器里原样搬过来的时候才用标签，其他时候老老实实让它排，多花一次排序换来的是不用自己保证任何事。

::: warning
带标签就等于您替容器做了保证，容器不会再替您检查。cppreference 上写的是，如果数据其实没排好或者有重复，行为未定义。笔者在 libstdc++ 上把 `{1, 1, 2}` 分别灌进带 `sorted_unique` 的 `flat_set` 和带 `sorted_equivalent` 的 `flat_multiset`，什么都没报：

<OnlineCompilerDemo
  title="带重复键的数据灌进两个标签版本"
  source-path="code/examples/vol3/flat-containers/05_d.cpp"
  description="把没排好去重的 {1, 1, 2} 分别交给 sorted_unique 的 flat_set 和 sorted_equivalent 的 flat_multiset。运行后看 flat_set 里两个 1 原样躺着而 count(1) 只数到 1，这就是带标签却没兑现保证的后果，标准说这是未定义行为。"
  run-options="-std=c++23"
  allow-run
>

```cpp
#include <flat_set>
#include <print>
#include <vector>

int main() {
    std::flat_set<int> s(std::sorted_unique, std::vector<int>{1, 1, 2});
    std::print("flat_set 里: ");
    for (int x : s) std::print("{} ", x);
    std::println("size={} count(1)={}", s.size(), s.count(1));
    std::flat_multiset<int> ms(std::sorted_equivalent, std::vector<int>{1, 1, 2});
    std::print("flat_multiset 里: ");
    for (int x : ms) std::print("{} ", x);
    std::println("size={} count(1)={}", ms.size(), ms.count(1));
    return 0;
}
```

</OnlineCompilerDemo>

```terminal
$ ./d
flat_set 里: 1 1 2 size=3 count(1)=1
flat_multiset 里: 1 1 2 size=3 count(1)=2
```

`flat_set` 里两个 1 原样躺着，`size()` 是 3，而 `count(1)` 只数到 1。也就是说，带着重复键进去以后，您用 `count` 去找那个键，本机看到的结果是只当它有一个。标准没规定这时该发生什么，换一个实现可能是别的现象。
:::

## insert_range：一次灌一批

`insert_range` 是 C++23 给所有关联容器补上的成员，`std::map` 和 `std::set` 也有。flat 容器上它的实现思路值得您知道一下，因为它决定了这批数据怎么进去。cppreference 是这样描述的 <RefLink :id="2" preview="cppreference, std::flat_set::insert_range 页面" />：整批元素追加到底层容器尾部，接着只对新增的这一段排序，最后把两段有序的序列归并成一段。对 `flat_set` 和 `flat_map` 来说，它们只收唯一键，归并完还会把重复键只留一个。复杂度是 N 加上 M 乘 log M，N 是原来有的元素数，M 是这一批的数量。跟逐个 `insert` 比，逐个插入每个元素都要在中间挪位置，批量归并就省下了这部分搬移。

咱们给 `flat_map`、`flat_set`、`flat_multiset` 各灌一批，再给 `flat_map` 补一个带标签的版本看看：

<OnlineCompilerDemo
  title="insert_range 给四个容器批量灌数据"
  source-path="code/examples/vol3/flat-containers/05_b.cpp"
  description="运行后看四行输出，同一批乱序数据灌进 flat_map、flat_set、flat_multiset，第二行和第三行对比重复键是合并还是保留，最后一行是带 sorted_unique 标签的追加版本。"
  run-options="-std=c++23"
  allow-run
>

```cpp
#include <flat_map>
#include <flat_set>
#include <print>
#include <vector>

int main() {
    std::vector<std::pair<int, int>> batch{{1, 10}, {3, 30}, {2, 20}};
    std::flat_map<int, int> m;
    m.insert_range(batch);
    for (auto const& [k, v] : m) std::print("({},{}) ", k, v);
    std::println();

    std::flat_set<int> s{1, 3, 5};
    s.insert_range(std::vector<int>{4, 2, 3});
    for (int x : s) std::print("{} ", x);
    std::println("size={}", s.size());

    std::flat_multiset<int> ms{1, 3, 5};
    ms.insert_range(std::vector<int>{4, 2, 3});
    for (int x : ms) std::print("{} ", x);
    std::println("size={}", ms.size());

    std::vector<std::pair<int, int>> sorted{{4, 40}, {6, 60}};
    m.insert_range(std::sorted_unique, sorted);
    for (auto const& [k, v] : m) std::print("({},{}) ", k, v);
    std::println();
    return 0;
}
```

</OnlineCompilerDemo>

```terminal
$ ./b
(1,10) (2,20) (3,30)
1 2 3 4 5 size=5
1 2 3 3 4 5 size=6
(1,10) (2,20) (3,30) (4,40) (6,60)
```

咱们看第二行和第三行，同一批 `{4, 2, 3}` 分别灌进 `flat_set` 和 `flat_multiset`，`flat_set` 里原有的 3 和新来的 3 合成一个，`flat_multiset` 里两个 3 都留着。最后那个 `insert_range(std::sorted_unique, sorted)` 是带标签的版本，它要求这一批本身有序且无重复，代价是整个操作只跟合并后的元素总数成线性关系。请注意标签保证的是传进去的这一批有序，容器里原有的那部分本来就是有序的，所以两段可以直接归并。

这里有一个限制：传给 `insert_range` 的范围不能跟容器自己重叠，cppreference 把这也列为未定义行为 <RefLink :id="2" preview="cppreference, std::flat_set::insert_range 页面" />。您要从容器里拿一段再灌回自己，中间得复制一份到别的容器。

## flat_map 上单个插入的四种写法

批量之外，日常更常见的是一个一个插。`flat_map` 上 `insert`、`insert_or_assign`、`try_emplace`、`operator[]` 四个都能塞东西，区别在于键已经存在时各自怎么办。咱们把四种写法排在一起跑一遍：

<OnlineCompilerDemo
  title="flat_map 单个插入四种写法各自的行为"
  source-path="code/examples/vol3/flat-containers/05_c.cpp"
  description="运行后逐行看 insert 遇到重复键返回 false 且不动旧值，insert_or_assign 覆盖，try_emplace 键已存在就什么都不做，at 查不到键抛异常，erase 返回删掉的个数。"
  run-options="-std=c++23"
  allow-run
>

```cpp
#include <flat_map>
#include <print>

int main() {
    std::flat_map<int, int> m;
    auto [it, ok] = m.insert({1, 10});
    std::println("insert 新键: ok={} 值={}", ok, it->second);
    auto [it2, ok2] = m.insert({1, 99});
    std::println("insert 重复键: ok2={} 值={}", ok2, it2->second);

    auto r = m.insert_or_assign(1, 11);
    std::println("insert_or_assign: 是否新插={} 值={}", r.second, m.at(1));

    m.try_emplace(2, 20);
    m.try_emplace(2, 22);
    std::println("try_emplace 两次后 m[2]={}", m[2]);

    std::println("contains(2)={} contains(9)={}", m.contains(2), m.contains(9));
    try {
        (void)m.at(9);
    } catch (const std::out_of_range& e) {
        std::println("at(9) 抛 out_of_range: {}", e.what());
    }
    std::println("erase(2) 返回 {}", m.erase(2));
    return 0;
}
```

</OnlineCompilerDemo>

```terminal
$ ./c
insert 新键: ok=true 值=10
insert 重复键: ok2=false 值=10
insert_or_assign: 是否新插=false 值=11
try_emplace 两次后 m[2]=20
contains(2)=true contains(9)=false
at(9) 抛 out_of_range: flat_map::at
erase(2) 返回 1
```

咱们逐个看输出。`insert` 返回的是 `pair<iterator, bool>`，键已经存在时 `bool` 是 false，而且已有的值不动，所以第二次 `insert({1, 99})` 之后值还是 10。`insert_or_assign` 在键存在的时候会用新值覆盖，返回值里那个 `bool` 告诉您这次是覆盖还是新插，这里是 false，值变成了 11。`try_emplace` 的逻辑跟 `insert` 一样，键存在就什么都不做，所以第二次 `try_emplace(2, 22)` 没生效，`m[2]` 还是 20，这一点跟 `map` 上的行为一致。

`at` 找不到会抛 `out_of_range`，异常信息里带着 `flat_map::at` 这个名字，这是 libstdc++ 自己填的。`operator[]` 找不到键的话会默认构造一个值塞进去。上面那行读 `m[2]` 的时候键 2 已经被 `try_emplace` 插进去了，走不到默认构造那一步。`erase(key)` 返回删掉的元素个数，在 `flat_map` 上只可能是 0 或 1。`flat_set` 的 `insert` 同样返回 `pair<iterator, bool>`，重复插入时 `bool` 是 false，它的 `count` 也只会是 0 或 1，您要是想知道某个值在不在，`contains` 读起来更直接。

## multi 版本：等价键怎么找、怎么数、怎么删

`flat_multimap` 和 `flat_multiset` 允许等价键同时存在，跟 `std::multimap`、`std::multiset` 一样。有等价键以后，`find` 只交回其中一个，想把同一个键下的所有元素都拿到，得用 `equal_range`。它返回一对迭代器，左闭右开，您可以把它们理解成 `lower_bound` 和 `upper_bound` 的返回值，一个指向不小于该键的首个元素，另一个指向大于该键的首个元素。咱们往一个 `flat_multimap` 里乱序插几条，再看：

<OnlineCompilerDemo
  title="multi 版本上找齐、数清、删光等价键"
  source-path="code/examples/vol3/flat-containers/05_m1.cpp"
  description="运行后第一行看等价元素按键分组且组内保持插入顺序，再看 equal_range 把同一个键下的元素一次拿全，count 数出个数，erase 按键删光并返回删掉的个数，最后是 flat_multiset 上的同样操作。"
  run-options="-std=c++23"
  allow-run
>

```cpp
#include <flat_map>
#include <flat_set>
#include <iterator>
#include <print>
#include <string>

int main() {
    std::flat_multimap<std::string, int> mm;
    mm.insert({"b", 1});
    mm.insert({"a", 2});
    mm.insert({"d", 6});
    mm.insert({"b", 3});
    mm.insert({"a", 4});
    mm.insert({"c", 5});
    mm.insert({"d", 7});
    for (auto const& [k, v] : mm) std::print("({},{}) ", k, v);
    std::println();

    auto [lo, hi] = mm.equal_range("b");
    std::print("equal_range(b): ");
    for (auto it = lo; it != hi; ++it) std::print("({},{}) ", it->first, it->second);
    std::println("count={}", std::distance(lo, hi));
    std::println("count(a)={} count(z)={}", mm.count("a"), mm.count("z"));
    std::println("erase(a) 返回 {}", mm.erase("a"));
    for (auto const& [k, v] : mm) std::print("({},{}) ", k, v);
    std::println();
    std::println("find(b)->second={}", mm.find("b")->second);

    std::flat_multiset<int> ms{3, 1, 3, 2, 3};
    auto [lo2, hi2] = ms.equal_range(3);
    std::print("multiset equal_range(3): ");
    for (auto it = lo2; it != hi2; ++it) std::print("{} ", *it);
    std::println("count={}", ms.count(3));
    std::println("lower_bound(2)={} upper_bound(3)==end: {}",
                 *ms.lower_bound(2), ms.upper_bound(3) == ms.end());
    return 0;
}
```

</OnlineCompilerDemo>

```terminal
$ ./m1
(a,2) (a,4) (b,1) (b,3) (c,5) (d,6) (d,7)
equal_range(b): (b,1) (b,3) count=2
count(a)=2 count(z)=0
erase(a) 返回 2
(b,1) (b,3) (c,5) (d,6) (d,7)
find(b)->second=1
multiset equal_range(3): 3 3 3 count=3
lower_bound(2)=2 upper_bound(3)==end: true
```

<StructureTrace kind="equal" />

第一行输出的顺序值得您看一眼。咱们插入的顺序是 b、a、d、b、a、c、d，排完以后按键分组，同一个键内部的顺序是插入顺序，所以 b 下面是 1 在前 3 在后。cppreference 对此有一句说明 <RefLink :id="3" preview="cppreference, std::flat_multiset::equal_range 页面" />，不带提示的 `insert` 和 `emplace` 总是插到上界位置，因此等价元素保持插入顺序，例外是您用过带提示的 `insert` 或 `emplace_hint` 把元素插到了别的位置。

`count` 在 multi 版本上才真正有用，它返回等价键的个数，`count("z")` 返回 0。`erase(key)` 传一个键会把该键下所有元素一起删掉，返回删掉的个数，这里是 2，删完以后 a 两条都没了，其他键不受影响。如果您只想删其中一个，得用 `erase(iterator)`，迭代器可以从 `equal_range` 交回来的范围里拿。

最后一组是 `flat_multiset`，`equal_range(3)` 交回三个 3，`count(3)` 是 3。`lower_bound` 和 `upper_bound` 的语义跟上文说的一样，`upper_bound(3)` 指到了 `end()`，因为 3 是最大的元素。到这里四个容器的用法您都跑过一遍了。它们跟 `map` 不一样的地方本篇没有碰到，比如用 `auto&` 接结构化绑定会编不过，比如没有节点句柄，这两类差别，后面 [flat_map 跟 map 不一样的地方](07-flat-map-vs-map-differences.md)那一篇专门讲。

<ReferenceCard title="参考文献">
  <ReferenceItem
    :id="1"
    author="cppreference.com"
    title="std::flat_set 构造函数"
    publisher="cppreference.com"
    chapter="sorted_unique 标签的语义与复杂度"
    url="https://en.cppreference.com/w/cpp/container/flat_set/flat_set"
  />
  <ReferenceItem
    :id="2"
    author="cppreference.com"
    title="std::flat_set::insert_range"
    publisher="cppreference.com"
    chapter="追加、排序、归并的实现描述与复杂度"
    url="https://en.cppreference.com/w/cpp/container/flat_set/insert_range"
  />
  <ReferenceItem
    :id="3"
    author="cppreference.com"
    title="std::flat_multiset::equal_range"
    publisher="cppreference.com"
    chapter="等价元素的插入顺序说明"
    url="https://en.cppreference.com/w/cpp/container/flat_multiset/equal_range"
  />
</ReferenceCard>
