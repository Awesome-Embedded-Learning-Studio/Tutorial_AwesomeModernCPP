---
chapter: 13
cpp_standard:
- 26
description: C++26 的 P1061 让结构化绑定能收进一个参数包，P2662 让包能按编译期下标取值。从 main 里的报错讲到为什么要进模板，再看 dot_product 和 apply 怎么因此变短。GCC 16.2.1 与 Clang 23.1.5 实跑，编译期检查与运行结果分开记
difficulty: intermediate
order: 10
platform: host
prerequisites:
- 结构化绑定：一行解包多个值
- TMP 核心技巧：concepts 之前的世界
reading_time_minutes: 12
related:
- 结构化绑定：一行解包多个值
- 静态反射基础：反射运算符与 splice 重组
tags:
- host
- cpp-modern
- intermediate
- 编译期计算
- 模板元编程
title: 结构化绑定包与参数包索引：拿走第一个字段，剩下的怎么取
---
# 结构化绑定包与参数包索引：拿走第一个字段，剩下的怎么取

卷二讲结构化绑定的时候，咱们反复强调过一件事：方括号里的名字得跟右边的元素个数对上，`std::tuple{1, 2, 3}` 有三个元素的时候就得写 `[a, b, c]`，少一个都编不过。当时笔者觉得这是理所当然的，解包嘛，总得告诉我每个叫什么。可后来写泛型代码的时候，我经常卡在一个别扭的地方：我只想拿第一个元素，剩下的一起交给折叠表达式处理。C++17 到 C++23 的时候都没有正经写法，咱们只能绕去 `std::apply` 里开一个 lambda，或者拿 `index_sequence` 把下标一个个算了出来。

C++26 把这件事做顺了。P1061 做的事是让结构化绑定里能出现一个参数包，`auto [head, ...rest]` 其实就是字面意思，`head` 拿的是第一个，`...rest` 把剩下的全收走。配套的 P2662 让包能像数组一样按编译期下标取，`rest...[0]` 就是剩余元素里的第一个。这一篇咱们从 `main` 函数里写一次报错开始，看它为什么要进模板，再把点积和 `apply` 两个老例子给重写了一遍。所有代码笔者都在 GCC 16.2.1 和 Clang 23.1.5 上跑了，`-std=c++26`，编译器给的报错原文照实贴，笔者一个字都没改。

## 在 main 里写一次，看它怎么拒绝

最自然的写法是这样，笔者第一反应也是这么敲的：

```cpp
#include <tuple>

int main() {
    auto [head, ...rest] = std::tuple{1, 2, 3};   // 编译失败
}
```

咱们看 GCC 给的原话：

```text
error: structured binding pack outside of template
```

Clang 的措辞差不多，`pack declaration outside of template`。两家都提到了模板。咱们明明在 `main` 里，旁边其实一个 `template` 都没有，它偏偏说“模板外”，这报错读着就有点莫名其妙了。笔者把提案的修订记录翻出来才弄明白了。

这件事是委员会定的，咱们不能怪编译器。P1061 的 R9 版本（2024 年 8 月）本来允许在普通函数里写包，设计上靠的是一个叫“隐式模板区域”的机制：编译器一看到结构化绑定包的时候，就把这个函数从那一行起偷偷当成了模板。这套设计在 Wrocław 会议上被 EWG 否决了，理由是实现太复杂了。R10（2024 年 11 月）干脆把模板外的用法整个删掉了，R10 就是进 C++26 的那版。所以 `main` 里看到的拒绝，源头就是这次的否决。

背后的道理咱们能推出来。`rest` 其实是一个包，包的长度要到编译器看见具体类型的时候才能算出来，`std::tuple{1, 2, 3}` 给的 `rest` 是两个元素，`std::tuple{1}` 给的 `rest` 是零个。普通函数在定义的时候所有东西就得定下来，没有等实例化再说的这一步，长度待定的包没地方放。模板是有这一步的，所以包能住进去。

## 搬进模板函数

咱们把 `main` 里那行原封不动挪进一个函数模板，加了一行 `template <class... Ts>`，它就过了。这是配套示例里的 `show` 函数，咱们看它对不同长度的 tuple 分别输出了什么：

