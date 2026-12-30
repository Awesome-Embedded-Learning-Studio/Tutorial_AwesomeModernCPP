---
title: "对 const 对象调 std::move，走的是复制构造"
description: "std::move 不移动任何东西，它只是把表达式转成右值引用。对 const 对象调 std::move，推出来的是 const Widget&&，移动构造的参数是 Widget&&，const 进不去，重载决议只能选复制构造。move 写了，复制照走。-Wall -Wextra 两家编译器都不报，编译器拦不住。治法是别对 const 对象 move，真要移动源对象就不该是 const。"
chapter: 16
order: 10
difficulty: intermediate
platform: host
reading_time_minutes: 7
tags:
  - host
  - cpp-modern
  - intermediate
  - 移动语义
  - 优化
prerequisites:
  - "卷一·ch04: 指针基础"
related:
  - "返回值加了 std::move，反而多了一次移动：NRVO 被禁掉了"
cpp_standard: [11, 17]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 对 const 对象调 std::move，走的是复制构造

这一篇是 Ineffective C++ 的第十案，前一案讲的是返回值加了 `std::move` 反而把 NRVO 禁掉了，NRVO 是编译器的一步优化，返回值直接构造进调用方的变量，连移动都省掉了。这一案讲的是对 const 对象加 move 压根不生效。写过 `std::move` 的您可能以为它什么都能移动，而这一案里，move 写了，走的偏偏不是移动。

## 一段看起来很合理的 move

咱们接下来要看一段看起来很合理的代码，写它的人学过返回前 `std::move` 一下能省复制的说法，于是对什么都 move 了一下，连 const 的对象也没放过。源文件的开头本来还有 10 行注释和一个空行，跟正文的关系不大，咱们贴代码时就把它们省了。

```cpp
#include <cstdio>
#include <string>
#include <utility>

int ctor = 0, copy = 0, move = 0;

struct Widget {
    std::string tag;
    Widget() { ++ctor; }
    Widget(const Widget& o) : tag(o.tag) { ++copy; }
    Widget(Widget&& o) noexcept : tag(std::move(o.tag)) { ++move; }
};

int main() {
    Widget a;
    ctor = copy = move = 0;
    Widget b = std::move(a);
    std::printf("non-const: copy=%d move=%d\n", copy, move);

    const Widget c;
    ctor = copy = move = 0;
    Widget d = std::move(c);
    std::printf("const:     copy=%d move=%d\n", copy, move);
    return 0;
}
```

配套的代码在 `code/volumn_codes/ineffective-cpp/10-move-on-const-copies/`，里面的 `ineffective.cpp` 就是咱们刚看过的源文件，`fixed.cpp` 是改好的版本，`CMakeLists.txt` 负责的是把它们编起来。咱们拿 g++ 或者 clang++ 把源文件编译出来，运行起来的输出就是这两行：

```text
non-const: copy=0 move=1
const:     copy=1 move=0
```

可这两行输出有意思了：move 非 const 的对象，走的是移动构造。换成 const 的对象，走的偏偏是复制构造，move 的写法一模一样，接的对象一变，走的构造函数就换了。咱们在 g++ 16.2.1 和 clang++ 23.1.7 上，不开优化和开满优化各跑了一遍，四个配置的输出一样，返回的退出码也都是 0。您要是指望编译器提醒一声，那就想多了，`-Wall -Wextra` 加上了，两家的编译器也一个都没报。

## std::move 推出来的是 const Widget&&

咱们把标准里 `std::move` 的声明读一遍，它写的是 `template<class T> constexpr remove_reference_t<T>&& move(T&& t) noexcept;`，Returns 一栏写的是 `static_cast<remove_reference_t<T>&&>(t)`。所以 move 不过是个模板函数，您调用它的时候 T 推成什么，返回的就是去掉引用的那个 T 的右值引用。右值引用就是 `T&&` 的写法，接的是临时对象或者被 move 过的东西。您对 `Widget a` 调用，T 就推成了 `Widget&`，`remove_reference_t` 把它的引用去掉，得到的是 `Widget`，返回的也就是 `Widget&&`。可您对 `const Widget c` 调用，T 推成了 `const Widget&`，去掉引用之后得到的是 `const Widget`，const 还好好地留在类型里，所以返回的其实是 `const Widget&&`。咱们拿 static_assert 验证返回类型。`decltype` 取的是表达式的类型，`std::is_same_v` 比的是两个类型一不一样，`static_assert` 是编译期就检查的断言，条件不成立的话编译就过不去。用的就是下面的断言：

