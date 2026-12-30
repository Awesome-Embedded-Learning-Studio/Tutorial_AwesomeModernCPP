---
title: "char *(*(*a[5])())(char*) 怎么读：螺旋规则和 using 别名"
description: "从 a 出发读懂函数指针数组 char *(*(*a[5])())(char*)，对照 C17 和 C++17 里空括号的含义，再用 typedef 和 using 给类型起名。"
chapter: 17
order: 19
difficulty: intermediate
platform: host
reading_time_minutes: 8
tags:
  - host
  - cpp-modern
  - intermediate
  - std_function
  - 类型别名
prerequisites:
  - "卷一·ch04: 指针基础"
related:
  - "同一个 Counter，四个年代的写法：从结构体加函数指针到 spaceship 和 concepts"
cpp_standard: [11, 17]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# `char *(*(*a[5])())(char*)` 怎么读：螺旋规则和 using 别名

如果您已经会用指针和数组，可一看到标题里挤在一起的星号和括号就想跳过去，咱们不妨从一张函数指针表读起。您看到 `a[5]` 旁边的空括号，能断定函数不接收参数吗？咱们分别按 C17 和 C++17 试一试。笔者用的是 x86-64 Linux 上的 GCC 16.2.1。

## 一个信号处理器表

咱们把配套代码放在了 `code/volumn_codes/traditional-to-modern-cpp/19-function-pointer-alias/`，`raw.c` 是不用别名的原始版本：

```c
void (*sig_table[10])(int, const char*);
```

