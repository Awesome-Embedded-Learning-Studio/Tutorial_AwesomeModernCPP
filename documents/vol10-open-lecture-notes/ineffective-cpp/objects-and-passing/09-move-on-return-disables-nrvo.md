---
title: "返回值加了 std::move，反而多了一次移动：NRVO 被禁掉了"
description: "return std::move(w) 看着像省了一次复制，可返回局部变量时编译器本来就能做 NRVO，零复制零移动。加了 move 反而把 NRVO 禁掉，多一次移动构造。-O0 和 -O2 一样，g++ 和 clang++ 一样。两家编译器都报 -Wpessimizing-move 警告，这一案编译器能拦。治法是返回局部变量时别加 move。"
chapter: 16
order: 9
difficulty: intermediate
platform: host
reading_time_minutes: 8
tags:
  - host
  - cpp-modern
  - intermediate
  - 移动语义
  - 优化
prerequisites:
  - "卷一·ch04: 指针基础"
related:
  - "日志关着，参数还是算了三千次：函数参数在调用之前求值"
cpp_standard: [11, 17]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 返回值加了 std::move，反而多了一次移动：NRVO 被禁掉了

这一篇是 Ineffective C++ 的第九案，写过 `std::move` 的您可能中过这一招。您手边有 g++ 就能跟着数构造次数。

## 一段看起来很合理的 move

咱们要看的代码长下面这样，注释里已经用了 NRVO 和返回槽两个词，NRVO 的全名是命名返回值优化，说的是编译器把返回对象直接造在调用者的返回槽上，返回槽就是调用方接收返回值的那块内存。写它的人学过大对象返回时该补一个 `std::move`，觉得这样就省了一次复制，于是心安理得地写了上去。仓库里的 `ineffective.cpp` 开头还有 10 行注释和一个空行，咱们省了没贴，下面的代码从 `#include` 贴起。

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

Widget make_plain() {
    Widget w;
    w.tag = "hello";
    return w;                 // NRVO：w 直接构造在返回槽上，0 复制 0 移动
}

Widget make_moved() {
    Widget w;
    w.tag = "hello";
    return std::move(w);      // 禁用 NRVO，多一次移动构造
}

int main() {
    Widget a = make_plain();
    std::printf("plain: ctor=%d copy=%d move=%d\n", ctor, copy, move);
    ctor = copy = move = 0;
    Widget b = make_moved();
    std::printf("moved: ctor=%d copy=%d move=%d\n", ctor, copy, move);
    return 0;
}
```

配套的代码就放在 `code/volumn_codes/ineffective-cpp/09-move-on-return-disables-nrvo/` 里，里面的 `ineffective.cpp` 就是上面的 `ineffective.cpp`，另有改好了的 `fixed.cpp` 和一个 CMakeLists.txt，您想自己跑一遍，拿它建一下就行了。程序跑起来了，plain 那一行输出的就是 `plain: ctor=1 copy=0 move=0`，moved 那一行给的是 `moved: ctor=1 copy=0 move=1`，咱们加的 move 反而让程序多干了活。

## NRVO 本是白送的，move 一出场就把它禁掉了

咱们把 `make_plain` 的返回过程放慢了看。编译器可不会在函数里把对象造好了再复制出去，而是直接在调用者那边的返回位置上构造，`Widget w` 的地址就是 `a` 的地址。`return w` 到了这里就什么都不用做，这套直接省掉构造和复制的操作就是 NRVO。

标准在 [class.copy.elision]/1 的 (1.1) 里把 NRVO 写成了文字，咱们把原文引在下面：

> ```text
> (1.1) in a return statement in a function with a class return type, when the expression is the name of a non-volatile object o with automatic storage duration (other than a function parameter or a variable introduced by the exception-declaration of a handler), the copy-initialization of the result object can be omitted by constructing o directly into the function call's result object;
> ```

咱们换成自己的话来说，expression 得是那个对象的名字，`return` 后面跟着的必须是变量名本身，带上了别的花样就不算数了。条件成立时编译器就能把这个对象直接构造进调用的返回槽，结果的复制初始化就省掉了。

`std::move(w)` 一出场就把 `return w` 的表达式从名字变成了右值。咱们对着标准里的条件再看一眼，条件要的是名字，可转换出来的右值表达式并不是名字。条件落了空，编译器就不敢把对象的构造放到调用者那边，也就只能在函数里构造了，代码这样就只能再调一次移动构造把值搬出去了，`make_moved` 的慢就慢在这里。而 `std::move` 本意是想省一次复制，偏偏把不要钱的 NRVO 关掉了，结果多付了一次移动的代价。

## 汇编和警告都可见

上一节说的道理，咱们拿到 -O2 的汇编里对一遍，用的命令是 `g++ -std=c++17 -O2 -S -o ineffective.s ineffective.cpp`。汇编里 `make_plain` 的正常路径只在返回槽 `%rdi` 上构造一次，正常路径里唯一的 `call` 是给字符串赋 `"hello"` 用的 `_M_replace`，随后就 `ret` 了。异常清理走的 `.cold` 段里另有 `_M_dispose` 和 `_Unwind_Resume` 两个 `call`。`move` 计数器的读数就没被碰一下。可 `make_moved` 那边就热闹多了，栈上 `%rsp` 处多了一个局部 `w`，它被移动构造进了返回槽。内联进来的移动构造体里做的是 SSO 判断（短字符串优化），它按长度分好了档，才把 5 个字节搬进了返回槽。收尾的地方还有一句 `addl $1, move(%rip)`，`move` 计数器的自增就挂在内联移动构造的尾巴上。

警告这边倒是同样有得看。开着 `-Wall -Wextra` 的话，g++ 就会替您报出 `-Wpessimizing-move`，这个名字里的 pessimizing 说的是帮倒忙，本想优化反倒拖慢了。报的原话是 `moving a local object in a return statement prevents copy elision`，note 写的是 `remove 'std::move' call`。clang 报了同一句，note 里写的是 `remove std::move call here`，而两家在 -O0 和 -O2 下都会报，所以这一案的错处编译器拦得住，跟前面讲日志参数的那一案不一样。那一案的错处您得自己翻 -O2 的汇编才认得出。

## 把 move 删掉

修法其实就一句话，咱们把 `make_moved` 里的 `std::move(w)` 删掉，顺手把名字改成了 `make_also_plain`，输出标签也跟着换了。您要是觉得加上 `std::move` 才稳妥，编译器可偏偏不吃这套，理由在前面讲 NRVO 的时候已经说过了。往下咱们贴的就是仓库里改好的 `fixed.cpp`，开头 19 行咱们省了没贴，没贴的是注释、include、计数器和 Widget 定义，贴的只是两个函数和 main。

```cpp
Widget make_plain() {
    Widget w;
    w.tag = "hello";
    return w;                 // 不加 move，NRVO 生效
}

