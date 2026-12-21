---
chapter: 13
cpp_standard:
- 26
description: 'C++26 P1061 lets a structured binding introduce a pack, and P2662 lets you index into that pack with a compile-time subscript. Starts from the error you get in main, explains why the pack has to live inside a template, then rewrites dot_product and apply with it. Everything run on GCC 16.2.1 and Clang 23.1.5, with compile-time checks and runtime results reported separately.'
difficulty: intermediate
order: 10
platform: host
prerequisites:
- 'Structured Bindings: Unpacking Multiple Values in One Line'
- 'TMP Core Techniques: The World Before Concepts'
reading_time_minutes: 12
related:
- 'Structured Bindings: Unpacking Multiple Values in One Line'
- 'Static Reflection Basics: The Reflection Operator and Splice Recomposition'
tags:
- host
- cpp-modern
- intermediate
- 编译期计算
- 模板元编程
title: 'Structured Binding Packs and Pack Indexing: Take the First Field, Get at the Rest'
translation:
  source: documents/vol4-advanced/vol3-metaprogramming-cpp20-23/10-structured-binding-packs.md
  source_hash: 9efb8497307f0b5df53667e0d5237752a1113f3c4c8de96418742808b0c9829a
  translated_at: '2026-12-21T05:33:17+00:00'
  engine: glm-5.4
  token_count: 8500
---
# Structured Binding Packs and Pack Indexing: Take the First Field, Get at the Rest

Back in Volume 2, when we covered structured bindings, we hammered on one point: the names inside the brackets have to match the number of elements on the right. `std::tuple{1, 2, 3}` has three elements, so you have to write `[a, b, c]`, and one name short won't compile. At the time that seemed obvious enough to us. Unpacking, sure, you have to tell us what each one is called. But later, writing generic code, we kept getting stuck in an awkward spot: we only wanted the first element, with the rest handed over to a fold expression. From C++17 through C++23 there was no proper way to write that. The only options were detouring into a lambda inside `std::apply`, or using `index_sequence` to compute the indices one by one.

C++26 smooths this out. P1061 lets a structured binding introduce a pack: `auto [head, ...rest]` means exactly what it looks like. `head` takes the first element, and `...rest` collects everything left over. Its companion, P2662, lets you index into a pack with a compile-time subscript the way you would an array, so `rest...[0]` is the first of the remaining elements. In this piece we start by triggering the error once in `main`, look at why the pack has to live inside a template, and then rewrite two old favorites, dot product and `apply`. Every line of code here was run on GCC 16.2.1 and Clang 23.1.5 with `-std=c++26`. Compiler diagnostics are pasted verbatim; not a word changed.

## Write It Once in main and Watch It Get Rejected

The most natural way to write it is this, and it's what our fingers typed first:

```cpp
#include <tuple>

int main() {
    auto [head, ...rest] = std::tuple{1, 2, 3};   // fails to compile
}
```

Here is GCC, in its own words:

```text
error: structured binding pack outside of template
```

Clang words it almost the same way: `pack declaration outside of template`. Both compilers bring up templates. We are plainly in `main`, with not a single `template` keyword anywhere in sight, yet the compiler insists we are "outside of template", which reads as a bit baffling. It only made sense once we dug through the proposal's revision history.

This one is the committee's call, so we can't blame the compilers. R9 of P1061 (August 2024) did allow packs in ordinary functions, relying on a mechanism called the "implicit template region": the moment the compiler saw a structured binding pack, it quietly started treating that function as a template from that line onward. EWG rejected that design at the Wrocław meeting on the grounds that it was too complicated to implement. R10 (November 2024) removed the outside-a-template usage entirely, and R10 is the revision that made it into C++26. So the rejection we see in `main` traces straight back to that vote.

The reasoning behind it is something we can work out ourselves. `rest` is a pack, and a pack's length can only be computed once the compiler sees the concrete types. `std::tuple{1, 2, 3}` gives `rest` two elements; `std::tuple{1}` gives it zero. An ordinary function has to have everything pinned down at its definition. There is no "wait for instantiation" step, so a pack of pending length has nowhere to live. A template does have that step, which is why the pack can live there.

## Move It into a Function Template

Move that line out of `main` into a function template untouched, add a `template <class... Ts>` line, and it compiles. Here is the `show` function from the companion example. Let's see what it prints for tuples of different lengths:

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

What we fed it, in order, was `std::tuple{1}`, `std::tuple{1, 2}`, and `std::tuple{1, 2, 3, 4}`. The `sizeof...(rest)=0` on the first line made us pause for a second, until it clicked: when the tuple has only one element, `head` takes it, and `rest` becomes an empty pack. Empty packs are legal, fold expressions have special rules for them, and nothing goes wrong here.

