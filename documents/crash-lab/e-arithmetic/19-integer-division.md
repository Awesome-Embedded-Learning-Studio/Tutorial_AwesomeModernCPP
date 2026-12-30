---
title: "一条除法，四种死法，外加一个装没事的:整数除法的结局"
description: "INT_MIN / 0、INT_MIN / -1、INT_MIN % -1、INT_MIN % 0 在 Linux x86-64 上都是退出码 136，内核发来 SIGFPE，崩在一条 idiv 指令上，信号代码都是 1，分不出原因。INT_MIN / -1 的商 2 的 31 次方放不进 int，取余也要先算这个商。浮点除以零得 inf 和 nan，退出码 0。除数写成字面量 -1 时 GCC 在 -O0 下就把它改写成取负，程序不崩，结果却是错的 -2147483648。UBSan 两种情况都能报，g++ 与 clang++ 的常规警告都不报。标准在 expr.mul 里把除数为零和商放不下都列为未定义行为。治本是动手之前检查这两个条件。"
chapter: 15
order: 19
difficulty: beginner
platform: host
reading_time_minutes: 11
tags:
  - host
  - cpp-modern
  - beginner
  - 类型安全
  - 基础
prerequisites:
  - "卷一·ch04: 指针基础"
related:
  - "引用计数是原子的，可它护不住两个指针:shared_ptr 的数据竞争"
  - "空指针解引用:崩得最明白的一案"
cpp_standard: [11, 17]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 一条除法，四种死法，外加一个装没事的:整数除法的结局

这一案写过整数除法的您多半中过其中的一种:除数是零，或者被除数是最小值而除数是负一。您手边有 g++ 或者 clang++，再带上 GDB 的话就能看见崩在哪一条指令上。您读完这篇就能认出这几种结局各自来自哪里，知道为什么取余也会跟着死，也知道为什么同一个错误换个写法就不崩了。

## 把它造出来

咱们把四种会出事的除法各写成一条语句，用 `volatile` 挡住编译期的折叠，让除法真的在运行的时候发生。配套代码放在了 `code/volumn_codes/crash-lab/19-integer-division/`，一个模式跑的是一条语句。下面咱们把四条语句抽出来排在了一起，每条前面标上咱们的模式名，源码里它们是各自包在一个 `if` 分支和一行 `printf` 里的:

```cpp
volatile int zero = 0, mone = -1, mn = INT_MIN;

mn / zero;    // div0:    除数是 0
mn / mone;    // minm1:   商放不进 int
mn % mone;    // modm1:   取余也要先算那个放不下的商
mn % zero;    // zeromod: 对 0 取余
```

四种的结局一模一样，咱们拿到的退出码都是 136，程序在除法前面打的 `INT_MIN / 0 ...` 那行标签出来了，除法后面本该打的 `result =` 那一行是一次都没有打出来的。下面咱们把四种模式各跑一次的输出排成了一张表:咱们把调用写在每行开头，中间留着程序自己打的那截标签，退出码标在了行尾:

```text
=== ./crash div0 ===     INT_MIN / 0 ...      exit 136
=== ./crash minm1 ===    INT_MIN / -1 ...     exit 136
=== ./crash modm1 ===    INT_MIN % -1 ...     exit 136
=== ./crash zeromod ===  INT_MIN % 0 ...      exit 136
```

136 折算回来也是 Linux 的那套约定，咱们把它算一下就是 128 加上信号编号。这次拿到的 8 号信号叫 SIGFPE，它的名字叫算术异常。咱们让 GDB 一个一个跑，四次停下的位置都是一条 `idiv` 指令，`idiv` 就是 x86 做整数除法的指令。内核附在信号上的代码四次都是 1，1 在 Linux 里对应的是 `FPE_INTDIV`，意思就是整数除法出错了。

下面贴 `minm1` 那一次的会话，咱们是用 GDB 命令文件跑的。每条命令都会以 `+` 开头回显出来的，紧跟在后一行的就是它的回显。信号行后面 GDB 顺手打出的那一行源码，咱们截去了。源文件的路径缩成了 `.../19-integer-division/`，`#0` 那行 `main` 的参数缩成了 `(...)`，`=>` 那行 GDB 打的函数签名咱们留着没动:

