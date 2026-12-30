---
title: "词法切分对表达式分组：a+++b 得到 9，少一对括号让 1 变成 0"
description: "把 a+++b、x/*p、- -i、a=b//c 和 flags & mask == 4 交给 GCC 16.2.1 的 C17 与 C++17 档。两边的词符切分和输出一字不差，a+++b 切成 a++ 加 b 得 9，x/*p 少一个空格就成了不闭合的注释，flags & mask == 4 按 flags & (mask == 4) 算出 0 并带 -Wparentheses 警告。"
chapter: 17
order: 35
difficulty: intermediate
platform: host
reading_time_minutes: 7
tags:
  - host
  - cpp-modern
  - intermediate
  - 基础
prerequisites:
  - "卷一·ch04: 指针基础"
related:
  - "从左结合对调用顺序：2 个实参，GCC 打出 GF，Clang 打出 FG"
cpp_standard: [17]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 词法切分对表达式分组：a+++b 得到 9，少一对括号让 1 变成 0

这一篇是重读经典 C 系列的第三十五案，写给接过别人的老代码、看到 `a+++b` 这类连排符号心里打鼓的您。编译器看到的符号，是照您以为的那样分开的吗？咱们把几个例子交给 C 和 C++ 各跑一遍，看看编译器怎样切词、又怎样给切出来的词分组。《C 陷阱与缺陷》开头讲的词法陷阱，说的就是这一类麻烦。

## 怎么做这个实验

配套代码放在了 `code/volumn_codes/traditional-to-modern-cpp/35-lexer-precedence-traps/`。咱们在 `c01_tokens.c` 里放了四个例子，在 `c02_comment.c` 里去掉了除号旁的空格，又在 `c03_mask.c` 里改了位与和判等的分组。您在目录里跑 `./run.sh`，用的编译器是 GCC 16.2.1。每个文件都按 C17 和 C++17 各编了一遍，编不过的只贴第一句诊断，编得过的就运行给您看。咱们还给 Clang 23.1.7 加了 `-Xclang -dump-tokens`，请它列出切出来的最小单位。英文资料里的 token 指的就是词符。

## a+++b 切成了什么

咱们从 `c01_tokens.c` 里挑出和切分有关的几行：

```c
int a = 2, b = 7, i = 4, x = 12, divisor = 3;
int* p = &divisor;
int sum = a+++b;
int neg = - -i;
printf("sum=%d a=%d b=%d neg=%d i=%d quotient=%d\n", sum, a, b, neg, i, x / *p);
a=b//c
;
printf("assigned=%d\n", a);
```

请您按配套源文件的行号找第 7 行、第 8 行和第 10、11 行。它们分别给 `sum` 和 `neg` 设了初值，又给 `a` 赋了值。咱们对着这几句读一遍 Clang 列出的词符：

```text
int sum = a ++ + b ; int neg = - - i ; a = b ;
```

您看，`a+++b` 切成了 `a ++ + b`。开头的两个加号合在一起就能构成 `++`，剩下的第三个加号才单独成了 `+`。这就是翻译阶段第 3 步所说的最长匹配，通常取当前位置能构成预处理词符的最长序列。咱们在词符里找不到 `//c`，因为注释在这个阶段已经换成了空白，所以赋值语句只剩 `a = b` 和一个分号。C17 和 C++17 两档打出来的词符串一字不差。

咱们再对照运行结果看编译器的切法。两种语言给出的数值相同：

```text
sum=9 a=3 b=7 neg=4 i=4 quotient=4
assigned=7
```

`sum` 的值是 9，咱们用 `a++` 取到了自增前的 2，加上 `b` 的 7 正好是 9，而 `a` 已经增到了 3。如果您想写的是 `a + (++b)`，就得让空格或者括号把自增的位置标清楚。

咱们再看 `neg` 的值为什么是 4。`- -i` 对 `i` 连取了两次相反数，负负得正而且没有改动变量，所以 `i` 仍是 4。中间的空格把两个负号隔开了，否则就写成了自减运算符 `--`。`quotient` 的值也是 4，不过它来自 `x / *p`，也就是 12 除以 `p` 指着的 3。

## 丢一个空格，除号变注释

咱们在 `c02_comment.c` 里只留了一行除法：

```c
int divide(int x, int* p) { return x/*p; }
```

如果您把 `x` 和 `*p` 之间的除号写得紧挨着星号，`/*` 就成了注释的开头。编译器读到文件末尾也没找到配对的结束符。咱们在两种语言里都收到了同一句报错：

```text
error: unterminated comment
```

您再看 `x / *p` 中间的空格。它把斜杠和星号隔开了，编译器读到的才是除法和解引用。

## 判等和位与，谁结合得更紧

咱们在 `c03_mask.c` 里给同一个判断写了两个版本：

```c
int flags = 4, mask = 4;
printf("plain=%d grouped=%d\n", flags & mask == 4, (flags & mask) == 4);
```

咱们用 gcc 和 g++ 编译时都收到了同一句警告：

```text
warning: suggest parentheses around comparison in operand of '&' [-Wparentheses]
```

这句警告提到了括号。咱们把位与括起来以后，您看 `grouped` 和原来的 `plain` 还一样吗？两档的输出相同：

```text
plain=0 grouped=1
```

您在 C 运算符表里能看到判等号比位与结合得更紧，C++17 档的警告和输出也印证了 C++ 的排法相同。咱们回到 `plain` 用的 `flags & mask == 4`，它的分组是 `flags & (mask == 4)`。`mask == 4` 的结果是 1，所以 `4 & 1` 算出来是 0。

您再按 `grouped` 的写法算一遍。加了括号的 `(flags & mask) == 4` 要用位与的结果去判等，`4 & 4` 的结果是 4，再和 4 判等就得到了 1。下回读到老代码里的 `if (x & MASK == 0)`，您也可以查查位与的两个操作数。要比较的是位与的结果，您就得写成 `(x & MASK) == 0`。

## 一张表

| 写法 | 实际的切法或判决 | 本机结果 |
|---|---|---|
| `a+++b` | `a ++ + b` | sum=9，a 走到 3 |
| `- -i` | 两个一元负号 | neg=4 |
| `x / *p` | 除号和取内容分开 | quotient=4 |
| `x/*p` | `/*` 当成注释开头 | error: unterminated comment |
| `a=b//c` | `a = b` 加注释 | assigned=7 |
| `flags & mask == 4` | `flags & (mask == 4)` | 0，带 -Wparentheses 警告 |
| `(flags & mask) == 4` | 用位与的结果去判等 | 1 |

## 这些差别提醒了什么

::: warning
`a+++b` 在今天的 C17 和 C++17 里都编得过，可它交出来的是 `a++` 加 `b`。您要表达的若是别的关系，不妨用空格和括号标出您想要的分组，别指望读代码的人按您的意思切。
:::

遇到连在一起的符号，您可以像脚本那样让 Clang 列出词符。如果切出来的词符正合您的意思，可算出来的答案仍然不对，不妨再把表达式的分组用括号写出来。至于表达式的分组和函数的调用顺序有什么关系，咱们在[结合方向与调用次序的对照实验](41-associativity-evaluation-order.md)里改用两个函数的返回值做实参。您可以从它们印出的字母看出哪一个调用在前。

## 参考

- [cppreference：翻译阶段的第 3 步和最长匹配](https://cppreference.cn/cpp/language/translation_phases)
- [cppreference：C 运算符的结合顺序表](https://cppreference.cn/c/language/operator_precedence)
