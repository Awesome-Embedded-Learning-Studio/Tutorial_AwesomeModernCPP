---
title: "What flat_map Does Differently from map: Two Arrays, Proxy References, and No Node Handles"
description: "Carrying your std::map habits over to flat_map, several convenient lines fail to compile: keys and values are stored in two arrays (on libstdc++, keys()/values() only give read-only views), dereferencing an iterator returns a temporary pair<const K&, V&> so auto& [k, v] doesn't compile, iterators can't change keys, there is no extract(key) node handle, extract() can only be called on an rvalue and replace() puts things back, and operator[] requires the mapped type to be default-constructible. The standard's wording is checked against cppreference's flat_map page."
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
  - "Deep Dive into map and set: Red-Black Trees, Heterogeneous Lookup, and Node Handles"
  - "How to use flat containers: flat_map, flat_set, and the multi versions"
related:
  - "New Standard Containers: flat_map, inplace_vector, and mdspan"
cpp_standard: [23]
contributors:
  - github: Charliechen114514
    roles: [author, maintain]
    note:
      zh: "文章撰写与长期维护"
      en: "Article writing and ongoing maintenance"
translation:
  source: documents/vol3-standard-library/containers/flat-containers/07-flat-map-vs-map-differences.md
  source_hash: 94415021719b687df52646c2c3fbbe279f15880cdc0cb3c7a8f9867f74a93ed4
  translated_at: '2026-12-29T06:41:33+00:00'
  engine: anthropic
  token_count: 5222
---

# What flat_map Does Differently from map: Two Arrays, Proxy References, and No Node Handles

## Carrying code over from map: which lines won't compile

[The previous article](06-why-keys-values-split.md) explained why keys and values are split into two arrays, and the [usage article](05-four-flat-containers-usage.md) before that walked through all four flat containers, with `insert`, `find`, `erase`, and `operator[]` all present. It looks as if we could just change the type name in our `std::map` code and leave the rest alone. Let's try the familiar idioms from [Deep Dive into map and set](../06-map-set-deep-dive.md) unchanged. All of these fail to compile: changing values through `values()`, `auto& [k, v]`, changing `first`, `extract(key)`, calling `extract()` on an lvalue, and using `operator[]` with a type that isn't default-constructible. The `flat_map<int, bool>` in the last section also errors out the moment you use it. Of these, changing `first` and the `operator[]` issue fail to compile with map too. We're revisiting them because they come up alongside the other issues when you port code.

Then there's `auto [k, v]`. It compiles, but the result wasn't what I expected. All these differences come down to the same fact: flat_map has no nodes. Keys and values live in two sorted arrays, so the container has no pair object holding a key and its value together. We compiled all these examples with libstdc++. You'll see most of the errors in the output below. In a few cases we quote just one line of the diagnostic in the text. We'll compare the results with cppreference to see what the standard specifies.

The diagnostics are long, so we keep only the first `error` line below and use `...` to mark omissions in the middle.

## Keys and Values Are Two Arrays: keys() and values()

The cppreference page for flat_map <RefLink :id="1" preview="cppreference, std::flat_map" /> explains the layout right at the start. It wraps two underlying containers. The key container is sorted, the values line up with the keys by index, and the two containers always have the same number of elements. This layout gives flat_map two member functions that map doesn't have: `keys()` and `values()` give us direct access to the two arrays.

<OnlineCompilerDemo
  title="keys and values hand you the two arrays"
  source-path="code/examples/vol3/flat-containers/07_keys_values.cpp"
  description="Running it prints the contents of the key array and the value array. You can see the keys are sorted and the values line up with them by index; the two members hand you the two underlying containers directly."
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

We can treat the arrays returned by `keys()` and `values()` as read-only views. If you want to change values in bulk through `values()`, I tried `for (auto& v : m.values()) v *= 10;` with `flat_map<int, int>` and it failed to compile on libstdc++, reporting `assignment of read-only reference 'v'`. The reason is that in this implementation both `keys()` and `values()` only have overloads returning `const&`; look in `/usr/include/c++/16/flat_map` and both functions are marked `const noexcept`. To change values, we'll use the random-access iterator when we get to it later; `at()` works too, and we'll use it when we reach operator[].

## Iterators Return a Temporary pair, So auto& [k, v] Can't Bind

This is the easiest one to hit when moving code. An element of `std::map` is itself an object of type `pair<const Key, T>`, and `auto& [k, v]` binds a reference to that pair inside the node. flat_map has no such object: the key sits at position i and the value sits at position i, so when you dereference an iterator it can only assemble a `pair<const Key&, T&>` on the spot for you. cppreference's member types table is explicit: `reference` is `std::pair<const key_type&, mapped_type&>` and `value_type` is `std::pair<key_type, mapped_type>`, and the two are different types.

<OnlineCompilerDemo
  title="auto reference binding via structured binding fails to compile"
  source-path="code/examples/vol3/flat-containers/07_proxy.cpp"
  description="This one doesn't compile. Run it and look at line 7 of the error, which says a non-const lvalue reference can't bind to an rvalue, and that rvalue is the temporary pair assembled on the spot when dereferencing."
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

