---
title: "换掉 flat 容器的底层容器：KeyContainer 与 MappedContainer"
description: "flat_map 与 flat_set 是容器适配器，底层存键和存值的两个容器是模板参数。本篇实测把底层换成 std::deque、std::string、std::array 分别会发生什么，对照 cppreference 列出的要求，并给出嵌入式上换定容容器的方向。"
chapter: 7
order: 9
tags:
  - host
  - cpp-modern
  - intermediate
  - 容器
difficulty: intermediate
platform: host
prerequisites:
  - "map 与 set 深入"
  - "flat_map 跟 map 不一样的地方：两条数组、代理引用与没有节点句柄"
reading_time_minutes: 10
related:
  - "新标准容器：flat_map、inplace_vector 与 mdspan"
  - "flat_map 跟 map 不一样的地方：两条数组、代理引用与没有节点句柄"
cpp_standard: [23]
contributors:
  - github: Charliechen114514
    roles: [author, maintain]
    note:
      zh: "文章撰写与长期维护"
      en: "Article writing and ongoing maintenance"
---

# 换掉 flat 容器的底层容器：KeyContainer 与 MappedContainer

[上一篇](08-why-container-adaptor.md) 讲了 `flat_map` 为什么是适配器，更早的 [flat_map 跟 map 不一样的地方](07-flat-map-vs-map-differences.md)里咱们看到 `flat_map` 的键和值分别躺在两条 `std::vector` 里，`keys()` 和 `values()` 把它们交出来。两条 `vector` 的类型并没有写死，cppreference 给出的声明 <RefLink :id="1" preview="cppreference, std::flat_map 页面" /> 是五个模板参数：

```cpp
template<
    class Key,
    class T,
    class Compare = std::less<Key>,
    class KeyContainer = std::vector<Key>,
    class MappedContainer = std::vector<T>
> class flat_map;
```

`KeyContainer` 存键，`MappedContainer` 存值，`flat_set` 只有一个 `KeyContainer`。标准把 `flat_map` 和 `flat_set` 叫做容器适配器（container adaptor），跟 `std::stack`、`std::queue` 是同一类东西：它们自己不存数据，只在一层现成的序列容器上维护有序这个不变量，也就是不管您怎么插怎么删，键始终是排好序的。笔者这篇就把 `KeyContainer` 和 `MappedContainer` 两个参数换掉试试，看看哪些容器能换、换了以后哪些操作还在。

## 底层容器要满足什么

cppreference 的 `std::flat_map` 页面 <RefLink :id="1" preview="cppreference, std::flat_map 页面" /> 对 `KeyContainer` 和 `MappedContainer` 写了四条要求，`std::flat_set` 页面 <RefLink :id="2" preview="cppreference, std::flat_set 页面" /> 对 `KeyContainer` 写的是同一套。咱们把它亮出来：

- 类型上要是序列容器（SequenceContainer）。
- 它的迭代器要满足 `LegacyRandomAccessIterator`，或者符合 `random_access_iterator` 这个 concept 的要求。
- 对 `flat_map` 还多一句：两条底层容器的 `size()` 和 `max_size()` 不应该抛异常。
- `Key` 必须和 `KeyContainer::value_type` 是同一个类型，`T` 必须和 `MappedContainer::value_type` 是同一个类型，不然程序是非良构的（ill-formed）。

页面还明说了，标准容器里 `std::vector` 和 `std::deque` 满足上述要求。您要是想知道为什么偏偏是随机访问在卡着，想想 `flat_map` 的查找是怎么做的：二分查找每一步都要跳到区间中点，而 `keys().begin() + n` 只有随机访问迭代器才支持。链表跳不到中点，所以进不了门。

下面咱们换几个容器各试一遍，每试一个都回头对照上面四条要求。

## 换成 std::deque

最平顺的一档是 `std::deque`。咱们把两条底层容器都换掉，写法就是把第四、第五个模板参数填满：

<OnlineCompilerDemo
  title="底层容器换成 deque 的 flat_map"
  source-path="code/examples/vol3/flat-containers/09_b_deque_keys.cpp"
  description="运行后看三行判断，底层容器类型确实换成了 deque，keys 返回带 const 的引用，再插一千个元素验证查找和访问都正常。"
  run-options="-Wextra -Wall -std=c++23"
  allow-run
