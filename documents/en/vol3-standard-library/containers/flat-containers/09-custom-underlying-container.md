---
title: "Replacing the Underlying Containers of a flat Container: KeyContainer and MappedContainer"
description: "flat_map and flat_set are container adaptors, and the two containers that store keys and values underneath are template parameters. This article measures what happens when the underlying containers are replaced with std::deque, std::string, and std::array, checks each against the requirements listed on cppreference, and points toward fixed-capacity containers for embedded use."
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
  - "Deep Dive into map and set: Red-Black Trees, Heterogeneous Lookup, and Node Handles"
  - "What flat_map Does Differently from map: Two Arrays, Proxy References, and No Node Handles"
reading_time_minutes: 10
related:
  - "New Standard Containers: flat_map, inplace_vector, and mdspan"
  - "What flat_map Does Differently from map: Two Arrays, Proxy References, and No Node Handles"
cpp_standard: [23]
contributors:
  - github: Charliechen114514
    roles: [author, maintain]
    note:
      zh: "文章撰写与长期维护"
      en: "Article writing and ongoing maintenance"
translation:
  source: documents/vol3-standard-library/containers/flat-containers/09-custom-underlying-container.md
  source_hash: 2cbd84ea79bc79722c8577096aca73b2135e4b8728ff12076f3a2ebecf768e30
  translated_at: '2026-12-29T06:41:33+00:00'
  engine: anthropic
  token_count: 5285
---

# Replacing the Underlying Containers of a flat Container: KeyContainer and MappedContainer

[The previous article](08-why-container-adaptor.md) explained why `flat_map` is an adaptor. Earlier, in [How flat_map differs from map](07-flat-map-vs-map-differences.md), we saw that the keys and values of `flat_map` live in two separate `std::vector`s, and `keys()` and `values()` hand them out. Neither container has to be a `vector`. The declaration on cppreference <RefLink :id="1" preview="cppreference, std::flat_map" /> has five template parameters:

```cpp
template<
    class Key,
    class T,
    class Compare = std::less<Key>,
    class KeyContainer = std::vector<Key>,
    class MappedContainer = std::vector<T>
> class flat_map;
```

`KeyContainer` stores keys, `MappedContainer` stores values, and `flat_set` has only a `KeyContainer`. The standard calls `flat_map` and `flat_set` container adaptors, the same category as `std::stack` and `std::queue`: they do not store data themselves; they maintain the invariant of being sorted on top of an existing sequence container — that is, no matter how you insert or erase, the keys are always sorted. In this article I'll swap out the `KeyContainer` and `MappedContainer` parameters and see which containers work and which operations survive.

## What the underlying container must satisfy

The cppreference page for `std::flat_map` <RefLink :id="1" preview="cppreference, std::flat_map" /> lists four requirements for `KeyContainer` and `MappedContainer`. The `std::flat_set` page <RefLink :id="2" preview="cppreference, std::flat_set" /> lists the same requirements for `KeyContainer`. Here they are:

- The type must be a sequence container (SequenceContainer).
- Its iterator must satisfy `LegacyRandomAccessIterator`, or meet the requirements of the `random_access_iterator` concept.
- For `flat_map` there is one more: the `size()` and `max_size()` of both underlying containers must not throw.
- `Key` must be the same type as `KeyContainer::value_type`, and `T` must be the same type as `MappedContainer::value_type`; otherwise the program is ill-formed.

The page also states that among the standard containers, `std::vector` and `std::deque` satisfy these requirements. If you want to know why random access is the sticking point, think about how `flat_map` looks things up: binary search jumps to the midpoint of the range at each step, and `keys().begin() + n` is only supported by random-access iterators. A linked list cannot jump to the midpoint, so it does not get in.

Below, let's swap in a few containers one at a time, checking each against the four requirements above as we go.

## Swapping in std::deque

`std::deque` is the simplest case. Let's replace both underlying containers by filling in the fourth and fifth template parameters:

<OnlineCompilerDemo
  title="flat_map with deque as the underlying container"
  source-path="code/examples/vol3/flat-containers/09_b_deque_keys.cpp"
  description="Three checks after running: the underlying container type really became deque, keys() returns a const reference, and inserting a thousand elements still leaves lookup and access working."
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

Notice the two extra lines of output. The second line tells us that `M::key_container_type` is the `std::deque<int>` we supplied. The standard specifies this member type alias, so using it to deduce types in generic code is safer than counting template parameters yourself. The third line gives the return type of `keys()`: `const std::deque<int>&`. Note the `const`. The cppreference page for `keys()` <RefLink :id="3" preview="cppreference, std::flat_map::keys" /> makes this explicit: there's only one overload, the `const` one, and it returns a const reference to the underlying key container. That gives you read-only access. Trying to `push_back` an out-of-order key through that reference won't compile. That's how the adaptor keeps the keys sorted.