Widget make_also_plain() {
    Widget w;
    w.tag = "hello";
    return w;                 // 同样不加 move
}

int main() {
    Widget a = make_plain();
    std::printf("plain: ctor=%d copy=%d move=%d\n", ctor, copy, move);
    ctor = copy = move = 0;
    Widget b = make_also_plain();
    std::printf("also plain: ctor=%d copy=%d move=%d\n", ctor, copy, move);
    return 0;
}
```

改完重新编译了一遍再跑，咱们看到的计数是干净的，头一行写的是 `plain: ctor=1 copy=0 move=0`，后一行写的是 `also plain: ctor=1 copy=0 move=0`，两回调用就各花了一次构造，复制跟移动的计数都停在零，而警告一个也没冒出来，退出码当然是 0。

对照实验拿的还是同一份 `ineffective.cpp`，咱们给它加上 `-fno-elide-constructors`，复制消除就关掉了。关掉了以后，不加 `std::move` 的 plain 版也变成了 `move=1`，moved 版的计数也还是 `move=1`。其中的道理不复杂，NRVO 本来就是可做可不做的一项优化，编译器愿意做的时候才省，不愿意做的话就没有。而标准早在 C++17 就定好了，复制消除没发生的场合，`return w` 的操作数就按右值算，编译器选中的是移动构造，所以 plain 版也得付一次移动。

Widget 的成员，咱们还能换成 `std::array<char, 4096>` 再试试，计数的读数还是没变，全零的还是 plain，`move=1` 的还是 moved。不过 `std::array` 没有真移动，所谓的移动其实是把 4KB 的缓冲区逐字节复制了一遍，计数是一样的，实际的成本可就两样了。

## 原来的写法什么时候还能用

NRVO 的适用范围只有咱们在函数体里造出来的局部对象，返回的东西要是不在这个范围里，NRVO 就做不成了。不过范围外的名字也得再分成两类看，要不要补 `std::move` 的答案可就不一样了。

返回函数参数就不用补 `std::move` 了，参数是调用方递进来的，它确实不在 NRVO 的范围里，不过 C++17 起按名字返回参数本身也走隐式移动，您直接写 `return x` 就行，走的已经是移动了，咱们实测的计数也和加了 move 的写法一模一样。您要是照旧补上了 `return std::move(x)`，这个 move 就成了多余的，反而被 g++ 和 clang 报出 `-Wredundant-move` 的警告。

返回类的成员就真得写上 `std::move` 了，成员在对象里已经有一份了，NRVO 就用不上了，隐式移动管到的只是函数体里的那个名字，成员不在它的范围里，所以 `return h.inner` 这样的写法咱们实测拿到的是 copy=1，写成了 `return std::move(h.inner)` 才换成 move=1。成员函数里交出 `tag` 的写法就得是 `return std::move(tag)`。返回全局对象也是同样的道理，对象在函数开始之前就已经存在了，NRVO 一样帮不上忙了，所以写的就得是 `return std::move(g_widget)`，写上了 `std::move` 才名副其实。

## 参考

- [Copy elision - cppreference.com](https://en.cppreference.com/w/cpp/language/copy_elision) 讲复制消除的规则，什么时候是可选的、什么时候是保证的，您想核对的话，这一页里全都写了。
- [C++ 标准草案 class.copy.elision](https://eel.is/c++draft/class.copy.elision) 是标准的原文，咱们上面说的右值规定，出处就在这份草案里。
- [GCC 的 Warning Options](https://gcc.gnu.org/onlinedocs/gcc/Warning-Options.html) 把 GCC 的警告选项列成了一张总表，您想多开几个编译器警告就从这里挑。