The rvalue in the error is exactly that temporary pair assembled on the spot; a non-const lvalue reference can't bind to an rvalue, which is a restriction in the language itself. I ran through `auto&& [k, v]`, `auto [k, v]`, and `const auto& [k, v]`, and all three compile, each printing `(1,a) (2,b)`.

`auto&&` makes `k` and `v` refer directly to the elements in the container, so changing `v` lands in the container. When I wrote `auto [k, v]` I got it wrong at first, assuming that by-value meant a copy of the key and value. In testing, after changing `v`, `at()` changed with it. The reason is that what's copied by value is that temporary pair, and it holds only two references, so the names `k` and `v` still bind to the elements inside the container. `const auto&` is read-only. So when moving code from map, I suggest changing every `auto& [k, v]` to `auto&& [k, v]`, whose semantics are closest to the original; if you really want a copy of the value, write a separate `std::string copy = v;`.

## Iterators Are Random Access: You Can Change Values, Not Keys

In cppreference's member types table <RefLink :id="1" preview="cppreference, std::flat_map" />, the `iterator` row specifies an implementation-defined iterator that must satisfy `random_access_iterator`. Let's try a few of the operations we'd expect from a random-access iterator with libstdc++:

<OnlineCompilerDemo
  title="Random-access iterators and in-place value changes"
  source-path="code/examples/vol3/flat-containers/07_iter_arith.cpp"
  description="Running it shows it + 2 jumping straight to key 3, then after it += 1 the value is changed to B through the iterator; the loop at the end confirms the change landed in the container."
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

`it + 2`, `it += 1`, and `end() - begin()` all compile, the last giving 3, and changing `second` through the iterator lands in the container. The key can't be touched: the type of `first` is `const Key&`. If you write `m.begin()->first = 10;`, g++ reports `assignment of read-only location`, and the tail of the error message is `std::pair<const int&, int&>::first`. This is the same as map: keys participate in ordering, so changing one breaks the order.

<StructureTrace kind="proxy" />

## No extract(key): Node Handles Don't Exist

map has a very convenient operation: `extract(key)` detaches the node from the tree and returns a node handle; you can change `mapped()` on the handle and `insert` it back, all without copying the value. flat_map's `extract` is a different thing: it takes no argument and empties out the whole underlying container, as you'll see in the next section. The key-taking overload doesn't exist at all. Write `std::flat_map<int, int> m{{1, 1}}; auto nh = m.extract(1);` and g++ reports `no matching function for call to ‘std::flat_map<int, int>::extract(int)’`.

The introduction to cppreference's flat_map page lists three ways it differs from the AssociativeContainer requirements <RefLink :id="1" preview="cppreference, std::flat_map" />. One is that node-related requirements don't apply. For comparison, let's run the same code with `std::map<int, int>`. After `extract(1)`, `size()` is 0, and `nh.key()` and `nh.mapped()` are both still 1. If we change `nh.mapped()` to 7 and put the node back with `insert(std::move(nh))`, `at(1)` gives us 7.

So on flat_map, how do you change the value for a key? Earlier, when we covered random-access iterators, we changed values with `it->second`; `at(key)` works too, and we'll use it when we reach operator[]. To change a key with member functions you can only `erase` the old key and `insert` the new one, and the copy of the value can't be avoided. Working at container level is also possible: `extract()` hands out the two arrays, you change keys in the arrays, and `replace()` puts them back. The next section covers using `extract()` plus `replace()`.

## extract() Is Only for Rvalues; replace() Puts Things Back

The no-argument `extract()` has another point that runs against intuition. The first time I called it on an lvalue, writing `std::flat_map<int, int> m; auto c = m.extract();`, g++ reported `passing ‘std::flat_map<int, int>’ as ‘this’ argument discards qualifiers`. The cppreference page for extract <RefLink :id="2" preview="cppreference, std::flat_map::extract" /> gives the signature `containers extract() &&`, callable only on an rvalue, equivalent to `return std::move(c)`, and after the call `*this` is empty. My reading is that the `&&` reminds the caller that you yourself are moving everything out of the container. After that the original object still exists but is empty, so you have to write `std::move(m).extract()`, making you say so in the code. That reading is mine; the page doesn't explain the design intent.

Once you have the underlying containers, you can append to or delete from the two arrays like an ordinary vector and put them back with `replace()`. The replace page <RefLink :id="3" preview="cppreference, std::flat_map::replace" /> lists three conditions: the two containers have the same number of elements, the key container is sorted by the comparison function, and the key container has no equal elements. Violating any of these conditions results in undefined behavior.

<OnlineCompilerDemo
  title="extract hands out the underlying containers, replace puts them back"
  source-path="code/examples/vol3/flat-containers/07_extract_replace.cpp"
  description="Running it shows the original container empty after extract while the extracted key array still has 3 elements; append one element to each array and replace puts them back, size becomes 4 and the new key can be found."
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