>

```cpp
#include <deque>
#include <flat_map>
#include <iostream>
#include <type_traits>

int main() {
    using M = std::flat_map<int, int, std::less<int>,
                            std::deque<int>, std::deque<int>>;
    M m;
    m.emplace(2, 20);
    m.emplace(1, 10);
    std::cout << "deque 底层: " << m.at(1) << ' ' << (m.find(2) != m.end()) << '\n';
    std::cout << "key_container_type 是 deque<int>: "
              << std::is_same_v<M::key_container_type, std::deque<int>> << '\n';
    std::cout << "keys() 返回 const deque<int>&: "
              << std::is_same_v<decltype(m.keys()), const std::deque<int>&> << '\n';
    for (int i = 0; i < 1000; ++i) m.emplace(i, i);
    std::cout << "插 1000 个后 size=" << m.size() << " at(999)=" << m.at(999) << '\n';
    return 0;
}
```

</OnlineCompilerDemo>

```terminal
$ ./b_deque_keys
deque 底层: 10 1
key_container_type 是 deque<int>: 1
keys() 返回 const deque<int>&: 1
插 1000 个后 size=1000 at(999)=999
```

输出里多打了两行。第二行告诉您 `M::key_container_type` 就是您填进去的 `std::deque<int>`，这个成员类型别名是标准规定的，写泛型代码时拿它来推断类型，比自己去数模板参数列表稳当。第三行是 `keys()` 的返回类型，`const std::deque<int>&`，带 `const`。cppreference 的 `keys()` 页面 <RefLink :id="3" preview="cppreference, std::flat_map::keys 页面" /> 写得清楚，它只有带 `const` 的一个重载，返回底层键容器的常量引用。您拿到底层容器之后只能看、只能读，想通过它 `push_back` 一个乱序的键进去，编不过。适配器靠它护着自己的有序不变量。

## 两条底层容器可以是不同的类型

第四条要求只管 `value_type` 要和元素类型对上，`Key` 对 `KeyContainer::value_type`，`T` 对 `MappedContainer::value_type`，它并没有说两条底层容器必须是同一个类型。咱们把键留在 `vector` 里，值放到 `deque` 里：

<OnlineCompilerDemo
  title="键和值用两种不同的底层容器"
  source-path="code/examples/vol3/flat-containers/09_a_diff.cpp"
  description="运行后输出键存 vector、值存 deque 的 flat_map 能正常插入和访问，说明两条底层容器不必是同一个类型。"
  run-options="-Wextra -Wall -std=c++23"
  allow-run
>

```cpp
#include <deque>
#include <flat_map>
#include <iostream>
#include <string>
#include <vector>

int main() {
    std::flat_map<int, std::string, std::less<int>,
                  std::vector<int>, std::deque<std::string>> m;
    m.emplace(1, "one");
    std::string s = "two";
    m.emplace(2, s);
    std::cout << "两条底层容器类型不同: " << m.at(1) << ' ' << m.at(2) << '\n';
    return 0;
}
```

</OnlineCompilerDemo>

```terminal
$ ./a_diff
两条底层容器类型不同: one two
```

分开选类型在实际工程里有用。键通常是小的、可平凡拷贝的类型，留在连续的 `vector` 上对二分查找最友好。值可能是大的字符串或者带堆内存的对象，您要是更在意两端插入删除的开销，或者不希望一整块连续内存被反复搬动，把存值的容器换成 `deque` 标准是允许的。至于换了以后性能是涨是跌，笔者这篇没有测，不敢替您下判断。

<StructureTrace kind="mixed" />

## std::string 当底层容器：value_type 的要求在管着

`std::string` 也是序列容器，迭代器也是随机访问的，所以它能当 `KeyContainer`。但第四条要求在这里直接卡住：`std::string` 的 `value_type` 是 `char`，所以只有 `Key` 也是 `char` 的时候才能这么填。咱们两种写法都试一下。

咱们看能编过的写法，键用 `char`：

<OnlineCompilerDemo
  title="用 string 当键容器，键是 char"
  source-path="code/examples/vol3/flat-containers/09_c_string_char.cpp"
  description="运行后看键的遍历顺序和 keys 直接打印出来的字符串一致，erase 之后少了一个字符。string 的元素类型是 char，所以只有键是 char 时才能这么填。"
  run-options="-Wextra -Wall -std=c++23"
  allow-run