## The two underlying containers can have different types

The fourth requirement only says that `value_type` must match the element type — `Key` with `KeyContainer::value_type`, `T` with `MappedContainer::value_type`. It does not say the two underlying containers must be the same type. Let's keep the keys in a `vector` and put the values in a `deque`:

<OnlineCompilerDemo
  title="Keys and values in two different underlying containers"
  source-path="code/examples/vol3/flat-containers/09_a_diff.cpp"
  description="After running, the output shows a flat_map with keys in a vector and values in a deque inserting and accessing normally, which means the two underlying containers do not have to be the same type."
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

Choosing the types separately is useful in real projects. Keys are usually small, trivially copyable types, and keeping them in a contiguous `vector` is friendliest to binary search. Values may be large strings or objects with heap memory; if you care more about the cost of insertion and deletion at either end, or do not want a large contiguous block moved around repeatedly, the standard allows you to use a `deque` for the value container. As for whether performance goes up or down after the swap, I did not measure it in this article and won't judge on your behalf.

<StructureTrace kind="mixed" />

## std::string as the underlying container: how value_type limits the choice

`std::string` is also a sequence container with random-access iterators, so it can serve as `KeyContainer`. But the fourth requirement blocks it right here: `std::string`'s `value_type` is `char`, so this only works when `Key` is `char` as well. Let's try both spellings.

Here is the one that compiles, with `char` keys:

<OnlineCompilerDemo
  title="string as the key container with char keys"
  source-path="code/examples/vol3/flat-containers/09_c_string_char.cpp"
  description="After running, the key traversal order matches the string printed directly from keys(), and one character is gone after erase. string's element type is char, so this only works when the key is char."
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

`keys()` prints `ac` directly, one character per key; `std::string` itself is the carrier binary search runs on. I was quite happy the first time I saw this run; after all, a sorted set of characters and a `std::string` are almost the same thing.

Now the one that does not compile, with `std::string` keys:

<OnlineCompilerDemo
  title="With string keys, the string container is stopped by an assertion"
  source-path="code/examples/vol3/flat-containers/09_c_string_key.cpp"
  description="This does not compile; after running, you'll see static assertion failed in the standard library header, saying the key type string does not match the container's element type char."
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

libstdc++ puts a `static_assert` inside the class template, so the ill-formed case cppreference talks about reaches the compiler as the `static assertion failed` line above, and the message tells you directly that `string` and `char` do not match. The same assertion applies to `MappedContainer`. In a separate file, `c_mapped_string.cpp`, declare `std::flat_map<std::string, int, std::less<std::string>, std::vector<std::string>, std::string> m;` and leave only `m.emplace(std::string("a"), 1);` in `main`:

```terminal
$ g++ -std=c++23 -o c_mapped_string c_mapped_string.cpp
/usr/include/c++/16/flat_map:75:21: error: static assertion failed
  • ‘int’ is not the same as ‘char’
```

So the `std::string` option works only when the key or value itself is `char`; for elements of type `int` or `std::string`, the compiler will stop you.

## Why std::list does not work

A counterexample makes it clearer by comparison. `std::list` is a sequence container, but its iterators are bidirectional, not random-access. Let's put it into `flat_set`:

<OnlineCompilerDemo
  title="Swapping in list as the underlying container: insertion will not compile"
  source-path="code/examples/vol3/flat-containers/09_a_list.cpp"
  description="This does not compile; after running, you'll see the errors all land in standard library headers, saying list's iterators have no subscripting or subtraction, and your call site s.insert(1) is flagged too."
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

The first line of the block shows the compile command. After the ellipsis there are more errors of the same kind, running through line 479. Look at where the errors appear: inside the standard library header `<flat_set>`, from line 446 down, and GCC also flags your call site `s.insert(1);`. The adaptor needs subscripting and iterator subtraction internally, and `list`'s iterators have neither, so compilation fails. At the standard level this is a failure to meet the random-access iterator requirement; at the compiler level it shows up as `operator[]` and `operator-` not being found. If you write your own underlying container later, you can check errors coming from deep inside a standard library header against the four requirements listed above.

## Swapping in fixed-capacity std::array: can look up, cannot modify

On embedded systems, the underlying container everyone wants is surely one with a compile-time fixed capacity that never touches the heap. The standard library has `std::array<T, N>`, which has random-access iterators, is a sequence container, and whose `size()` and `max_size()` are `constexpr` and do not throw. Let's try construction and lookup only:

<OnlineCompilerDemo
  title="A lookup-only flat_set with array as the underlying container"
  source-path="code/examples/vol3/flat-containers/09_c_array_ro.cpp"
  description="After running, construction with the sorted_unique tag succeeds, size and max_size are both 4, and lookup, lower_bound, and traversal summing all work."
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

