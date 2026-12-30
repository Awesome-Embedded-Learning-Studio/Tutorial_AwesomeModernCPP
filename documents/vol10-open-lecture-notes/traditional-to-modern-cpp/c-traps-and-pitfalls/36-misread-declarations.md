---
title: "指针对普通变量：同一行声明的 a 占 8 字节，b 只占 4 字节"
description: "把 int* a, b、char* p 指向字面量、const int* 和 int* const 各写一个最小例子。b 的 sizeof 是 4，*b 编不过。字面量那一行 C17 连 -pedantic-errors 都放行，C++11 档在 -pedantic-errors 下报错。"
chapter: 17
order: 36
difficulty: intermediate
platform: host
reading_time_minutes: 7
tags:
  - host
  - cpp-modern
  - intermediate
  - 类型安全
prerequisites:
  - "卷一·ch04: 指针基础"
related:
  - "const 限制谁：从指针到成员函数，十个点，六个编不过"
cpp_standard: [11, 17]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 指针对普通变量：同一行声明的 a 占 8 字节，b 只占 4 字节

这一篇是重读经典 C 系列的第三十六案，写给把 `int* a, b` 读成两个指针的您。星号贴着类型写的时候，眼睛容易把它当成类型的一部分，可在这里星号只属于紧跟在它后面的名字。咱们给几个容易读错的声明各配一个小例子，看运行结果和诊断能不能印证您的读法。第二十案讨论了 `const` 限制谁，从指针到成员函数一共看了十个点。这里咱们只看声明的读法。

## 怎么做这个实验

配套代码放在了 `code/volumn_codes/traditional-to-modern-cpp/36-misread-declarations/`，咱们用六个文件分别检查不同的声明。`run.sh` 用 GCC 16.2.1 编译并运行了 `c01_pair.c`，又把 `c02_star.c`、`c04_value.c`、`c05_pointer.c` 交给 C17 和 C++17 两档做了语法检查，您在输出里能看到各自的第一句诊断。字符串字面量的例子用的是 C17 和 C++11，类型则由 C++17 的 `static_assert` 核对。

## 逗号后面的名字不带星号

咱们在 `c01_pair.c` 的同一行里声明了两个变量：

```c
int x = 5;
int *a = &x, b = 9;
printf("*a=%d b=%d sizes=%zu,%zu\n", *a, b, sizeof a, sizeof b);
```

您在 C17 和 C++17 两档下看到的输出相同：

```text
*a=5 b=9 sizes=8,4
```

咱们读到的 `a` 是个占 8 字节的指针，而 `b` 是个占 4 字节的 `int`。星号只修饰了 `a`，逗号后面的 `b` 和它无关。如果 `b` 也是同类型的指针，`sizes` 显示的就该是 8,8 了。

要是把两个变量都当成指针用呢？咱们在 `c02_star.c` 里试着给后一个也加上星号：

```c
int read_b(void) {
    int *a, b = 9;
    (void)sizeof a;
    return *b;
}
```

咱们在两档下都得到了同一句诊断：

```text
error: invalid type argument of unary '*' (have 'int')
```

`*b` 编不过的原因就在诊断末尾：咱们给解引用运算符传了一个整数 `b`。在 `c06_types.cpp` 里还有两行核对类型的静态断言：

```cpp
int *a, b;
static_assert(std::is_same_v<decltype(a), int*>);
static_assert(std::is_same_v<decltype(b), int>);
```

咱们用 C++17 编译时两个断言都通过了，`decltype` 读到的 `b` 确实是 `int`。

您也可以顺着 C 声明的读法把名字放进表达式里试试。`*a` 的类型是 `int`，所以 `a` 是指向 `int` 的指针，而 `b` 本身就是 `int`。您沿着声明里的逗号分开读就知道星号该跟谁配对了。

## 字面量能交给 char* 吗

咱们在 `c03_text.c` 里只写了一行：

```c
char* p = "x";
```

咱们在 C17 档加了 `-pedantic-errors` 也没收到警告。C 语言里普通字符串字面量的类型是 `char` 数组，用它初始化 `char*` 并不会丢掉原有的类型限定符。不过您要是通过 `p` 改写字面量的内容，程序就有了未定义行为。

咱们换到 C++11 档后，带 `-pedantic-errors` 的编译命令却报了错：

```text
c03_text.c                c++11   error: ISO C++ forbids converting a string constant to 'char*' [-Wwrite-strings]
```

C++ 的普通字符串字面量是 `const char` 数组。早期的 C++ 为了兼容 C 而允许把它隐式转换为 `char*`，C++11 取消了这个例外。您可以再看 `c06_types.cpp` 里的一个断言：

```cpp
static_assert(std::is_same_v<decltype("x"), const char (&)[2]>);
```

咱们在 C++17 档验证了这个断言。`"x"` 是数组类型的左值，所以 `decltype` 得到的是引用。您顺着括号里的 `&` 往右读，引用的是整个数组。数组里的两个元素都是 `const char`，开头放的是字符 `x`，末尾放的是 `\0`。把它读成指针就漏掉了数组的长度信息。

## const 的两个位置

咱们在 `c04_value.c` 里把 const 放到了星号左边：

```c
void write_value(int* x) {
    const int* p = x;
    *p = 7;
}
```

咱们用 C17 和 C++17 都没编过，两边的诊断只差一个空格：

```text
c04_value.c               c17     error: assignment of read-only location '*p'
c04_value.c               c++17   error: assignment of read-only location '* p'
```

写在星号左边的 `const` 限制了您通过指针访问的 `int`，所以 `*p` 只能读，而 `p` 仍能改指向。

您再看 `c05_pointer.c` 里挪到了星号右边的 const：

```c
void redirect(int* x, int* y) {
    int* const p = x;
    p = y;
    (void)p;
}
```

您可以对照两档的输出，报错的文字完全相同：

```text
c05_pointer.c             c17     error: assignment of read-only variable 'p'
```

`p` 自己成了只读变量，您一改指向就会收到报错，`*p` 倒是能写。对照两句诊断里的只读位置和只读变量，咱们就能分清 `const` 限制了谁。

## 一张表

| 写法 | 限制的是谁 | 编不过或者放行的那一句 |
|---|---|---|
| `int* a, b` | b 不是指针 | `*b`：invalid type argument of unary '*' |
| `char* p = "x"` | C17 放行，C++11 严格档不让转 | ISO C++ forbids converting a string constant |
| `const int* p` | 指向的 int 只读 | assignment of read-only location '*p' |
| `int* const p` | p 自己只读 | assignment of read-only variable 'p' |

## 这些差别提醒了什么

::: warning
您在同一行里声明多个变量时，星号只跟着对应的名字。`int* a, b` 里的 `b` 是普通 `int`。如果您要声明两个指针，分两行写就不容易漏掉各自的星号。
:::

给 C++ 代码接 C 库的时候，只读字符串的接口可以用 `const char*`。如果您确实要改内容，咱们可以写 `char text[] = "x"`，把可写的数组交给需要改写字符的 C 函数。您还可以对照[从指针到成员函数，`const` 限制谁](../expert-c-programming/20-const-who-it-restricts.md)里的例子。

## 参考

- [cppreference：C 的字符串字面量](https://cppreference.cn/c/language/string_literal)
- [cppreference：C++ 字符串字面量的类型](https://cppreference.cn/cpp/language/string_literal)
- [cppreference：指针的声明与 const](https://cppreference.cn/cpp/language/pointer)