>

```cpp
#include <flat_map>
#include <iostream>
#include <string>
#include <type_traits>
#include <vector>

int main() {
    using M = std::flat_map<char, int, std::less<char>, std::string, std::vector<int>>;
    static_assert(std::is_same_v<M::key_container_type::value_type, char>);
    M m;
    m.emplace('c', 3);
    m.emplace('a', 1);
    std::cout << "string 当 KeyContainer: begin=" << m.begin()->first
              << " at(c)=" << m.at('c') << " keys()=" << m.keys() << '\n';
    m.erase('a');
    std::cout << "erase 后 keys()=" << m.keys() << " size=" << m.size() << '\n';
    return 0;
}
```

</OnlineCompilerDemo>

```terminal
$ ./c_string_char
string 当 KeyContainer: begin=a at(c)=3 keys()=ac
erase 后 keys()=c size=1
```

`keys()` 直接打印出 `ac`，一个字符一个键，二分查找的载体就是 `std::string` 本身。笔者第一次见到能跑还是挺高兴的，毕竟一个有序的字符集合跟 `std::string` 几乎是一回事。

再看编不过的写法，咱们把键写成 `std::string`：

<OnlineCompilerDemo
  title="键是 string 时 string 容器被断言拦下"
  source-path="code/examples/vol3/flat-containers/09_c_string_key.cpp"
  description="这段编不过，运行后看标准库头文件里的 static assertion failed，信息说键类型 string 和容器的元素类型 char 对不上。"
  run-options="-std=c++23"
  allow-run
>

```cpp
#include <flat_set>
#include <string>

int main() {
    std::flat_set<std::string, std::less<std::string>, std::string> s;
    return 0;
}
```

</OnlineCompilerDemo>

```terminal
$ g++ -std=c++23 -o c_string_key c_string_key.cpp
/usr/include/c++/16/flat_set:73:21: error: static assertion failed
   73 |       static_assert(is_same_v<_Key, typename _KeyContainer::value_type));
  • ‘class std::__cxx11::basic_string<char>’ is not the same as ‘char’
```

libstdc++ 在类模板内部放了一条 `static_assert`，所以 cppreference 说的 ill-formed 到了编译器手里就是刚才那行 `static assertion failed`，信息直接告诉您 `string` 和 `char` 对不上。同样的断言在 `MappedContainer` 那边也有一条，另写一个文件 `c_mapped_string.cpp`，声明 `std::flat_map<std::string, int, std::less<std::string>, std::vector<std::string>, std::string> m;`，`main` 里只留一句 `m.emplace(std::string("a"), 1);`：

```terminal
$ g++ -std=c++23 -o c_mapped_string c_mapped_string.cpp
/usr/include/c++/16/flat_map:75:21: error: static assertion failed
  • ‘int’ is not the same as ‘char’
```

所以 `std::string` 这个选项只有键或值本身是 `char` 的时候才能用，拿它去装 `int` 或 `std::string` 类型的元素，编译器会替您拦住。

## std::list 为什么不行

对照着看一个反例更清楚。`std::list` 是序列容器，但它的迭代器是双向的，不是随机访问的。咱们把它填进 `flat_set`：

<OnlineCompilerDemo
  title="底层容器换成 list，插入编译过不去"
  source-path="code/examples/vol3/flat-containers/09_a_list.cpp"
  description="这段编不过，运行后看报错都落在标准库头文件里，说 list 的迭代器没有下标访问和相减，同时你的调用点 s.insert(1) 也被标了出来。"
  run-options="-std=c++23"
  allow-run
>

```cpp
#include <flat_set>
#include <list>

int main() {
    std::flat_set<int, std::less<int>, std::list<int>> s;
    s.insert(1);
    return 0;
}
```

</OnlineCompilerDemo>

