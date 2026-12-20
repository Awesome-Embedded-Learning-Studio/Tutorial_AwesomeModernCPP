---
title: "flat_map 跟 map 不一样的地方：两条数组、代理引用与没有节点句柄"
description: "把 std::map 的使用习惯搬到 flat_map 上，好几行顺手的写法会编不过：键和值分两条数组存（libstdc++ 上 keys()/values() 只给只读视图），迭代器交回的是 pair<const K&, V&> 临时对象所以 auto& [k, v] 编不过，迭代器改不了键，没有 extract(key) 节点句柄，extract() 只能对右值调、replace() 接回去，operator[] 要求 mapped 类型可默认构造。标准规定部分对照 cppreference 的 flat_map 页面。"
chapter: 7
order: 7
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
  - "新标准容器：flat_map、inplace_vector 与 mdspan"
cpp_standard: [23]
contributors:
  - github: Charliechen114514
    roles: [author, maintain]
    note:
      zh: "文章撰写与长期维护"
      en: "Article writing and ongoing maintenance"
---

# flat_map 跟 map 不一样的地方：两条数组、代理引用与没有节点句柄

## 从 map 搬过来，哪几行会编不过

[上一篇](06-why-keys-values-split.md) 讲了键和值为什么分两条数组，再往前[用法那一篇](05-four-flat-containers-usage.md)把四个 flat 容器的用法走了一遍，`insert`、`find`、`erase`、`operator[]` 都在，看上去把 `std::map` 换个类型名就能用。咱们把 [map 与 set 深入](../06-map-set-deep-dive.md) 里那些顺手的写法原样搬过来试一遍，通过 `values()` 改值、`auto& [k, v]`、改 `first`、`extract(key)`、对左值调 `extract()`、`operator[]` 配上不能默认构造的类型，都会编不过，最后一节的 `flat_map<int, bool>` 也是一用起来就报错。其中改 `first` 和 `operator[]` 在 map 上同样编不过，算复习，放在这里是因为搬代码时会一起遇到。

另外 `auto [k, v]` 编得过，结果却跟笔者预想的不一样。这些差异全部来自同一个事实：flat_map 没有节点，键和值分别躺在两条有序数组里，容器里根本不存在一个把键和值装在一起的 pair 对象。这一篇咱们把这些写法都在 libstdc++ 上编译了一遍，多数能在下面的输出里看到报错，个别几处只在正文里引一句报错原文，再对照 cppreference 看标准是怎么规定的。

您看到的报错信息很长，下面只保留第一行 `error`，中间省略的部分用 `...` 代替。

## 键和值是两条数组：keys() 与 values()

cppreference 的 flat_map 页面 <RefLink :id="1" preview="cppreference, std::flat_map 页面" /> 开头就把结构说清楚了：它是对两个底层容器的包装，键容器排好序，值容器按下标跟键对齐，两个容器的元素个数始终相同。顺着这个结构，它多了两个 map 没有的成员函数 `keys()` 和 `values()`，直接把两条数组交给您。

<OnlineCompilerDemo
  title="keys 和 values 交出两条数组"
  source-path="code/examples/vol3/flat-containers/07_keys_values.cpp"
  description="运行后打印键数组和值数组的内容，能看到键排好序、值按下标与键对齐，两个成员把两条底层容器直接交给您。"
  run-options="-std=c++23"
  allow-run
>

```cpp
#include <flat_map>
#include <print>
#include <string>

int main()
{
    std::flat_map<int, std::string> m{{1, "a"}, {2, "b"}, {3, "c"}};
    std::println("keys = {}", m.keys());
    std::println("values = {}", m.values());
}
```

</OnlineCompilerDemo>

```terminal
$ ./keys_values
keys = [1, 2, 3]
values = ["a", "b", "c"]
```

咱们可以把 `keys()` 和 `values()` 交回的数组当成只读视图来用。您要是想通过 `values()` 批量改值，笔者拿 `flat_map<int, int>` 试了 `for (auto& v : m.values()) v *= 10;`，在 libstdc++ 上编不过，报错是 `assignment of read-only reference 'v'`。原因是这个实现里 `keys()` 和 `values()` 都只有返回 `const&` 的重载，翻 `/usr/include/c++/16/flat_map` 能看到两个函数都标着 `const noexcept`。要改值，后面讲随机访问迭代器的时候咱们会拿它改，`at()` 也能写，到讲 operator[] 的时候会用到。

