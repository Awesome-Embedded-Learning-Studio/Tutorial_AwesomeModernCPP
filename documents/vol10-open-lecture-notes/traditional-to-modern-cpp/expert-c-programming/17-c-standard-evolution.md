---
title: "同一段 K&R 老程序，交给五个 C 标准档：谁删了什么，谁换了意思"
description: "一段 K&R 风格的老程序，auto x = 1、隐式函数声明、old-style 参数声明、bool 当类型、typeof 取类型。分别交给 gcc 的 gnu89、c99、c11、c17、c23 五个档，每个点的判决列成一张表。auto 在 gnu89 是存储类，在 c23 变成类型推导，两头都编过可意思换了。隐式函数声明 c99 起删。K&R 参数声明到 gcc c23 还只是警告，clang c23 直接报错。bool 和 typeof 是 c23 进的标准。clang 和 gcc 对同一个 c23 标准的判决不一样，这一案量出来了。"
chapter: 17
order: 17
difficulty: intermediate
platform: host
reading_time_minutes: 9
tags:
  - host
  - cpp-modern
  - intermediate
  - 基础
prerequisites:
  - "卷一·ch04: 指针基础"
related:
  - "同一份源码，交给 C 和 C++ 两个编译器"
cpp_standard: [11]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 同一段 K&R 老程序，交给五个 C 标准档：谁删了什么，谁换了意思

这一篇是重读经典 C 系列的第十七案，写给接过老项目、打开一看是 K&R 风格的您。K&R 风格是把参数名写在括号里、类型写在括号后面的老写法。[头一案](16-same-source-two-compilers.md)咱们把同一份源码交给 C 和 C++ 两个编译器，这一案换的轴是标准版本：同一段 C 源码，交给 C 自己的五个标准档。咱们这一案跑的五个档，对应的就是 1989、1999、2011、2017、2023 五个大版本，而每个大版本都在删东西、加东西、换意思。

## 怎么做这个实验

配套代码放在了 `code/volumn_codes/traditional-to-modern-cpp/17-c-standard-evolution/`，五个 `.c` 文件各装了一个点，一个点就是一个要试的语言特性，`run.sh` 把每个文件分别交给 gcc 的五个标准档编一遍，记下的是编过、警告还是报错。`gnu89` 是 GCC 自己的方言（带 GNU 扩展的 C89），而 `c99` 到 `c23` 是四个 ISO 标准。GCC 16.2.1 和 clang 23.1.7 两套编译器咱们都跑了，clang 那一遍用的是 `./run.sh clang`。判决表咱们直接贴：

```text
file                  gnu89   c99     c11     c17     c23
d01_auto              warn    error   error   error   ok
d02_implicit_decl     warn    error   error   error   error
d03_knr_params        ok      ok      ok      ok      warn
d04_bool_keywords     error   error   error   error   ok
d05_typeof            ok      error   error   error   ok
```

咱们一行看一个点，而五列就是五个标准档，格子里是 gcc 的判决。`ok` 的意思是编过没警告，`warn` 的意思是编过有警告，`error` 是编不过的。咱们顺着表看下来，每个点在五个档下怎么变都写在格子里：`d01` 的 `auto` 两头都编过可中间三个档报错，`d02` 隐式函数声明是 c99 一刀删掉的，`d03` 的 K&R 参数声明从 gnu89 一路活到 c23，`d04` 和 `d05` 是 c23 才进标准的。

clang 的判决表和 gcc 只有一行不一样：`d03` 那一行是 `warn warn warn warn error`，clang 从 `gnu89` 起就警告了（`-Wdeprecated-non-prototype`，说的是所有 C 版本下都过时，到 c23 就不支持了），到了 c23 报错。咱们看到的 gcc 判决到 `c17` 都是 `ok`，到了 `c23` 才给警告。

## auto：两头都编过，意思换了

`d01_auto.c` 咱们只写了一行：

```c
int main(void) { auto x = 42; return x; }
```

`gnu89` 下 `auto x = 42` 编过了（有警告），它的意思是 `auto int x = 42`，此时的 `auto` 是存储类说明符，和 `static`、`register` 是一类的，说的是这个变量在栈上。C89 的 `auto` 几乎没人写，因为函数里的变量默认就是 `auto`，您写了等于没写。

`c99` 到 `c17` 三个档的报错，根源是隐式 `int` 被删了，而 `auto` 本身没变。`auto x` 没跟咱们说类型，c99 之前的默认是 `int`，c99 起不默认了，`auto x = 42` 就成了 `auto` 后面没类型，就报错了。

`c23` 下 `auto x = 42` 又编过了，可意思完全变了：`auto` 成了类型推导，`x` 被推成了 `int`，和 C++ 的 `auto` 一样。咱们试了 `auto x = 42.0`，`gnu89` 下倒是不报错，警告一声降级成了 `int`（`-Wimplicit-int`），`c23` 下推出的类型是 `double`。同一个 `auto` 的写法在两个标准档下是两个意思，都编过了。这是五个点里最麻烦的一个：编译器不报错，老程序里的 `auto int x = 1` 在 c23 下会被理解成什么，咱们没试，读者可以自己试。

## 隐式函数声明：c99 一刀删

咱们接着看 `d02_implicit_decl.c`，这个点从 c99 起编译器就直接报错了：

```c
int main(void) { int n = strlen("abc"); return n; }
```

