---
title: "INT_MAX 加一，编译器说它更大：有符号溢出让优化器说胡话"
description: "INT_MAX + 1 是未定义行为，g++ 和 clang++ 都打出 -2147483648，看着像环绕，可那是碰巧。-Wall 零警告。优化器拿“有符号数不溢出”做推理，x + 1 > x 折成常量 true，连 -O0 都折。UBSan 报 signed integer overflow。治本是无符号或 __builtin_add_overflow。"
chapter: 15
order: 21
difficulty: intermediate
platform: host
reading_time_minutes: 13
tags:
  - host
  - cpp-modern
  - intermediate
  - 内存安全
  - 调试
prerequisites:
  - "卷一·ch04: 指针基础"
related:
  - "移位数写成了类型宽度：同一段移位，三个编译配置给出三个答案"
  - "消毒器都抓不到的那一个:严格别名"
cpp_standard: [11, 17]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# INT_MAX 加一，编译器说它更大：有符号溢出让优化器说胡话

## 写给谁看的

这一案咱们看的是 `INT_MAX` 加 1 和 `INT_MIN` 减 1，就两行 `printf` 的调用。您多半见过它跑出来的样子，最大的正数加了 1 就绕回头去，变成最小的负数，最小的负数减了 1 又翻回最大的正数。看多了，您也许就当这是 C++ 答应过的行为。其实标准把有符号溢出定成了未定义行为，环绕值不过是咱们这套编译器碰巧给出的结果，换了编译器就未必还是这个数。未定义也不等于说输出就随机了，编译器反而可以拿“有符号数不溢出”当成它的前提往下推，推出的东西就可能和您在源代码里写的对不上，比如 `x + 1 > x` 这样的判断，在数学上它是永远成立的，编译器也就敢把它折成常量了。读完了全文，您就能说清环绕为什么算不上保证，也能说出优化器拿它推理的时候会推出什么，真碰上了还知道该怎么改。

## 怎么走到这一步

咱们把复现的现场摆在 `crash.cpp` 里，下面贴的是它的要紧部分，开头的 8 行注释和一个空行就省掉了。

```cpp
#include <climits>
#include <cstdio>

int main() {
    int x = INT_MAX;
    std::printf("INT_MAX + 1 = %d\n", x + 1);
    int y = INT_MIN;
    std::printf("INT_MIN - 1 = %d\n", y - 1);
    return 0;
}
```

咱们拿 `g++ -O0`、`g++ -O2`、`clang++ -O2` 三个配置各跑了一遍，g++ 和 clang++ 是两家不同的编译器，拿到的输出完全相同，就下面的两行。

```text
INT_MAX + 1 = -2147483648
INT_MIN - 1 = 2147483647
```

三个配置的输出看着也都像环绕，咱们编出来跑完都是一样的，退出码全都落在了 0。零警告是另外单独做的一组检查，咱们拿 `-Wall -Wextra` 把 `crash.cpp` 又编了一遍，冒出来的警告一条也没有。

## probe：编译器说 INT_MAX + 1 比 INT_MAX 大

咱们写了这么一个 probe，存成了仓库里的 probe.cpp，用 g++ 在 `-O0` 和 `-O2` 下各编了一遍，核心的函数就一行 `int f(int x) { return x + 1 > x; }`，它想问的其实是，一个数加了一以后，是不是就比它自己大了？您在数学课上的答案当然是大，可 `int` 的宽度是有限的，真把 `INT_MAX` 塞进去的话会怎么样，咱们让编译器自己来答。整个 probe 的源码就这么几行，原来的八行注释头咱们省掉了，剩下的您可以直接复制过去自己跑：

```cpp
#include <climits>
#include <cstdio>

int f(int x) { return x + 1 > x; }

int main() {
    int big = INT_MAX;
    std::printf("f(INT_MAX) = %d\n", f(big));
    std::printf("(int)(INT_MAX + 1) = %d\n", big + 1);
    std::printf("(INT_MAX + 1) > INT_MAX ? %d\n", (big + 1) > big);
    return 0;
}
```

咱们把 g++ 在 `-O0` 和 `-O2` 下编出来的两份程序各跑了一遍，两边的输出一字不差，就是下面您看到的三行：

```text
f(INT_MAX) = 1
(int)(INT_MAX + 1) = -2147483648
(INT_MAX + 1) > INT_MAX ? 1
```