您翻到《C专家编程》[英文原版第 3 章的样章第 12 页](https://www.pearsonhighered.com/assets/samplechapter/0/1/3/1/0131774298.pdf#page=12)，会看到书里读声明的办法叫作 The Precedence Rule。咱们这里用的是螺旋规则，您可以在 C FAQ 读到 [David Anderson 的原文](https://c-faq.com/decl/spiral.anderson.html)。

这行声明里的 `sig_table` 是 10 个元素的数组，而每个元素都是指针，指向接受 `int, const char*` 返回 `void` 的函数。咱们拿规则把这行走一遍。咱们从 `sig_table` 出发往右，碰上的 `[10]` 是数组，方括号里的就是元素个数。再往右就看到了右括号，咱们转回左边，看到的 `*` 是指针。再往左就碰上了左括号，它跟刚才那个右括号配成了一对，咱们从这对括号外面接着往右，看到的是参数表 `(int, const char*)`。往右看到头了，咱们转回最左边，最左边看到的 `void` 是返回类型。

咱们在 `raw.c` 里给表的前两个位置填上了 `on_int` 和 `on_term`。咱们没有向操作系统注册信号处理函数，您看调用时传进去的信号编号和名字，都是咱们自己填的：

```c
sig_table[0] = on_int;
sig_table[1] = on_term;
sig_table[0](2, "SIGINT");
sig_table[1](15, "SIGTERM");
```

`sig_table[0](2, "SIGINT")` 调的是数组第 0 个元素指向的函数，等价的调用是 `on_int(2, "SIGINT")`。咱们用 gcc 开 `-std=c17 -Wall -Wextra` 编了跑过，输出了两行，而一个警告都没等到。

## 数组里的指针指向什么函数

咱们再看数组 `a`。您觉得最右边的 `(char*)` 是给哪个函数写的？

```c
char *(*(*a[5])())(char*);
```

`spiral.c` 装的就是这一行，咱们从 `a` 出发，按螺旋规则一圈一圈地转出去：

- 站在 `a` 上往右，碰上 `[5]`，它是数组，`a` 就是 5 个元素的数组。
- 接着往右是右括号，转回左边，看到的 `*` 是指针，所以数组里的每个元素都是指针。
- 咱们找到配对的左括号，再看 `(*a[5])` 右边的 `()`，就知道数组里的指针指向函数了。
- 接着往右又是右括号，转回左边，碰上 `*`，它是指针，所以函数返回的是指针。
- 再往左又是左括号，它跟刚才那个右括号配成一对，从这对括号外面接着往右，碰上 `(char*)`，它是参数表。
- 参数表往右看到头了，咱们转回最左边，最左边是 `char *`，它是返回类型，所以那个指针指向接受 `char*` 返回 `char*` 的函数。

::: warning 空括号能告诉咱们函数有几个参数吗？
您在 `spiral.c` 里看到的是数组声明。这里没有定义数组元素指向的函数，所以按 C17 来读，`()` 没有提供参数的个数和类型。如果您想在 C17 里明确说这个函数不接收参数，咱们得把 `(*a[5])()` 写成 `(*a[5])(void)`。<RefLink :id="1" preview="C17 的函数声明：空列表和单独一个 void" />

您要是按 C++17 来读，`()` 就表示函数不接收参数了。最右边的 `(char*)` 说的是另一个函数，咱们可以通过返回的指针调用它。<RefLink :id="2" preview="C++17 的空参数列表" />
:::

您可以在配套目录里让 GCC 检查一下 `spiral.c` 里的声明：

```bash
gcc -std=c17 -Wstrict-prototypes -fsyntax-only spiral.c
```

咱们在第 11 行得到了 `warning: function declaration isn't a prototype`。如果您在副本里把中间的 `()` 换成 `(void)`，再用同样的选项检查，警告就消失了。

## typedef：起名，可语法倒着写

`typedef.c` 用 C 的 `typedef` 一层一层起名，咱们照着看一遍：

```c
typedef void (*sig_handler)(int, const char*);    /* 函数指针起名 */
typedef sig_handler sig_table_t[10];               /* 数组起名 */

sig_table_t sig_table;
```

您看第一行的 `typedef void (*sig_handler)(int, const char*)`，咱们起的名字 `sig_handler` 夹在了声明中间。您从名字往左就能看到指针的 `*`，再到括号外面找函数的参数表 `(int, const char*)` 和返回类型 `void`。

第二行咱们把 10 个 `sig_handler` 组成的数组类型叫作 `sig_table_t`。到了 `sig_table_t sig_table;` 这一行，咱们才用这个名字声明数组，连函数的参数表都不用再写了。

## using：正着写

`using.cpp` 用 C++11 的 `using` 别名，咱们照着写一遍：

```cpp
using sig_handler = void (*)(int, const char*);    // 函数指针别名
using sig_table_t = sig_handler[10];               // 数组别名
```

您对照一下两种写法的第一行。咱们用 `using` 把 `sig_handler` 写在了等号左边，右边的 `void (*)(int, const char*)` 就是它代表的类型。原来夹着名字的 `(*sig_handler)`，现在只剩 `(*)` 了。咱们声明数组时写的还是 `sig_table_t sig_table;`。

咱们回到标题里的 `a`。您打开 `spiral_alias.cpp` 看看，咱们从最右边的 `(char*)` 开始给类型起名：

```cpp
using inner = char *(*)(char *);          // 接受 char* 返回 char*
using middle = inner (*)();               // 无参，返回 inner
using outer = middle[5];                  // 5 个 middle

outer a;
```

您从 `outer` 往回读，数组里的每个元素都是一个 `middle`。通过它调用函数时咱们不传参数，拿到的返回值是一个 `inner`。等您通过 `inner` 调用下一个函数时，咱们才传入一个 `char*`。

咱们怎么知道 `outer` 没少写一层指针？您看同一个文件里的 `raw_a`，它保留了原来的写法。咱们把两个数组都绑到 `outer` 类型的引用上：

```cpp
char *(*(*raw_a[5])())(char*);

// main 里
outer& ref = a;
outer& ref2 = raw_a;
```

咱们用 `g++ -std=c++17 -Wall -Wextra -fsyntax-only spiral_alias.cpp` 检查过了。您要直接核对类型，还可以在配套目录里运行下面的命令：

```bash
g++ -std=c++17 -Wall -Wextra -pedantic-errors -fsyntax-only -x c++ - <<'CPP'
#include <type_traits>
#include "spiral_alias.cpp"
static_assert(std::is_same_v<outer, decltype(raw_a)>);
CPP
```

咱们用 `decltype(raw_a)` 取出数组的类型。上面的 `static_assert` 通过了，说明咱们写的 `outer` 和 `raw_a` 的类型相同。请您留意，咱们用的是 `-std=c++17`，所以编译器按 C++17 解释两边的 `()`。您要是回到 C17 的 `spiral.c`，就不能从空括号里读出函数不接收参数了。

## 表里要保存带捕获的 lambda 呢

咱们用 `typedef` 和 `using` 给函数指针起了名字，表里放的还是指针。您再看 `using.cpp` 里的另一张表，咱们改用 `std::function` 保存可调用对象：

```cpp
std::function<void(int, const char*)> handlers[2];

handlers[0] = [](int sig, const char* name) { std::printf("lambda handler %d %s\n", sig, name); };
handlers[0](9, "SIGKILL");
```

您看 `handlers[0]` 右边的 `[]`，咱们没有捕获任何变量。在 C++17 里咱们可以把这个 lambda 转成 `sig_handler`，所以您把它赋给 `sig_table[0]` 也能编译。

要是您还想给处理函数配个编号呢？咱们在 `using.cpp` 的 `main` 里试一试。您可以在 `return 0` 前面加上下面几行：

```cpp
int id = 7;
handlers[1] = [id](int sig, const char* name) {
    std::printf("handler %d: %d %s\n", id, sig, name);
};
handlers[1](2, "SIGINT");
```

咱们调用时只传了 `2` 和 `"SIGINT"`，输出里却多了一个 `7`：`handler 7: 2 SIGINT`。您看 `[id]`，它让 lambda 保存了 `id` 的副本。带了捕获以后，咱们就不能再把这个 lambda 转成 `sig_handler` 了。

C++17 要求咱们交给 `std::function` 保存的 lambda 能复制。咱们这里按值捕获的是一个 `int`，所以复制这个 lambda 没问题。<RefLink :id="3" preview="C++17 的 std::function 对保存目标的要求" />

咱们保存这个 lambda 时要不要另外分配内存？您光看 `id` 的大小还判断不了。C++17 草案里的注释鼓励标准库为小对象省去动态分配，却没有给咱们规定一个统一的大小界限。<RefLink :id="3" preview="C++17 对小型可调用对象的存储建议" />

> 您要是在[四个工作线程逐项处理 10 万个小任务的实验](../../ineffective-cpp/case-studies/45-scheduler-slower-than-single.md)里见过平均每个任务约 7 微秒，得留意咱们当时量了哪一段。咱们从提交任务前一直算到工作线程全部退出，而且四个线程更新同一个累加器时还有数据竞争。咱们不能用那组读数比较快慢，也没法从中算出构造一次 `std::function` 花了多久。

## 这些差别提醒了什么

要是您读完 `void (*sig_table[10])(int, const char*)`，还拿不准数组元素的类型，咱们可以故意赋错一次值，让 GCC 把等号两边的类型都报出来。

您把这行声明放进一个 `.c` 文件，给它配个只有 `sig_table[0] = sig_table;` 一句的 `main`。咱们按 C17 编译，报错里 `assignment to` 后面的 `void (*)(int, const char*)` 就是左边 `sig_table[0]` 的类型。

写新代码的时候，函数指针类型咱们用 `using` 起名，从内往外一层一层地起。别写 `char *(*(*a[5])())(char*)` 这样的一行，读的人得转圈，转错了是 bug。

要是您只打算在表里放 `on_int` 和 `on_term`，咱们用 `sig_handler` 就够了。要是您还想把处理函数各自的编号也存在表里，就可以试试上面捕获 `id` 的写法。

## 参考

- Peter van der Linden，[《Expert C Programming: Deep C Secrets》](https://www.informit.com/store/expert-c-programming-deep-c-secrets-9780131774292)，1994 年英文第 1 版，第 3 章 Unscrambling Declarations in C。
- [type alias](https://en.cppreference.com/w/cpp/language/type_alias) 讲的是 `using` 别名，C++11 起，和 `typedef` 等价，可正着写。

::: details 函数声明和可调用对象的原文节选

| 条款 | 原文节选 |
| --- | --- |
| WG14 N2310 §6.7.6.3 ¶14 | The empty list in a function declarator that is not part of a definition of that function specifies that no information about the number or types of the parameters is supplied. |
| C++17 `[dcl.fct]` ¶4 | If the parameter-declaration-clause is empty, the function takes no arguments. |
| C++17 `[func.wrap.func.con]` ¶7 | F shall be CopyConstructible. |
| C++17 `[func.wrap.func.con]` ¶10 | Implementations are encouraged to avoid the use of dynamically allocated memory for small callable objects |

:::

<ReferenceCard title="函数声明与 std::function">
  <ReferenceItem :id="1" title="WG14 N2310（相对 C17 的修订稿）§6.7.6.3 ¶10、14" url="https://www.open-std.org/jtc1/sc22/wg14/www/docs/n2310.pdf" />
  <ReferenceItem :id="2" title="C++17 草案 N4659 [dcl.fct] ¶4" url="https://timsong-cpp.github.io/cppwp/n4659/dcl.fct#4" />
  <ReferenceItem :id="3" title="C++17 草案 N4659 [func.wrap.func.con] ¶7–10" url="https://timsong-cpp.github.io/cppwp/n4659/func.wrap.func.con#7" />
</ReferenceCard>