## 迭代器交回的是临时 pair，auto& [k, v] 绑不上

这是搬代码时最容易遇到的一处。`std::map` 的元素本身就是 `pair<const Key, T>` 类型的对象，`auto& [k, v]` 绑的是节点里那个 pair 的引用。flat_map 里没有这样的对象，键在第 i 个位置，值也在第 i 个位置，您解引用迭代器的时候，它只能现场拼一个 `pair<const Key&, T&>` 给您用。cppreference 的成员类型表写得很明确，`reference` 是 `std::pair<const key_type&, mapped_type&>`，`value_type` 是 `std::pair<key_type, mapped_type>`，两者是不同的类型。

<OnlineCompilerDemo
  title="auto 引用绑定结构化绑定编不过"
  source-path="code/examples/vol3/flat-containers/07_proxy.cpp"
  description="这段编不过，运行后看报错的第 7 行，说的是非常量左值引用绑不上右值，那个右值就是解引用时现场拼出来的临时 pair。"
  run-options="-std=c++23"
  allow-run
>

```cpp
#include <flat_map>
#include <string>

int main()
{
    std::flat_map<int, std::string> m{{1, "a"}};
    for (auto& [k, v] : m) {
        (void)k;
        (void)v;
    }
}
```

</OnlineCompilerDemo>

```terminal
$ g++ -std=c++23 -o proxy proxy.cpp
proxy.cpp: In function ‘int main()’:
proxy.cpp:7:25: error: cannot bind non-const lvalue reference of type ‘std::pair<const int&, std::__cxx11::basic_string<char>&>&’ to an rvalue of type ‘std::_Flat_map_impl<...>::_Iterator<false>::reference’ {aka ‘std::pair<const int&, std::__cxx11::basic_string<char>&>’}
```

报错里的 rvalue 就是那个现场拼出来的临时 pair，非常量左值引用绑不上右值，这是语言层面的限制。笔者把 `auto&& [k, v]`、`auto [k, v]` 和 `const auto& [k, v]` 三种写法跑了一遍，都能编过，输出都是 `(1,a) (2,b)`。

`auto&&` 让 `k`、`v` 直接引用容器里的元素，改 `v` 会落到容器上。写到 `auto [k, v]` 的时候笔者一开始想错了，以为按值就是拷贝了一份键值。实测改 `v` 之后 `at()` 跟着变，原因是按值拷贝的是那个临时 pair，而它里面只装着两个引用，`k`、`v` 名字绑到的还是容器里的元素。`const auto&` 是只读的。所以从 map 搬代码时，笔者建议把 `auto& [k, v]` 统一改成 `auto&& [k, v]`，语义最接近原来的写法，真要一份值的拷贝就另外写一句 `std::string copy = v;`。

## 迭代器是随机访问的，改值可以，改键不行

咱们翻到 cppreference 的成员类型表 <RefLink :id="1" preview="cppreference, std::flat_map 页面" />，`iterator` 一栏写的是实现定义的迭代器，要求满足 `random_access_iterator`。接着在 libstdc++ 上试随机访问该有的几个操作：

<OnlineCompilerDemo
  title="迭代器随机访问并就地改值"
  source-path="code/examples/vol3/flat-containers/07_iter_arith.cpp"
  description="运行后看 it + 2 直接跳到键 3，it += 1 之后通过迭代器把值改成 B，末尾的遍历输出确认改动落到了容器里。"
  run-options="-std=c++23"
  allow-run
>

```cpp
#include <flat_map>
#include <print>
#include <string>

int main()
{
    std::flat_map<int, std::string> m{{1, "a"}, {2, "b"}, {3, "c"}};
    auto it = m.begin();
    std::println("*(it+2)=({},{})", (it + 2)->first, (it + 2)->second);
    it += 1;
    it->second = "B";
    for (auto&& [k, v] : m) {
        std::print("({},{}) ", k, v);
    }
    std::println("");
}
```