```terminal
$ g++ -std=c++23 -o a_list a_list.cpp
...
a_list.cpp:6:13:   required from here
    6 |     s.insert(1);
      |     ~~~~~~~~^~~
/usr/include/c++/16/flat_set:446:52: error: no match for ‘operator[]’ (operand types are ‘std::_List_const_iterator<int>’ and ‘int’)
/usr/include/c++/16/flat_set:448:47: error: no match for ‘operator[]’ (operand types are ‘std::_List_const_iterator<int>’ and ‘int’)
/usr/include/c++/16/flat_set:450:49: error: no match for ‘operator-’ (operand types are ‘std::_List_const_iterator<int>’ and ‘std::_Flat_set_impl<int, std::less<int>, std::__cxx11::list<int>, false>::const_iterator’ {aka ‘std::__cxx11::list<int>::const_iterator’})
/usr/include/c++/16/flat_set:452:46: error: no match for ‘operator[]’ (operand types are ‘std::__cxx11::list<int>::iterator’ and ‘int’)
...
```

编译命令写在块的第一行，省略号后面还有同类报错，一直排到第 479 行。您看报错位置，落在标准库头文件 `<flat_set>` 里，第 446 行往下，同时 GCC 把您的调用点 `s.insert(1);` 也标了出来。适配器内部要用下标访问和迭代器相减，`list` 的迭代器两样都没有，编译就过不去。标准层面这是不满足随机访问迭代器要求，到了编译器层面表现成 `operator[]` 和 `operator-` 找不到。您以后要是自己写底层容器，看到从标准库头文件深处冒出来的报错，可以直接对照上面列出的四条要求排查。

## 换成定容的 std::array：能查不能改

到了嵌入式上，大家最想要的底层容器肯定是编译期定容、不碰堆的。标准库里现成的是 `std::array<T, N>`，它有随机访问迭代器，是序列容器，`size()` 和 `max_size()` 都是 `constexpr` 也不抛。咱们试试只构造、只查：

<OnlineCompilerDemo
  title="用 array 当底层容器的只查 flat_set"
  source-path="code/examples/vol3/flat-containers/09_c_array_ro.cpp"
  description="运行后看带 sorted_unique 标签构造成功，size 和 max_size 都是 4，查找、lower_bound 和遍历求和全部正常。"
  run-options="-Wextra -Wall -std=c++23"
  allow-run
>

```cpp
#include <array>
#include <flat_set>
#include <iostream>

int main() {
    using S = std::flat_set<int, std::less<int>, std::array<int, 4>>;
    S s(std::sorted_unique, std::array<int, 4>{0, 1, 2, 3});
    std::cout << "array 底层 size=" << s.size() << " max_size=" << s.max_size()
              << " contains(2)=" << s.contains(2) << " lower_bound(2)=" << *s.lower_bound(2) << '\n';
    int sum = 0;
    for (int v : s) sum += v;
    std::cout << "遍历求和=" << sum << '\n';
    return 0;
}
```

</OnlineCompilerDemo>

```terminal
$ ./c_array_ro
array 底层 size=4 max_size=4 contains(2)=1 lower_bound(2)=2
遍历求和=6
```

`sorted_unique` 标签的意思是调用方保证数据已经有序且无重复，容器不必再排序，咱们在[用法那一篇](05-four-flat-containers-usage.md) 讲过。用它构造出来的 `flat_set`，查找、`lower_bound`、遍历全都正常，`max_size()` 也老老实实跟着底层容器报 4。

但 `std::array` 没有 `insert`，也没有 `erase`。咱们在上面那个只查的例子末尾加一句 `s.insert(5);`，存成 `c_array_insert.cpp` 再编，libstdc++ 的报错是这样的：

```terminal
$ g++ -std=c++23 -o c_array_insert c_array_insert.cpp
/usr/include/c++/16/flat_set:483:26: error: ‘using std::_Flat_set_impl<int, std::less<int>, std::array<int, 4>, false>::container_type = struct std::array<int, 4>’ {aka ‘struct std::array<int, 4>’} has no member named ‘insert’
```

`s.erase(1)` 也一样，咱们另存成 `c_array_erase.cpp`，把末尾那句换成 `s.erase(1);` 再编一次：

```terminal
$ g++ -std=c++23 -o c_array_erase c_array_erase.cpp
/usr/include/c++/16/flat_set:673:24: error: ‘using std::_Flat_set_impl<int, std::less<int>, std::array<int, 4>, false>::container_type = struct std::array<int, 4>’ {aka ‘struct std::array<int, 4>’} has no member named ‘erase’
```