```cpp
template <class... Ts>
void show(const std::tuple<int, Ts...>& t) {
    auto [head, ...rest] = t;
    std::printf("head=%d  sizeof...(rest)=%zu", head, sizeof...(rest));
    if constexpr (sizeof...(rest) > 0) {
        std::printf("  rest...[0]=%d", rest...[0]);
    }
    std::printf("\n");
}
```

```text
head=1  sizeof...(rest)=0
head=1  sizeof...(rest)=1  rest...[0]=2
head=1  sizeof...(rest)=3  rest...[0]=2
```

咱们依次喂进去的是 `std::tuple{1}`、`std::tuple{1, 2}` 和 `std::tuple{1, 2, 3, 4}`。笔者第一眼看到第一行的 `sizeof...(rest)=0` 愣了一下，后来想通了：`tuple` 只有一个元素的时候，`head` 把它拿走了，`rest` 就成了一个空包。空包是合法的，折叠表达式对空包是有特殊规则的，在这儿是不会出错的。

`show` 的签名咱们故意写成 `std::tuple<int, Ts...>`，第一个元素咱们定死成 `int`，剩下的类型才交给 `Ts` 推。这样 `head` 的类型永远是 `int`，`printf` 的 `%d` 就不会出错。要是咱们写成 `std::tuple<Ts...>`，`head` 的类型就得靠 `auto` 推，不同实例化出来的类型不一样，打印就得换 `std::format` 或者 `std::visit` 那一套了。

`if constexpr (sizeof...(rest) > 0)` 这一行不是装饰用的。`rest...[0]` 在 `rest` 为空的时候是越界，越界是编译期的错误。但 `if constexpr` 的另一个分支在不会被实例化的时候，编译器就不会去检查它了，所以空包那次实例化跳过了这行，而三个长度的 tuple 都能过。咱们把 `if constexpr` 删掉再编，空包那次实例化就会在 `rest...[0]` 这里报错了，GCC 报的是：

```text
error: cannot index an empty pack
```

Clang 对同一个错说的是 `invalid index 0 for pack 'rest' of size 0`，咱们看它把包名和长度都带上了。

泛型 lambda 咱们也能用，因为它本来就是函数模板的语法糖。下面这段咱们写在 `main` 里，照样是过的：

```cpp
auto show = [](const auto& t) {
    auto [head, ...rest] = t;
    std::printf("%d %zu\n", head, sizeof...(rest));
};
show(std::tuple{1, 2, 3});   // 输出 1 2
```

笔者觉得这个写法挺顺手的，因为很多时候咱们就是想在某个函数中间顺手解个包，专门起一个函数模板还得去想它的名字。

## 用参数包索引按下标取

刚才 `rest...[0]` 已经露脸了，这里咱们把它说全。P2662 定的语法是“包名后面跟三个点、再跟一对方括号，方括号里放的是编译期常量”。它对三种包都是管用的，咱们一个个看。

类型包索引得到的是一个类型，咱们可以直接用在 `using` 里：

```cpp
template <class... Ts>
using Head = Ts...[0];

static_assert(std::is_same_v<Head<int, char, long>, int>);
```

函数参数包索引得到的是一个值，咱们用 `first_of` 试一下：

```cpp
template <class... Ts>
constexpr auto first_of(Ts... args) {
    return args...[0];
}

static_assert(first_of(7, 8, 9) == 7);
```

结构化绑定包索引就是前面见过的 `rest...[0]`，下标咱们从 0 起算，`rest...[1]` 是剩余元素里的第二个。

三种包的越界都是编译期错误，报错原文的格式也一致。咱们拿 `std::tuple{1, 2, 3}` 举例，`head` 拿走了一个，`rest` 剩下的有两个，这时候咱们写 `rest...[5]`：

```text
GCC:   error: pack index '5' is out of range for pack of length '2'
Clang: error: invalid index 5 for pack 'rest' of size 2
```

两家都把包名、下标和实际长度报出来了。咱们拿老办法对照一下，咱们让 `std::get<5>` 对一个 3 元 `tuple` 越界，GCC 报了 43 行，第一句报的是 `static assertion failed: tuple index must be in range`，后面的全是模板实例化栈。笔者认为这是 P2662 最实际的收益之一，报错短了，说的还是同一件事。