</OnlineCompilerDemo>

```terminal
$ ./iter_arith
*(it+2)=(3,c)
(1,a) (2,B) (3,c)
```

`it + 2`、`it += 1` 都能编过，`end() - begin()` 也能编过、结果是 3，通过迭代器改 `second` 也能落到容器里。键就不能碰了，`first` 的类型是 `const Key&`。您要是写 `m.begin()->first = 10;`，g++ 会报 `assignment of read-only location`，报错信息的尾巴上就是 `std::pair<const int&, int&>::first`。这跟 map 是一样的，键参与排序，改了顺序就乱了。

<StructureTrace kind="proxy" />

## 没有 extract(key)：节点句柄不存在

map 有一个很顺手的操作，`extract(key)` 把节点从树里摘下来，返回一个节点句柄，您可以在句柄上改 `mapped()`，再 `insert` 接回去，全程不拷贝值。flat_map 的 `extract` 是另一个东西，它不带参数，掏的是整个底层容器，下一节就会看到。带 key 的那个重载根本不存在，您写 `std::flat_map<int, int> m{{1, 1}}; auto nh = m.extract(1);`，g++ 报的是 `no matching function for call to ‘std::flat_map<int, int>::extract(int)’`。

cppreference 的 flat_map 页面在介绍部分列了它跟 AssociativeContainer 要求的三处不同 <RefLink :id="1" preview="cppreference, std::flat_map 页面" />，其中一处就是与节点相关的要求不适用。咱们拿同样的代码换成 `std::map<int, int>` 跑对照，`extract(1)` 之后 `size()` 是 0，`nh.key()` 和 `nh.mapped()` 都还是 1，把 `nh.mapped()` 改成 7 再 `insert(std::move(nh))` 接回去，`at(1)` 就是 7。

那在 flat_map 上想改某个键对应的值怎么办？前面讲随机访问迭代器的时候咱们用过 `it->second` 改值，`at(key)` 也能改，到讲 operator[] 的时候会用到。要是想改键，用成员函数的话只能 `erase` 旧键再 `insert` 新键，值的拷贝躲不掉。整容器地走也行，`extract()` 掏出两条数组、在数组上改键、再 `replace()` 接回去，下一节就讲 `extract()` 加 `replace()` 的用法。

## extract() 只能对右值调，replace() 接回去

不带参数的 `extract()` 也有一个跟直觉不一样的地方。笔者头一回是对着一个左值调的，写成 `std::flat_map<int, int> m; auto c = m.extract();`，g++ 报的是 `passing ‘std::flat_map<int, int>’ as ‘this’ argument discards qualifiers`。cppreference 的 extract 页面 <RefLink :id="2" preview="cppreference, std::flat_map::extract 页面" /> 给的签名是 `containers extract() &&`，只能对右值调，效果等价于 `return std::move(c)`，调用之后 `*this` 是空的。笔者的理解是这个 `&&` 是在提醒调用者，是您自己把容器里的东西整个搬走的。搬完以后原来的对象还在，但已经空了，所以必须写成 `std::move(m).extract()`，让您自己在代码里写明这件事。这一句是笔者自己的读法，页面上没有解释设计意图。

拿到底层容器之后，您可以像操作普通 vector 一样往两条数组里追加或者删元素，再用 `replace()` 装回去。replace 页面 <RefLink :id="3" preview="cppreference, std::flat_map::replace 页面" /> 写了三个条件，两个容器元素个数相等，键容器按比较函数排好序，键容器里没有相等的元素，不满足就是未定义行为。

<OnlineCompilerDemo
  title="extract 掏出底层容器，replace 装回去"
  source-path="code/examples/vol3/flat-containers/07_extract_replace.cpp"
  description="运行后看 extract 之后原容器空了而掏出的键数组还有 3 个元素，往两条数组末尾各追加一个元素再用 replace 装回，size 变成 4 且新键能查到。"
  run-options="-std=c++23"
  allow-run
>