We deliberately wrote `show`'s signature as `std::tuple<int, Ts...>`. The first element is pinned to `int`, and only the remaining types are left for `Ts` to deduce. That way `head` is always an `int`, and `printf`'s `%d` is never wrong. Had we written `std::tuple<Ts...>`, `head`'s type would be whatever `auto` deduces, different from one instantiation to the next, and we'd have had to switch printing over to `std::format` or the `std::visit` machinery.

The `if constexpr (sizeof...(rest) > 0)` line is not decoration. When `rest` is empty, `rest...[0]` is out of bounds, and out of bounds is a compile-time error. But when the other branch of an `if constexpr` is never instantiated, the compiler doesn't check it. So the empty-pack instantiation skips this line, and all three tuple lengths compile. Delete the `if constexpr` and compile again, and the empty-pack instantiation errors right at `rest...[0]`. GCC says:

```text
error: cannot index an empty pack
```

Clang, for the same mistake, says `invalid index 0 for pack 'rest' of size 0`. Note that it includes both the pack name and the length.

A generic lambda works too, since it's syntactic sugar for a function template in the first place. The following sits inside `main` and compiles just the same:

```cpp
auto show = [](const auto& t) {
    auto [head, ...rest] = t;
    std::printf("%d %zu\n", head, sizeof...(rest));
};
show(std::tuple{1, 2, 3});   // prints 1 2
```

We find this form quite handy, because a lot of the time what we want is to unpack something in the middle of some function, and spinning up a dedicated function template means having to invent a name for it.

## Fetch by Index with Pack Indexing

`rest...[0]` already made an appearance above; here we cover it in full. The syntax P2662 defines is "the pack's name, then three dots, then a pair of square brackets holding a compile-time constant". It works for all three kinds of packs, and we'll look at them one at a time.

Indexing a pack of types yields a type, which we can use directly in a `using`:

```cpp
template <class... Ts>
using Head = Ts...[0];

static_assert(std::is_same_v<Head<int, char, long>, int>);
```

Indexing a function parameter pack yields a value. Let's try it with `first_of`:

```cpp
template <class... Ts>
constexpr auto first_of(Ts... args) {
    return args...[0];
}

static_assert(first_of(7, 8, 9) == 7);
```

Indexing a structured binding pack is the `rest...[0]` we saw earlier. Subscripts start at 0, so `rest...[1]` is the second of the remaining elements.

Going out of bounds on any of the three packs is a compile-time error, and the diagnostics follow the same format. Take `std::tuple{1, 2, 3}`: `head` takes one, two are left in `rest`, and we write `rest...[5]`:

```text
GCC:   error: pack index '5' is out of range for pack of length '2'
Clang: error: invalid index 5 for pack 'rest' of size 2
```

Both compilers report the pack name, the subscript, and the actual length. For comparison, let's do it the old way. Make `std::get<5>` go out of bounds on a 3-element `tuple`, and GCC prints 43 lines. The first says `static assertion failed: tuple index must be in range`, and everything after is the template instantiation stack. To us this is one of the most practical gains of P2662: a shorter error message that says the same thing.

Whatever goes inside the brackets must be a compile-time constant. We tried swapping in a runtime `int` parameter named `i`. GCC says `'i' is not a constant expression`, Clang says `pack index is not a constant expression`, and neither compiler is open to negotiation. To access a tuple by a runtime subscript you still have to take the old road, `std::get` with an `index_sequence`, or else use C++26 static reflection (see the previous piece).

## Where the Pack Goes and How Many You Can Have

P1061's wording imposes a few restrictions. Let's probe them with examples.

A declaration can contain at most one pack. Try writing two, and GCC and Clang give the identical message:

```cpp
auto [...a, mid, ...b] = t;
```

```text
error: multiple packs in structured binding declaration
```

The number of non-pack names can't exceed the number of elements on the right. Subtract the non-pack names from the element count and you get how many the pack swallows. The reverse case is legal: when the element count exactly equals the number of non-pack names, the pack is empty. We already saw that with `std::tuple{1}` earlier.

The pack doesn't actually have to go last. Putting it first is equally legal. Then `last` takes the final element and everything before it goes into `init`. Here's `show_ends` from the companion example:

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

A declaration consisting of just a pack, with no named elements at all, is also fine. At that point, to our eye, it's nearly the same thing as the `auto&&... elems` you'd receive inside `std::apply`:

```cpp
template <class... Ts>
auto sum_all(const std::tuple<Ts...>& t) {
    auto [...all] = t;
    return (... + all);
}
```

Feed it `std::tuple{1, 2, 3, 4}` and we get 10.

What a pack can unpack isn't limited to `tuple` either. Structured bindings already supported structs and arrays, and they still do once you add a pack. Below we use it on `struct P { int a; int b; int c; }`: `x` takes `a`, `rest` collects `b` and `c`, and we throw a fold expression in while we're at it:

```cpp
template <class T>
void show_struct(const T& s) {
    auto [x, ...rest] = s;
    std::printf("%d ", x);
    ((std::printf("%d ", rest)), ...);
    std::printf("\n");
}
```