方括号里必须是编译期的常量。咱们把 `i` 换成一个运行时 `int` 参数试了试，GCC 报的是 `'i' is not a constant expression`，Clang 报的是 `pack index is not a constant expression`，两家是一点都不商量的。咱们想按运行时下标访问 tuple 的话，还是得走 `std::get` 配 `index_sequence` 的老路，或者用 C++26 的静态反射（见上一篇）。

## 包放哪、能放几个

P1061 的措辞里有几条限制，咱们用例子把它们试出来。

声明里的包最多只能有一个。咱们写两个包试试，GCC 和 Clang 报的原话一样：

```cpp
auto [...a, mid, ...b] = t;
```

```text
error: multiple packs in structured binding declaration
```

非包的名字数量不能超过右边的元素数。咱们用元素数减去非包名字数，就算出包吃剩下几个了。反过来的情况是合法的：元素数刚好等于非包名字数的时候，包就是空的，前面的 `std::tuple{1}` 例子咱们已经见过了。

包其实也不一定要放最后。放前面也是同样合法的，这样 `last` 拿走的是最后一个元素，前面的就全进了 `init`，咱们看配套示例里的 `show_ends`：

```cpp
template <class... Ts>
void show_ends(const std::tuple<Ts...>& t) {
    auto [...init, last] = t;
    std::printf("last=%d  sizeof...(init)=%zu\n", last, sizeof...(init));
}
```

```text
last=3  sizeof...(init)=2
```

整个声明只有一个包也是行的，不需要任何具名元素的。笔者认为这时候它跟 `std::apply` 里拿到的 `auto&&... elems` 几乎是一个东西：

```cpp
template <class... Ts>
auto sum_all(const std::tuple<Ts...>& t) {
    auto [...all] = t;
    return (... + all);
}
```

咱们把 `std::tuple{1, 2, 3, 4}` 喂进去，得到了 10。

包能解的东西也不限于 `tuple`。结构化绑定本来就支持解 struct 和数组了，加了包照样能解。下面这个咱们对 `struct P { int a; int b; int c; }` 用，`x` 拿的是 `a`，`rest` 收的是 `b` 和 `c`，咱们顺手把折叠表达式也放进来：

```cpp
template <class T>
void show_struct(const T& s) {
    auto [x, ...rest] = s;
    std::printf("%d ", x);
    ((std::printf("%d ", rest)), ...);
    std::printf("\n");
}
```

这里笔者得交代一个自己写岔了的地方。第一版 fold 表达式我写成了 `((std::printf("%d "), rest), ...)`，逗号表达式里的 `printf` 没拿到 `rest`，`rest` 只是逗号右边被丢掉的值。结果 `printf` 的 `%d` 读了一个不存在的参数，输出了一堆垃圾数字。Clang 给了 `-Wformat-insufficient-args` 警告，GCC 在折叠表达式里是没查这个的，笔者运行起来才看见。正确的写法是 `((std::printf("%d ", rest)), ...)`，`rest` 要放进 `printf` 的参数列表。您要是也照着这个样子写的话，`-Wall -Wextra` 是要开着的，而且要用 Clang 再过一遍。

## 有了它，点积和 apply 变成什么样

P1061 的提案里举的动机例子是两个 `tuple` 的点积，咱们跟着它走一遍。C++17 的写法要么嵌套两层 `std::apply`，要么另写一个接 `index_sequence` 的辅助函数，笔者认为哪个都不好看：

```cpp
// C++17：嵌套 apply
template <class P, class Q>
auto dot_product(P p, Q q) {
    return std::apply([&](auto... p_elems) {
        return std::apply([&](auto... q_elems) {
            return (... + (p_elems * q_elems));
        }, q);
    }, p);
}
```

C++26 的写法把两层 `apply` 都省了，两个包直接从 `tuple` 里解了出来，咱们对比着看：

```cpp
template <class P, class Q>
auto dot_product(P p, Q q) {
    auto&& [...p_elems] = p;
    auto&& [...q_elems] = q;
    return (... + (p_elems * q_elems));
}
```