```cpp
#include <flat_map>
#include <print>
#include <string>

int main()
{
    std::flat_map<int, std::string> m{{1, "a"}, {2, "b"}, {3, "c"}};
    auto c = std::move(m).extract();
    std::println("extract 后 m.size={} c.keys.size={}", m.size(), c.keys.size());
    c.keys.push_back(9);
    c.values.push_back("z");
    m.replace(std::move(c.keys), std::move(c.values));
    std::println("replace 后 size={} at(9)={}", m.size(), m.at(9));
}
```

</OnlineCompilerDemo>

```terminal
$ ./extract_replace
extract 后 m.size=0 c.keys.size=3
replace 后 size=4 at(9)=z
```

`c` 是一个 `containers` 结构体，有 `keys` 和 `values` 两个成员。咱们这里往末尾追加的是 9，比现有最大的键 3 大，所以追加之后数组仍然有序，`replace` 的三个条件都满足。

## operator[] 要求 mapped 类型可默认构造

operator[] 要求默认构造这一点 map 也一样，但搬代码时笔者还是在 flat_map 上重新编不过了一次，所以放在这里一起说。operator[] 的页面 <RefLink :id="4" preview="cppreference, std::flat_map::operator[] 页面" /> 写的是：键不存在时插入一个原位构造的 `value_type`，等价于 `return try_emplace(x).first->second;`。`try_emplace` 只带键、不带值的参数时，值就只能默认构造，所以 mapped 类型没有默认构造函数就编不过：

<OnlineCompilerDemo
  title="mapped 类型没有默认构造时下标访问编不过"
  source-path="code/examples/vol3/flat-containers/07_no_default.cpp"
  description="这段编不过，运行后看报错指向标准库头文件里 try_emplace 的调用，说找不到能用的重载，根源是下标访问要给不存在的键默认构造一个值。"
  run-options="-std=c++23"
  allow-run
>

```cpp
#include <flat_map>

struct NoDefault
{
    NoDefault(int) {}
};

int main()
{
    std::flat_map<int, NoDefault> m;
    m[1];
}
```

</OnlineCompilerDemo>

```terminal
$ g++ -std=c++23 -o no_default no_default.cpp
no_default.cpp: In function ‘int main()’:
/usr/include/c++/16/flat_map:1308:27: error: no matching function for call to ‘std::flat_map<int, NoDefault>::try_emplace(std::remove_reference<int&>::type)’
```

同样的 `NoDefault` 放进 `std::map<int, NoDefault>` 再 `m[1]`，在同一个编译器上也编不过。页面底下的 Notes 提了 `insert_or_assign` 不要求 mapped 类型可默认构造，咱们试三条不需要默认构造的路：

<OnlineCompilerDemo
  title="绕开默认构造的三条插入和访问路径"
  source-path="code/examples/vol3/flat-containers/07_no_default_ioa.cpp"
  description="运行后看 insert_or_assign 带值插入成功，at 能对已有键重新赋值，try_emplace 把第二个参数直接转给构造函数，三条路都没碰默认构造。"
  run-options="-std=c++23"
  allow-run
>

```cpp
#include <flat_map>
#include <print>

struct NoDefault
{
    int v;
    explicit NoDefault(int x) : v(x) {}
};

int main()
{
    std::flat_map<int, NoDefault> m;
    auto [it, ok] = m.insert_or_assign(1, NoDefault(7));
    std::println("ok={} v={}", ok, it->second.v);
    m.at(1) = NoDefault(8);
    m.try_emplace(2, NoDefault(9));
    std::println("at(1)={} at(2)={}", m.at(1).v, m.at(2).v);
}
```

</OnlineCompilerDemo>

```terminal
$ ./no_default_ioa
ok=true v=7
at(1)=8 at(2)=9
```

您看输出，`insert_or_assign` 是带着值来的，`try_emplace` 的第二个参数直接传给 `NoDefault` 的构造函数，`at()` 则只对已有的键做访问，三条路都没碰默认构造。

## flat_map<int, bool>：libstdc++ 上的一个意外