`c` is a `containers` struct with two members, `keys` and `values`. We appended 9, which is greater than the previous largest key, 3. The key array is still sorted, so all three conditions for `replace` hold.

## operator[] Requires a Default-Constructible Mapped Type

map requires default construction for operator[] too, but I still hit a compile failure on flat_map when moving code, so it's discussed here as well. According to the operator[] page <RefLink :id="4" preview="cppreference, std::flat_map::operator[]" />, a missing key causes insertion of a `value_type` constructed in place. This is equivalent to `return try_emplace(x).first->second;`. When `try_emplace` is called with just the key and no value, the value can only be default-constructed, so it doesn't compile if the mapped type has no default constructor:

<OnlineCompilerDemo
  title="Subscript access fails to compile when the mapped type has no default constructor"
  source-path="code/examples/vol3/flat-containers/07_no_default.cpp"
  description="This one doesn't compile. Run it and look at the error pointing at the try_emplace call in the standard library header, saying no matching overload was found, rooted in subscript access needing to default-construct a value for a missing key."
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

With the same compiler, `m[1]` also fails to compile if we use the same `NoDefault` in `std::map<int, NoDefault>`. The Notes section at the bottom of the page points out that `insert_or_assign` doesn't require a default-constructible mapped type. Let's try three approaches that avoid default construction:

<OnlineCompilerDemo
  title="Three insertion and access paths that avoid default construction"
  source-path="code/examples/vol3/flat-containers/07_no_default_ioa.cpp"
  description="Running it shows insert_or_assign succeeding with a value, at able to assign to an existing key, and try_emplace forwarding its second argument straight to the constructor; none of the three routes touches default construction."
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

Look at the output. We supply a value to `insert_or_assign`, `try_emplace` passes its second argument directly to the constructor of `NoDefault`, and `at()` only accesses existing keys. None of the three requires default construction.

## flat_map<int, bool>: A Surprise on libstdc++

I originally thought `flat_map<int, bool>` wouldn't compile. The `pair<const int&, bool&>` mentioned in the iterator section requires the `values()` array's `operator[]` to return a real `bool&`, but the default `std::vector<bool>` is a specialization whose `operator[]` returns a proxy object. As it turned out, the lines that only declare the type compiled: `std::flat_map<int, bool> m; (void)m;` produced no diagnostics from g++. It compiles because the member functions of `flat_map` are templates, and unused functions aren't instantiated. Actually using it is different: I put two elements in and iterated:

<OnlineCompilerDemo
  title="flat_map with bool as the value type errors as soon as you use it"
  source-path="code/examples/vol3/flat-containers/07_bool_use.cpp"
  description="This one doesn't compile. Run it and look at the first error landing on the line in the standard library header that assembles the pair; vector's bool specialization returns a proxy object that can't become the real reference the pair needs."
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

The first error is at line 1106 of the flat_map header, the line in the iterator's `operator*` that assembles the `pair` during iteration. Its cause is the same as when `auto& [k, v]` failed to bind: the proxy object returned by `vector<bool>` can't convert to `bool&`. The program reports three errors in total; the other two are at lines 649 and 650, in the constructor where it calls `ranges::sort` and `inplace_merge`. I also tried constructing without iterating, and the errors landed exactly on lines 649 and 650, again `vector<bool>` returning a proxy object that won't fit into a `pair`. This part is only what I observed on libstdc++; we aren't inferring what the standard says. If you really need a boolean, `flat_map<int, char>` is a route you can try directly, and swapping the underlying container is covered in [Swapping the Underlying Container](09-custom-underlying-container.md).

::: warning
`flat_map<int, bool>` compiles on libstdc++ as a declaration, but errors out as soon as you construct it from an initializer list or iterate it, with the error in the standard library header. If you see `could not convert` in `/usr/include/c++/<version>/flat_map` while debugging, or an error about `ranges::sort` not being callable in the constructor, check whether the mapped type is `bool`.
:::

<ReferenceCard title="References">
  <ReferenceItem
    :id="1"
    author="cppreference.com"
    title="std::flat_map"
    publisher="cppreference.com"
    chapter="Member types table, differences from the AssociativeContainer requirements, and template parameter requirements"
    url="https://en.cppreference.com/w/cpp/container/flat_map"
  />
  <ReferenceItem
    :id="2"
    author="cppreference.com"
    title="std::flat_map::extract"
    publisher="cppreference.com"
    chapter="Signature of extract() && and the postcondition that the container is empty"
    url="https://en.cppreference.com/w/cpp/container/flat_map/extract"
  />
  <ReferenceItem
    :id="3"
    author="cppreference.com"
    title="std::flat_map::replace"
    publisher="cppreference.com"
    chapter="The three preconditions"
    url="https://en.cppreference.com/w/cpp/container/flat_map/replace"
  />
  <ReferenceItem
    :id="4"
    author="cppreference.com"
    title="std::flat_map::operator[]"
    publisher="cppreference.com"
    chapter="Equivalence to try_emplace and the note on insert_or_assign"
    url="https://en.cppreference.com/w/cpp/container/flat_map/operator_at"
  />
</ReferenceCard>