咱们没写 `#include <string.h>`，`strlen` 就没声明了。`gnu89` 下的编译器只警告一声就编过，默认把 `strlen` 当成返回 `int` 的函数。到了 c99 就报错，隐式函数声明删了。这是五个点里最干脆的一个，四个 ISO 标准档报的都是 `error`，所以没留过渡期。

cppreference 的 C99 页 Removed 清单里 `Implicit int in declarations` 和 `Implicit function declarations` 是两条，`d01` 的 c99 报错和 `d02` 的 c99 报错各对应一条。隐式函数声明是 C 老程序里最常见的一类 bug 来源：咱们调用一个没声明的函数，编译器默认它返回的是 `int`，而它实际返回 `double` 或者指针，值就错了。所以 c99 删它删得对。

## K&R 参数声明：gcc 和 clang 对 c23 的判决不一样

咱们看 `d03_knr_params.c`：

```c
int add(a, b)
int a;
int b;
{
    return a + b;
}
```

这是 K&R 风格的函数定义，咱们在开头说过它长什么样。C89 之前这是唯一的写法，C89 加了原型写法，就是咱们平时写的 `int add(int a, int b)`，K&R 写法留着是为了兼容。

gcc 从 `gnu89` 到 `c17` 的四个档全 `ok`，到了 `c23` 才警告（`-Wold-style-definition`），咱们拿 `-std=c23` 加上 `-pedantic-errors` 重编了一遍 d03，这一行才变成了 `error`。clang 从 `gnu89` 到 `c17` 的四个档全 `warn`（`-Wdeprecated-non-prototype`），到了 `c23` 直接报错（`unknown type name 'a'`）。咱们看到的是同一个 `c23` 标准，两家编译器的判决一个警告一个报错。

咱们查了 cppreference 的 C23 页，Removed features 里的第一条就是“Old-style function declarations and function definitions”，真删了。clang 按标准删了，gcc 留了一个警告当过渡。两家对删除的解读不同：clang 认为删了就是编不过，gcc 认为删了但警告一声再放行，加了 `-pedantic-errors` 才当错误。老项目用 gcc 编译的话还能把 K&R 写法继续用到 c23。换 clang 就编不过。

## bool 和 typeof：c23 进标准

`d04_bool_keywords.c` 和 `d05_typeof.c` 是另外一类：咱们裸写（不带 `<stdbool.h>`、也不靠 GNU 扩展，直接写）、按 ISO 的 c99 到 c17 档编不过，c23 起就编过了，因为它们是 c23 新加的。

`bool`、`true`、`false` 在 c23 之前其实只是 `<stdbool.h>` 里的宏。咱们试了 c17 下 `#include <stdbool.h>` 然后 `bool b = true`，编过了。咱们在 c23 下不 include 直接写，编过了。c23 把 `bool`、`true`、`false` 从宏升成了关键字，`<stdbool.h>` 还在可里面是空的。

`typeof` 在 c23 之前其实是个 GNU 扩展，`-std=gnu11` 编过了，`-std=c11` 报错了（`implicit declaration of function 'typeof'`）。c23 把它收进了标准（提案 N2927/N2930），`typeof(f(1))` 取 `f` 返回值的类型。cppreference 的 C23 页 Compiler support 小节里 typeof 那行标 GCC 13 是 Partial，注释写的是 `Extension; only typeof (and __typeof__ in strict modes)`，和咱们 c11 报错、gnu11 编过正好对上。

## 这些差别提醒了什么

咱们把五个点分成三类：

- **删了**：隐式函数声明（c99 删，一刀切）、K&R 参数声明（c23 删，gcc 警告 clang 报错）。
- **换了意思**：`auto`（存储类变类型推导，两头都编过）。
- **加了**：`bool` 关键字、`typeof`（c23 进标准，之前是宏或扩展）。

第一类是删掉的，编译器会替咱们报错，报了就知道改，而 K&R 参数声明是个例外，gcc 到了 c23 也只警告不报错。第二类悄悄换了意思，编译器偏偏不报，咱们写好的老代码里只有裸 `auto` 会被理解成另一个意思。而 `auto int x = 1` 按标准的写法在 c23 下还是存储类，咱们没实测，真正要防的是裸 `auto` 带非 int 初始化器。第三类倒是件好事，可要知道它是哪个标准档加的，不然在 c17 下不带 `<stdbool.h>` 直接写 `bool` 编不过，还以为是编译器的问题。

编译老项目的办法：咱们从 `-std=gnu89` 开始编一遍看能不能过，能过的话一个档一个档往上换，每换一档看报了什么。报错的是删了的东西，咱们照报错改就好，K&R 参数声明在 gcc 下的警告也一样。编过但行为变了的（`auto`）得自己 grep。

这一案跟[头一案](16-same-source-two-compilers.md)是配着看的，咱们横切竖切各比了一遍。头一案咱们把同一份源码交给 C 和 C++ 两个编译器横着切，比出来的是两家编译器对同一个标准的判决差多少。这一案咱们把同一段源码交给五个标准档竖着切，比出来的是版本往前走删了什么、换了什么、加了什么。

## 参考

- [C23](https://en.cppreference.com/w/c/23) 列了 C23 相对 C17 的全部变化，`auto`、`typeof`、K&R 删除都在，`bool` 的变化以 `true` 和 `false` 成关键字那条出现。
- [C99](https://en.cppreference.com/w/c/99) 列了 C99 的变化，隐式函数声明和隐式 `int` 的删除在这里。