笔者本来以为 `flat_map<int, bool>` 会编不过。讲迭代器时提到的那个 `pair<const int&, bool&>` 要求 `values()` 数组的 `operator[]` 交回一个真正的 `bool&`，而默认的 `std::vector<bool>` 是特化版本，它的 `operator[]` 交回的是一个代理对象。结果只声明类型的那几行编过了，`std::flat_map<int, bool> m; (void)m;` 在 g++ 上一声不响。编过是因为 `flat_map` 的成员函数是模板，没用到就不会被实例化。真用起来就不一样了，笔者往里塞了两个元素再遍历：

<OnlineCompilerDemo
  title="flat_map 配 bool 当值类型，一用就报错"
  source-path="code/examples/vol3/flat-containers/07_bool_use.cpp"
  description="这段编不过，运行后看第一条报错落在标准库头文件里拼 pair 的那一行，vector 的 bool 特化交回的是代理对象，转不成 pair 需要的真引用。"
  run-options="-std=c++23"
  allow-run
>

```cpp
#include <flat_map>
#include <print>

int main()
{
    std::flat_map<int, bool> m{{1, true}, {2, false}};
    m[3] = true;
    for (auto&& [k, v] : m) {
        std::print("({},{}) ", k, v);
    }
    std::println("");
}
```

</OnlineCompilerDemo>

```terminal
$ g++ -std=c++23 -o bool_use bool_use.cpp
bool_use.cpp: In function ‘int main()’:
/usr/include/c++/16/flat_map:1106:67: error: could not convert ‘{..., std::vector<bool>::operator[](...)}’ from ‘<brace-enclosed initializer list>’ to ‘std::_Flat_map_impl<...>::_Iterator<false>::reference’ {aka ‘std::pair<const int&, bool&>’}
```

第一条报错在 flat_map 头文件第 1106 行，也就是遍历时迭代器的 `operator*` 里拼 `pair` 的那一行，原因跟前面 `auto& [k, v]` 绑不上的时候是同一个：`vector<bool>` 交回的代理对象转不成 `bool&`。这个程序一共报了三处，另外两处在 649 行和 650 行，落在构造函数里调 `ranges::sort` 和 `inplace_merge` 的地方。笔者只构造不遍历又试了一次，报的正好就是 649 和 650 两行，同样是 `vector<bool>` 交回的代理对象接不进 `pair`。这一段只是 libstdc++ 的实测，咱们不去推断标准怎么规定。您要是确实需要布尔值，`flat_map<int, char>` 是一条可以直接试的路，换底层容器的做法在[换掉底层容器](09-custom-underlying-container.md)那一篇展开。

::: warning
`flat_map<int, bool>` 在 libstdc++ 上声明能编过，一旦从初始化列表构造或者遍历就报错，报错落在标准库头文件里。您排查的时候看到 `/usr/include/c++/<版本>/flat_map` 里的 `could not convert`，或者构造函数里 `ranges::sort` 调不通的报错，可以查一下 mapped 类型是不是 `bool`。
:::

<ReferenceCard title="参考文献">
  <ReferenceItem
    :id="1"
    author="cppreference.com"
    title="std::flat_map"
    publisher="cppreference.com"
    chapter="成员类型表、与 AssociativeContainer 要求的差异、模板参数要求"
    url="https://en.cppreference.com/w/cpp/container/flat_map"
  />
  <ReferenceItem
    :id="2"
    author="cppreference.com"
    title="std::flat_map::extract"
    publisher="cppreference.com"
    chapter="extract() && 的签名与事后为空的说明"
    url="https://en.cppreference.com/w/cpp/container/flat_map/extract"
  />
  <ReferenceItem
    :id="3"
    author="cppreference.com"
    title="std::flat_map::replace"
    publisher="cppreference.com"
    chapter="三个前置条件"
    url="https://en.cppreference.com/w/cpp/container/flat_map/replace"
  />
  <ReferenceItem
    :id="4"
    author="cppreference.com"
    title="std::flat_map::operator[]"
    publisher="cppreference.com"
    chapter="等价于 try_emplace 的写法，以及对 insert_or_assign 的提示"
    url="https://en.cppreference.com/w/cpp/container/flat_map/operator_at"
  />
</ReferenceCard>