The `sorted_unique` tag means the caller guarantees the data is already sorted and free of duplicates, so the container need not sort it again; we covered that in [the usage article](05-four-flat-containers-usage.md). The `flat_set` constructed with it supports lookup, `lower_bound`, and traversal without trouble, and `max_size()` honestly reports 4 following the underlying container.

But `std::array` has no `insert` and no `erase`. Add a line `s.insert(5);` at the end of the lookup-only example above, save it as `c_array_insert.cpp`, and compile; the libstdc++ error is:

```terminal
$ g++ -std=c++23 -o c_array_insert c_array_insert.cpp
/usr/include/c++/16/flat_set:483:26: error: ‘using std::_Flat_set_impl<int, std::less<int>, std::array<int, 4>, false>::container_type = struct std::array<int, 4>’ {aka ‘struct std::array<int, 4>’} has no member named ‘insert’
```

The same goes for `s.erase(1)`. Let's save a copy as `c_array_erase.cpp`, replace the last line with `s.erase(1);`, and compile again:

```terminal
$ g++ -std=c++23 -o c_array_erase c_array_erase.cpp
/usr/include/c++/16/flat_set:673:24: error: ‘using std::_Flat_set_impl<int, std::less<int>, std::array<int, 4>, false>::container_type = struct std::array<int, 4>’ {aka ‘struct std::array<int, 4>’} has no member named ‘erase’
```

So in this implementation, a `flat_set` with `std::array` as its underlying container is a sorted lookup table. You fill it when constructing it, and after that it is read-only.

::: warning
The following is only a direction; I have not verified it on a development board, nor have I written an example depending on a third-party library.

If you really want a flat container on an embedded target that can insert and erase, has a capacity limit, and does not touch the heap, the underlying container must provide `insert` and `erase` itself and have random-access iterators. `std::array` has no `insert` or `erase`, so it fails the first condition. C++26's `std::inplace_vector` is designed in that direction in its interface, but I have not compile-verified its combination with `flat_set` in this article and cannot say it definitely works. If you have a fixed-capacity vector at hand — one you wrote yourself or a `static_vector`-style third-party one — go through the four requirements above item by item and use the two failing examples `a_list.cpp` and `c_array_insert.cpp` from this article as reference; you'll know whether it can be plugged in.
:::

The cppreference page for `flat_set` <RefLink :id="2" preview="cppreference, std::flat_set" /> lists memory consumption among its advantages. For small objects, flat containers use less memory than other adaptors. For large objects, the savings depend on whether `KeyContainer::shrink_to_fit()` is available. That's a comparison, not a promise that capacity shrinks automatically after erasure. Let's try a `flat_map` with the default `vector` storage on libstdc++:

<OnlineCompilerDemo
  title="The underlying container's capacity does not shrink after erase"
  source-path="code/examples/vol3/flat-containers/09_d_shrink.cpp"
  description="After running, compare the output before and after erase: one element is gone, the key container's capacity is still the same number, and you have to shrink it yourself to return the memory."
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

Even though `vector` has `shrink_to_fit()`, the libstdc++ adaptor didn't call it for us after `erase`. Capacity stayed at 1024. If you want to reclaim memory after erasing elements, you'll need to do it yourself. You can't rely on the adaptor to do it automatically.

## The examples in this article

The examples fall into two groups. Five run: `b_deque_keys.cpp`, `a_diff.cpp`, `c_string_char.cpp`, `c_array_ro.cpp`, `d_shrink.cpp`. Five fail to compile: `c_string_key.cpp`, `c_mapped_string.cpp`, `a_list.cpp`, `c_array_insert.cpp`, `c_array_erase.cpp`; of these, `c_mapped_string.cpp`, `c_array_insert.cpp`, and `c_array_erase.cpp` are not shown as separate code blocks, and the change is described in the text. Changing the underlying container can lead to three kinds of errors: `static assertion failed`, `no match for ‘operator[]'`, and `has no member named 'insert'`. If you run into them later when swapping your own, you'll know which requirement was not met.

<ReferenceCard title="References">
  <ReferenceItem
    :id="1"
    author="cppreference.com"
    title="std::flat_map"
    publisher="cppreference.com"
    chapter="Template parameter requirements and the key_container_type and mapped_container_type member types"
    url="https://en.cppreference.com/w/cpp/container/flat_map"
  />
  <ReferenceItem
    :id="2"
    author="cppreference.com"
    title="std::flat_set"
    publisher="cppreference.com"
    chapter="KeyContainer requirements and the lists of advantages and disadvantages"
    url="https://en.cppreference.com/w/cpp/container/flat_set"
  />
  <ReferenceItem
    :id="3"
    author="cppreference.com"
    title="std::flat_map::keys"
    publisher="cppreference.com"
    chapter="The only overload of keys() is const"
    url="https://en.cppreference.com/w/cpp/container/flat_map/keys"
  />
</ReferenceCard>