三行的答案彼此就对不上了，咱们挨个看。第一行是 `f` 的回答，它的答案是 1，也就是说在 `f` 的眼里，`INT_MAX` 加了一以后确实变得更大。第二行偏偏唱反调，咱们直接算 `big + 1`，拿到的却是个负数 `-2147483648`，数学上明明更大的那个数，`int` 装不下了，真算出来的结果恰好是它能表示的最小值。第三行却又给了个 1，`(INT_MAX + 1) > INT_MAX` 的判断又是成立的，和第一行倒是站到了同一边。同一个 `main` 里就这么几行，`f` 给的答案对不上直接算出来的数，比较给的判断又和 `f` 一致，编译器的两套算法就这么当着您的面打起架来了。

`f` 的汇编咱们翻出来了，下面贴的是 g++ 在 `-O2` 下出的，去掉函数名那行的话就剩两行指令了：

```text
_Z1fi:
	movl	$1, %eax
	ret
```

编译器把 `x + 1 > x` 当恒真折叠了，连参数也没存就直接把答案定了，咱们看到的返回值就是一个写死的 1。g++ `-O0` 下的汇编可就长一些了：

```text
_Z1fi:
	pushq	%rbp
	movq	%rsp, %rbp
	movl	%edi, -4(%rbp)
	movl	$1, %eax
	popq	%rbp
	ret
```

咱们看到它存完参数就直接 `movl $1, %eax` 了，压根就没算咱们写的 `x + 1 > x`。

这和您印象里 `-O0` 不做优化的说法可不太一样。常量折叠是编译器前端做的，而前端是编译器里管词法语法语义分析的前半段，和您开到哪一级优化无关，所以 `-O0` 下也照样折了。

main 里的 `(big + 1) > big` 和 `(int)(big + 1)` 那两行摆在一起，蹊跷就出来了。`(big + 1) > big` 这一行的比较，就算您把优化全关掉，编译器也没真的去比，printf 拿到的参数已经是写死的常量，那段比较代码也就压根没执行了。可紧挨着的 `(int)(big + 1)` 还在运行时算，程序从栈上把 big 取了回来又加上一，咱们拿到的就是 -2147483648。

编译器敢这么定，底气写在标准里：有符号整数的溢出是未定义行为，所以它就认定这事不会发生。只要 `big + 1` 不溢出的话，咱们在数学上就能断言 `(big + 1) > big` 恒真，把它折成常量就是顺着编译器自己的假设在推理。可您偏偏把 INT_MAX 喂了进去，这一加就加进了未定义行为里，折叠的前提当场就空了。麻烦的根子就出在这里。未定义行为给编译器的是一张许可证，它拿到手就能按着不会发生的假设来推理，这可比单纯跑出个错值难对付多了，推出来的结果会和同一行代码里的另一个算法拧着来。

## UBSan 能抓，编译器警告抓不到

咱们拿 `-Wall -Wextra` 去编 crash.cpp，g++ 和 clang++ 两家都编了，`-O0` 和 `-O2` 两档也都各自跑了一遍，拿到的全是零警告。咱们又把 `-Wstrict-overflow=5` 这个让编译器对有符号溢出的假设更严格的警告开关加进了两家的两档配置，再各编了一遍，编译器倒是一声不吭，全开的时候也还是零警告。这里的道理不难，溢出走的是变量 x 和 y，编译器手里没有它能折叠的常量，所以 `-Woverflow` 管不到变量运算。报的只有字面量直算：您拿 `int` 直接算 `2147483647 + 1`，g++ 当场就给您报 `warning: integer overflow in expression of type 'int' results in '-2147483648' [-Woverflow]`，clang++ 那边报的是 `[-Winteger-overflow]`。

咱们拿 `g++ -O0 -g -fsanitize=undefined` 编出一份带检查的程序，一跑就抓到了溢出。报错里的行号是源文件 crash.cpp 的，上面贴的代码块省了开头 8 行注释和一个空行，您对着数的时候要把这几行加回去。咱们看到的 15 是行号，冒号后面的 16 才是列号，报的就是出错的那一列：

```text
crash.cpp:15:16: runtime error: signed integer overflow: 2147483647 + 1 cannot be represented in type 'int'
crash.cpp:17:16: runtime error: signed integer overflow: -2147483648 - 1 cannot be represented in type 'int'
```

变量之间的运算它也看得见，因为 UBSan 在运行时给有符号加法插了检查，算完了就看结果对不对，不对了就报。默认的 recover 模式报了接着跑，所以退出码是 0，您在编译时加上 `-fno-sanitize-recover=undefined`，第一条报完了就停，此时的退出码才是 1。