所以在这个实现上，拿 `std::array` 当底层容器的 `flat_set` 是一个有序查找表。它在咱们手里构造时填满，之后只读。

::: warning
下面这段只是方向，笔者没有在开发板上验证过，也没有写依赖第三方库的例子。

真正想在嵌入式上拿到一个能插入、能删除、容量有上限、不碰堆的 flat 容器，需要底层容器自己带 `insert` 和 `erase`，并且迭代器是随机访问的。`std::array` 没有 `insert` 和 `erase`，头一个条件就不满足。C++26 的 `std::inplace_vector` 在接口上是朝这个方向设计的，但它跟 `flat_set` 的配合本篇没有编译验证过，不敢说一定能用。您要是手边有定容向量（比如自己写的或者第三方库里的 `static_vector` 一类），拿上面列出的四条要求逐项对一遍，再用本篇的 `a_list.cpp`、`c_array_insert.cpp` 两个报错例子当对照，就能知道它能不能填进去。
:::

cppreference 的 `flat_set` 页面 <RefLink :id="2" preview="cppreference, std::flat_set 页面" /> 在优势列表里写了一条内存消耗：对小对象，flat 容器比别的适配器省内存，对大对象则要看 `KeyContainer::shrink_to_fit()` 是否可用。页面只做到比较，没有说删除元素之后容量会自动缩回去。咱们拿默认 `vector` 底层的 `flat_map` 在 libstdc++ 上试一下：

<OnlineCompilerDemo
  title="erase 之后底层容器的容量并不缩回"
  source-path="code/examples/vol3/flat-containers/09_d_shrink.cpp"
  description="运行后对比 erase 前后的输出，元素少了一个，键容器的 capacity 还是原来的数，想还内存得自己动手收缩。"
  run-options="-Wextra -Wall -std=c++23"
  allow-run
>

```cpp
#include <flat_map>
#include <iostream>

int main() {
    std::flat_map<int, int> m;
    for (int i = 0; i < 1000; ++i) m.emplace(i, i);
    std::cout << "erase 前 keys().capacity()=" << m.keys().capacity() << '\n';
    m.erase(500);
    std::cout << "erase 一个后 size=" << m.size()
              << " keys().capacity()=" << m.keys().capacity() << '\n';
    return 0;
}
```

</OnlineCompilerDemo>

```terminal
$ d_shrink
erase 前 keys().capacity()=1024
erase 一个后 size=999 keys().capacity()=1024
```

`vector` 明明有 `shrink_to_fit()`，libstdc++ 的适配器在 `erase` 之后也没有替您调它，容量还是 1024。您要是关心删除之后的内存，得自己动手，不能指望适配器自动做。

## 本篇的例子一览

本篇的例子分两类。能跑的有五个，`b_deque_keys.cpp`、`a_diff.cpp`、`c_string_char.cpp`、`c_array_ro.cpp`、`d_shrink.cpp`。报错的有五个，`c_string_key.cpp`、`c_mapped_string.cpp`、`a_list.cpp`、`c_array_insert.cpp`、`c_array_erase.cpp`，其中 `c_mapped_string.cpp`、`c_array_insert.cpp` 和 `c_array_erase.cpp` 没有单独贴代码，改法写在正文里。换底层容器时会碰到三类报错，`static assertion failed`、`no match for ‘operator[]'` 和 `has no member named 'insert'`，以后您自己换的时候碰到它们，就知道是哪一条要求没满足。

<ReferenceCard title="参考文献">
  <ReferenceItem
    :id="1"
    author="cppreference.com"
    title="std::flat_map"
    publisher="cppreference.com"
    chapter="模板参数要求、成员类型 key_container_type 与 mapped_container_type"
    url="https://en.cppreference.com/w/cpp/container/flat_map"
  />
  <ReferenceItem
    :id="2"
    author="cppreference.com"
    title="std::flat_set"
    publisher="cppreference.com"
    chapter="KeyContainer 的要求、优势与劣势列表"
    url="https://en.cppreference.com/w/cpp/container/flat_set"
  />
  <ReferenceItem
    :id="3"
    author="cppreference.com"
    title="std::flat_map::keys"
    publisher="cppreference.com"
    chapter="keys() 只有 const 重载"
    url="https://en.cppreference.com/w/cpp/container/flat_map/keys"
  />
</ReferenceCard>