Here we have to own up to a mistake of our own. Our first version of the fold expression was `((std::printf("%d "), rest), ...)`. Inside the comma expression, `printf` never received `rest`; `rest` was just the value on the right of the comma, discarded. So `printf`'s `%d` read an argument that didn't exist and printed a pile of garbage numbers. Clang issued a `-Wformat-insufficient-args` warning. GCC doesn't check for this inside fold expressions, and we only saw it when we ran it. The correct form is `((std::printf("%d ", rest)), ...)`, with `rest` placed inside `printf`'s argument list. If you're going to write something in this shape, keep `-Wall -Wextra` on, and run it through Clang as well.

## What Dot Product and apply Look Like Now

The motivating example in the P1061 proposal is the dot product of two `tuple`s, so we'll follow it through. In C++17 you either nest two layers of `std::apply` or write a separate helper that takes an `index_sequence`, and neither looks pretty to us:

```cpp
// C++17: nested apply
template <class P, class Q>
auto dot_product(P p, Q q) {
    return std::apply([&](auto... p_elems) {
        return std::apply([&](auto... q_elems) {
            return (... + (p_elems * q_elems));
        }, q);
    }, p);
}
```

The C++26 version does away with both layers of `apply`, unpacking the two packs straight out of the `tuple`s. Compare:

```cpp
template <class P, class Q>
auto dot_product(P p, Q q) {
    auto&& [...p_elems] = p;
    auto&& [...q_elems] = q;
    return (... + (p_elems * q_elems));
}
```

Feed in `std::tuple{1, 2, 3}` and `std::tuple{4, 5, 6}` and both versions print 32. The new version drops a layer of lambda nesting, `p_elems` and `q_elems` live in the same scope, and to us it reads just like the math.

We can rewrite `apply` itself in this style, and this is where we think it gets most interesting. The standard `std::apply` to this day only accepts tuple-like types such as `tuple`, `pair`, and `array`, and rejects an ordinary struct outright. Our own version, because structured bindings can unpack structs to begin with, can take a struct too:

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

Feed that same `Point{4, 5, 6}` to `std::apply` and GCC says:

```text
error: no matching function for call to 'apply(int (&)(int, int, int), Point)'
```

This contrast is, to our mind, the most convincing spot in the whole piece. The new form happens to break through `apply`'s type restrictions, and all of it comes from rules structured bindings already had, without any new machinery.

## Versions and Toolchains

Each feature comes with a feature-test macro, and the local GCC 16.2.1 and Clang 23.1.5 report the same values. `__cpp_structured_bindings` is `202411L`, meaning P1061 is in, and `__cpp_pack_indexing` is `202311L`, meaning P2662 is in. All the code in this piece was run on GCC 16.2.1 and Clang 23.1.5, and both spellings, `-std=c++26` and `-std=c++2c`, are accepted. As for which minor release of earlier compilers first supported them, we didn't find a primary source, and we're not going to promise anything on the compilers' behalf.

If you forget to switch standards when compiling, writing a structured binding pack under `-std=c++23` gets you only a warning from both GCC and Clang, `-Wc++26-extensions`, and then it compiles as usual. GCC's exact words are `structured binding packs only available with '-std=c++2c' or '-std=gnu++2c'`. Don't lean on that leniency. The day the compilers tighten up, code that compiled on a warning will break. We don't have MSVC on this machine, so we didn't test it.

The ranges notes in Volume 10 have a passage where we treated Shah's "the ellipsis syntax can be unpacked further" as a slip of the tongue, on the grounds that C++17 structured bindings have a fixed element count. After C++26 that sentence is no longer a slip, and that passage in the notes was updated alongside this piece.

## Run It Online

All the examples in this piece live in a single file. Run it online and you'll see tuples of three lengths, the pack-first form, the whole-pack form, dot product, and `my_apply`, all in one go:

<OnlineCompilerDemo
  title="Structured Binding Packs and Pack Indexing"
  source-path="code/examples/vol4/vol3-metaprogramming-cpp20-23/structured_binding_packs.cpp"
  description="Run it online and watch how a structured binding pack unpacks tuples of different lengths, along with the output of dot_product and my_apply."
  allow-run
/>

## References

- [P1061R10 Structured Bindings can introduce a Pack](https://www.open-std.org/jtc1/sc22/wg21/docs/papers/2024/p1061r10.html): the proposal itself; R10's revision history records how the outside-a-template usage came to be removed
- [P2662R3 Pack Indexing](https://www.open-std.org/jtc1/sc22/wg21/docs/papers/2023/p2662r3.pdf): wording and motivation for pack indexing
- [cppreference: Structured binding declaration](https://en.cppreference.com/w/cpp/language/structured_binding): the C++26 section spells out the structured binding pack rules
- [Structured bindings in C++17, 8 years later - C++ Stories](https://www.cppstories.com/2025/structured-bindings-cpp26-updates/): Filipek's overview of the several structured binding changes in C++26