## 标准怎么说的

N4659 是 C++17 的最终草案，它在讲表达式的部分写下了这样的句子：`If during the evaluation of an expression, the result is not mathematically defined or not in the range of representable values for its type, the behavior is undefined.` 翻成咱们的话，表达式的结果在数学上没有定义，或者超出了它的类型能表示的范围，行为就是未定义的，而标准对咱们没有任何承诺。

无符号那边可就完全是另一套规则了，N4659 在 [basic.fundamental] 里写下了 `Unsigned integers shall obey the laws of arithmetic modulo 2^n where n is the number of bits in the value representation of that particular size of integer.`，意思是 unsigned 整数服从模 2^n 的算术，n 是这个宽度的整数里值表示的位数，所以无符号溢出是定义好的环绕，您接着往上数，数到头了它就回到 0 重新数。

两句话的差别，咱们放在对溢出的处置上看，有符号溢出交给了未定义行为，无符号溢出是定义好的模运算环绕。编译器敢拿有符号数不会溢出的前提往下推，所以它把 `x + 1 > x` 直接折成了 true，而无符号它就不敢折了，因为您把 f 的参数 `x` 换成 unsigned 类型、设成 `UINT_MAX` 之后，`x + 1 > x` 真的就是 false。

## 修法：要环绕用 unsigned，要检测用 `__builtin_add_overflow`

咱们把修好的写法贴在下面，它就是仓库里 fixed.cpp 的主干，注释头和 include 的几行没贴进来，完整的源码放在了 code/volumn_codes/crash-lab/21-signed-overflow/，三个源文件和一份 CMakeLists.txt 也都放在了里面。

```cpp
int main() {
    int x = std::numeric_limits<int>::max();
    int r = 0;
    if (__builtin_add_overflow(x, 1, &r)) {
        std::printf("INT_MAX + 1 overflows, builtin wrote %d into r, do not use it\n", r);
    }
    unsigned u = std::numeric_limits<unsigned>::max();
    std::printf("UINT_MAX + 1 = %u (defined, wraps)\n", u + 1);
    return 0;
}
```

要的是环绕，您就把类型换成 unsigned，`UINT_MAX` 加 1 等于 0 是标准定义好的结果，您的程序也就照常往下跑了。

要的是当场察觉溢出，那您就用 `__builtin_add_overflow`，咱们把原值、加数和接收结果的指针传给它，而它在无限精度下把加法算完，真溢出了就返回 true。g++ 和 clang++ 都内置了它，咱们两边都编了一遍，给的都是零警告。GCC 文档的 Integer Overflow Builtins 一节还说了，行为是完全有定义的，溢出发生时它照样会把无限精度的结果按目标类型转换，再把得到的环绕值写进第三个参数。所以您得看了返回值再去动 `r`，它返回 true 就说明溢出真的发生了，这时 `r` 里存的是环绕后的值，您不能把它当成正确的和继续算。

咱们实际跑出来的输出是这样的：

```text
INT_MAX + 1 overflows, builtin wrote -2147483648 into r, do not use it
UINT_MAX + 1 = 0 (defined, wraps)
```

## 这一案带走了什么

咱们写这段代码的时候谁也没想到 `int` 会满，手边没有现成的检查，编译器也没有拦您，开了 `-Wall` 也不吭一声。可这也怪不到咱们头上，有符号溢出本来就是标准没有给过任何保证的地方，编译器和警告开关也就没有拦您的义务。

您在这一案里容易犯的错，是以为 `INT_MAX + 1` 得 `INT_MIN` 是有保证的环绕。不过这个环绕没有任何保证，您换一个编译器，答案就未必还是这个数了，这是标准没担保过的事。咱们在修法节把两条路各试了一遍，用的就是仓库里的 fixed.cpp，您往下动手的时候照着它来就好。

## 参考

- [Arithmetic operators](https://en.cppreference.com/w/cpp/language/operator_arithmetic)，cppreference 的算术运算符页面，写明了有符号整数溢出是未定义行为，`unsigned` 的环绕也有说明。
- [N4659 的 [expr] 一节](https://timsong-cpp.github.io/cppwp/n4659/expr)，C++17 标准草案的表达式部分，有符号运算结果超出可表示范围就算未定义行为，出处就在这里。
- [Integer Overflow Builtins](https://gcc.gnu.org/onlinedocs/gcc/Integer-Overflow-Builtins.html)，GCC 手册里讲 `__builtin_add_overflow` 这类函数的页面，咱们用来检测溢出的写法就出自这里。