```text
Program received signal SIGFPE, Arithmetic exception.
+p $_siginfo.si_signo
$1 = 8
+p $_siginfo.si_code
$2 = 1
+bt 1
#0  0x0000555555555257 in main (...) at .../19-integer-division/crash.cpp:35
=> 0x555555555257 <main(int, char**)+238>:	idiv   %ecx
```

## 商放不下的那一种

`INT_MIN / 0` 和 `INT_MIN % 0` 的死因好理解，除数是零的除法 CPU 算不出来。`INT_MIN / -1` 的死因藏得深一些，咱们算一遍。`INT_MIN` 等于负的 2 的 31 次方，除以负一之后商应该是正的 2 的 31 次方，可 `int` 能装的正数最大只到 2 的 31 次方减一，这个商就放不进去了。x86 的 `idiv` 指令遇到商溢出，和遇到除数为零的时候一样，触发的都是同一个异常。取余跟着死的原因，咱们也能顺着商和余数的关系推出来:`%` 的余数要拿商算出来，x86 算余数走的也是同一条求商的路，商溢出了 `idiv` 就报错，余数也就根本算不出来了。咱们把普通的一次除法放进同一个程序里做对照，那就是 `fine` 模式跑的 `INT_MAX / 1`，它什么问题都没有。

## 浮点除以零，它不崩

咱们把类型换成浮点数再试一次。`float` 模式跑的是两行除法，头一行的被除数是 1.0、除数是 0.0，第二行咱们的被除数和除数都是 0.0，结局就不一样了:

```text
=== ./crash float ===
1.0 / 0.0 = inf
0.0 / 0.0 = -nan
floating point division by zero does not trap here
exit 0
```

咱们再看浮点数，它走的是另一套规则:零做除数会得到无穷大，零除以零得到的东西连个数都算不上，行话给它起了个名字叫 NaN，进程也就照样往下走了。浮点异常默认是不打开陷阱的，所以 CPU 不会像整数那样把进程停下来。这是另一个话题了，咱们回到整数。

## 同一个错误，换成字面量它就不崩了

咱们把除数从变量改写成了字面量，结局就变了。配套目录里另备了一份 `literal` 程序做对照，被除数仍然是 `volatile` 的 `INT_MIN`，除数咱们一部分写成了变量，一部分写成了 `-1` 这个字面量。咱们用 `-O0` 和 `-O2` 各编了一遍，`-O0` 的意思是不做优化，`-O2` 是常用的优化等级，`./literal 0` 到 `./literal 3` 四种模式的结果排成下表:

```text
                        -O0                    -O2
mn / -1   (字面量)      r = -2147483648        r = -2147483648
mn / mone (变量)        exit 136               exit 136
mn / zero (变量)        exit 136               exit 136
mn % -1   (字面量)      r = 0                   r = 0
```

写成字面量的那两行一次都没有崩，连 `-O0` 下都好好的，可它们的未定义行为并没有消失。咱们看了 `-O0` 下 `mn / -1` 那个分支的汇编，编译器把除法改写成了一条 `neg` 指令，而 `neg` 只干一件事，它干的就叫取负。取负之后 `INT_MIN` 还是原来的那个 `INT_MIN`，因为正的 2 的 31 次方同样放不进 `int`，于是程序打出了一个数学上错误的 `-2147483648`。咱们面对同一个未定义行为，写成变量的时候当场暴毙，写成字面量的时候带着一个错结果继续跑，两种写法里您觉得更难查的是哪一种，您自己心里应该是有数的。

## UBSan 报得出来，编译器不报

咱们开 UBSan 把四种坏结局各跑一遍，UBSan 的全名叫 UndefinedBehaviorSanitizer，程序跑到未定义行为的时候它就会当场报错。四种坏结局在它眼里分成了两种原因，咱们看下面每行开头标咱们的模式名，后面跟 UBSan 报的原话，原话开头标文件名和行列号的前缀咱们去掉了:

```text
div0     runtime error: division by zero
minm1    runtime error: division of -2147483648 by -1 cannot be represented in type 'int'
modm1    runtime error: division of -2147483648 by -1 cannot be represented in type 'int'
zeromod  runtime error: division by zero
```

写成字面量的 `mn / -1` 在 UBSan 下同样被报了出来，报的也是 `cannot be represented` 那句。咱们看到编译器把指令改写了，UBSan 的检查还留在原地。编译器的常规警告咱们也试过，咱们让 g++ 和 clang++ 开着 `-Wall -Wextra`，两家给出来的都是一条没报，clang 的 `-Wdivision-by-zero` 对这套代码也是一条没报，因为咱们把除数留到了运行期才给，编译器是看不见它的。

## 标准怎么说

咱们回到标准，`[expr.mul]` 里写了两句，头一句说除数为零的时候行为未定义，第二句说商放不进结果类型的时候，`/` 和 `%` 的行为都未定义。所以咱们上面的四种死法，再加上字面量那两类不崩的写法，在标准眼里都是同一类的东西，都是没有给过任何承诺的代码，CPU 和编译器怎么做都不算错。它们给的结果只是 x86 和 GCC 的做法，换到了别的架构或者编译器上，就可能是另一副样子了。

## Windows 那一半还没有记录

这一案的 Windows 结局笔者还没有实测过。MSVC 在编译期对常量除以零有自己的报错，运行期的 `INT_MIN / -1` 留下的是什么状态码，笔者没在 MSVC 上验证过，这里也就不贴输出了。

## 治本:动手之前查两个条件

整数除法的两种坏结局，咱们在动手之前都是能用两个条件查出来的。配套的 `fixed.cpp` 的头一种做法把查到的情况交成一个 `std::optional` 的空值，怎么办就交给了调用方。下面咱们贴三种修法的函数本体，源码的注释删过一些:

```cpp
// 修法一:动手之前检查，把坏情况变成一个明确的"没有结果"
std::optional<int> safe_div(int a, int b) {
    if (b == 0 || (a == INT_MIN && b == -1)) return std::nullopt;
    return a / b;
}

// 修法二:换一个装得下商的类型
std::optional<long long> safe_div_wide(int a, int b) {
    if (b == 0) return std::nullopt;
    return static_cast<long long>(a) / b;
}

// 修法三:取余的场景，INT_MIN % -1 的数学结果就是 0
int safe_mod(int a, int b) {
    if (a == INT_MIN && b == -1) return 0;
    return a % b;  // 调用方保证 b 不为 0
}
```

```text
fix 1: INT_MIN / -1 -> no value
fix 1: INT_MIN / 0 -> no value
fix 1: 7 / 2 -> 3
fix 2: INT_MIN / -1 in wide type -> 2147483648
fix 3: INT_MIN % -1 -> 0
fix 3: INT_MIN % 7 -> -2
no division reached the CPU unguarded, exit code will be 0
```

第二种做法把商放进了更宽的类型，更宽的 `long long` 装得下 2 的 31 次方，代价是调用方得接受一个更宽的结果。第三种做法针对取余的场合，`INT_MIN % -1` 的数学答案就是 0，直接把 0 写出来就行了，至于除数是不是零的问题，那是调用方要保证的。三种做法都没让没检查过的除法碰到 CPU，这才是咱们要的。原来那样的写法什么时候还能用? 除数来自一个范围已知的常量或者循环下标，而且您能证明它既不是零，被除数也不会是 `INT_MIN` 而除数正好是 -1，那样的场合写一行注释说明理由就够了。

配套目录 `code/volumn_codes/crash-lab/19-integer-division/` 构建出来的 `crash` 接受一个命令行参数选模式，不带参数的时候跑 `div0`，您构建好以后把 `div0`、`minm1`、`modm1`、`zeromod`、`float` 和 `fine` 六种各跑一遍。[下一案](20-shift-overflow.md)还是算术，移位数写成了类型宽度，同一段移位，三个编译配置给出三个答案。

## 参考

- [C++ 标准草案的 `[expr.mul]`](https://eel.is/c++draft/expr.mul)
- [UndefinedBehaviorSanitizer](https://clang.llvm.org/docs/UndefinedBehaviorSanitizer.html)