咱们把 `std::tuple{1, 2, 3}` 和 `std::tuple{4, 5, 6}` 喂进去，两版都输出了 32。新版本少了一层 lambda 嵌套，`p_elems` 和 `q_elems` 就在同一个作用域里了，笔者认为它读起来跟数学式子一个样。

`apply` 自己笔者也能用这个写法重写，这里有个笔者认为最有意思的地方。标准库的 `std::apply` 到今天也只认 `tuple`、`pair`、`array` 这些 tuple-like 类型，对普通 struct 是直接报错的。咱们自己写的这个版本，因为结构化绑定本身是能解 struct 的，所以它也能吃 struct：

```cpp
template <class F, class Tuple>
constexpr decltype(auto) my_apply(F&& f, Tuple&& t) {
    auto&& [...elems] = t;
    return std::invoke(std::forward<F>(f), elems...);
}

struct Point { int x; int y; int z; };
int calc(int a, int b, int c) { return a * 100 + b * 10 + c; }

my_apply(calc, std::tuple{1, 2, 3});   // 123
my_apply(calc, Point{4, 5, 6});        // 456
```

咱们把同样的 `Point{4, 5, 6}` 喂给 `std::apply`，GCC 报的是：

```text
error: no matching function for call to 'apply(int (&)(int, int, int), Point)'
```

这个对照是笔者觉得整篇里最有说服力的一处。新写法顺带把 `apply` 的类型限制给突破了，而这一切都来自结构化绑定的既有规则，而不需要另加任何机制。

## 版本和工具链

两个特性各带了一个测试宏，本机 GCC 16.2.1 和 Clang 23.1.5 报的值一样：`__cpp_structured_bindings` 的值是 `202411L`，代表 P1061 进来了，`__cpp_pack_indexing` 的值是 `202311L`，代表 P2662 进来了。这一篇的全部代码笔者都是在 GCC 16.2.1 和 Clang 23.1.5 上跑的，`-std=c++26` 和 `-std=c++2c` 两个拼写它都是认的。更早的版本是从哪个小版本开始支持的，笔者没查到一手资料，笔者不敢替编译器承诺。

要是编译的时候忘了切标准，咱们在 `-std=c++23` 下写结构化绑定包，GCC 和 Clang 都只给了个警告，`-Wc++26-extensions`，然后照常编过了。GCC 的原话是 `structured binding packs only available with '-std=c++2c' or '-std=gnu++2c'`。咱们别依赖这个宽容，哪天编译器收紧了的话，靠着警告编过的代码就会断。MSVC 笔者本机没有，笔者没测。

卷十的 ranges 笔记里有一段说明，咱们当时把 Shah 说的“省略号语法可以进一步解包”当成了口误，理由是 C++17 的结构化绑定元素个数固定。这句话在 C++26 之后不再是口误了，笔记里的那段说明跟着这一篇一起改了。

## 在线运行

这一篇的所有示例收在一个文件里，您在线跑一遍，三个长度的 `tuple`、包在前面、整包、点积和 `my_apply` 都在里面：

<OnlineCompilerDemo
  title="结构化绑定包与参数包索引"
  source-path="code/examples/vol4/vol3-metaprogramming-cpp20-23/structured_binding_packs.cpp"
  description="在线运行并观察结构化绑定包对不同长度 tuple 的解包结果，以及 dot_product 和 my_apply 的输出。"
  allow-run
/>

## 参考资源

- [P1061R10 Structured Bindings can introduce a Pack](https://www.open-std.org/jtc1/sc22/wg21/docs/papers/2024/p1061r10.html)：提案原文，R10 的修订记录写了模板外用法被删的来龙去脉
- [P2662R3 Pack Indexing](https://www.open-std.org/jtc1/sc22/wg21/docs/papers/2023/p2662r3.pdf)：参数包索引的措辞与动机
- [cppreference: Structured binding declaration](https://en.cppreference.com/w/cpp/language/structured_binding)：C++26 段标注了 structured binding pack 的规则
- [Structured bindings in C++17, 8 years later - C++ Stories](https://www.cppstories.com/2025/structured-bindings-cpp26-updates/)：Filipek 对 C++26 几项结构化绑定改动的总览