```cpp
static_assert(std::is_same_v<decltype(std::move(a)), Widget&&>);
static_assert(std::is_same_v<decltype(std::move(c)), const Widget&&>);
```

那重载决议会怎么选？重载决议说的就是编译器怎么挑函数，看的是实参的类型能绑到哪个参数上。`Widget d = std::move(c)` 要初始化 d 的时候，摆在编译器面前的候选就是 `Widget(const Widget&)` 和 `Widget(Widget&&)` 这一对构造函数。实参的类型是 `const Widget&&`，它当然绑得上 `const Widget&`，右值本来就能绑 const 的左值引用（左值就是有名字、能取地址的对象），可它绑不上非 const 的 `Widget&&`，因为 const 就这么丢了。所以编译器选的是复制构造，您明明写了 move，编译器也只照着类型的规则办事。

咱们做个变体，`Widget(Widget&&)` 就不写了，Widget 里另加了一个 `Widget(const Widget&&)` 构造函数，复制构造还是留着的。变体是咱们在 /tmp 下写的，没进配套的目录里，要紧的几行贴在这里，`const_rref` 是咱们给 `const&&` 构造加的计数器，数的是它被调了几次。然后咱们对 `a` 和 `c` 调 move，重载决议都选了那个 `const&&` 构造，没走的是复制构造。可它内部 tag 成员走的还是复制，动不了。咱们跑出来的是下面两行：

```cpp
int ctor = 0, copy = 0, const_rref = 0;

struct Widget {
    std::string tag;
    Widget() { ++ctor; }
    Widget(const Widget& o) : tag(o.tag) { ++copy; }
    // 移动形态的构造只留了这一个，参数写成了 const Widget&&
    Widget(const Widget&& o) : tag(o.tag) { ++const_rref; }
};

int main() {
    Widget a;
    ctor = copy = const_rref = 0;
    Widget b = std::move(a);
    std::printf("non-const std::move(a): copy=%d const_rref=%d\n", copy, const_rref);

    const Widget c;
    ctor = copy = const_rref = 0;
    Widget d = std::move(c);
    std::printf("const     std::move(c): copy=%d const_rref=%d\n", copy, const_rref);
    return 0;
}
```

```text
non-const std::move(a): copy=0 const_rref=1
const     std::move(c): copy=0 const_rref=1
```

## 把 move 删掉，或者把 const 去掉

改法其实不复杂，咱们把对 const 对象的 move 从源代码里删掉，让 const 对象走干净的复制，源对象的声明一个字都不动。

```cpp
int main() {
    Widget a;
    ctor = copy = move = 0;
    Widget b = std::move(a);
    std::printf("non-const: copy=%d move=%d\n", copy, move);

    const Widget c;
    ctor = copy = move = 0;
    Widget d = c;                                       // 不 move，直接复制，意图清楚
    std::printf("const:     copy=%d move=%d\n", copy, move);
    return 0;
}
```

您把改好的代码跟第一节对照一下，改的只有 `Widget d = c;` 一处，两行的计数完全一致，变的只是意图。非 const 的 a 加 move，咱们是真想让 b 接走 a 手里的 string。const 的 c 走的就是复制，没有任何假装移动的动作。

对象是 const 的，咱们就承诺了它不会被改，那就别想再移动它了。真到了需要移动的时候，源对象就不该是 const 的。所以您看见从 const 对象推出来的 std::move，倒是有两种改法，要么把 move 删了，剩下的复制就发生得明明白白，要么把源对象的 const 去掉，这个 move 才真的动得了。

## 原来的写法什么时候还能用

咱们在上一案里见过 move 帮倒忙的场面，那什么时候该加？非 const 的、不是局部变量的左值，move 就该加上了。比如一个要交出所有权的成员，咱们把它 move 出去，意图就写清楚了。

## 参考

- [std::move - cppreference.com](https://en.cppreference.com/w/cpp/utility/move) 讲的是 std::move 本身，咱们判断转换语义的依据就在这里。
- [C++ 标准草案 forward 条款](https://eel.is/c++draft/forward) 是标准里的原文，std::move 和 std::forward 的行为，您就可以在这里对着查。
- [Value categories - cppreference.com](https://en.cppreference.com/w/cpp/language/value_category) 讲的是左值、右值这些值类别怎么划分，咱们判断该不该加 move，依据就出自这里的分类。
