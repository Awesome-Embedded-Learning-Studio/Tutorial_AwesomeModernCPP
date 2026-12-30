---
title: "一千万次操作，虚函数和模板加 switch 各花了多少时间"
description: "咱们给两段循环喂相同的操作序列，核对计算结果，再看换成周期输入后，为什么不能拿两次耗时的差值当成虚调用的开销。"
chapter: 16
order: 25
difficulty: intermediate
platform: host
reading_time_minutes: 8
tags:
  - host
  - cpp-modern
  - intermediate
  - 模板
  - 优化
prerequisites:
  - "卷一·ch04: 指针基础"
related:
  - "到处加 inline，编译时间翻了一倍：头文件里的函数体每个 TU 都要编一遍"
cpp_standard: [17]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 一千万次操作，虚函数和模板加 switch 各花了多少时间

咱们把加 3、乘 2、跟 7 做按位异或分别记作 0、1、2。每步的结果都存进 `s`，下一步就接着 `s` 的值往下算。您拿 `0, 1, 2` 试试，从 0 开始加 3 再乘 2 得到的是 6，最后算的 `6 ^ 7` 正好等于 1。

如果咱们原来是通过基类指针调虚函数来选操作的，换成模板加 `switch` 能省多少时间呢？笔者在本机跑了一千万次，随机选操作时省了将近 40 毫秒。把输入换成刚才的 `0, 1, 2` 反复循环，操作的总次数没变，两版就只差 1 毫秒左右了。

## 第 104 次操作，乘法已经溢出了

笔者起初拿 `int` 存 `s`，编译两版程序时都开了 `-Wall -Wextra`，编译器没给出溢出的警告。后来笔者给编译命令加上了 `-fsanitize=undefined -fno-sanitize-recover=undefined`，用 GCC 的 UBSan 在运行时检查未定义行为，两版都停在了乘法上：

```text
runtime error: signed integer overflow: 1902007547 * 2 cannot be represented in type 'int'
```

咱们用 `std::mt19937 rng(1)` 生成伪随机数，每次拿 `rng() % 3u` 的结果当操作编号。笔者用 64 位无符号整数另算了一遍，第 104 步要做的正好是 `1902007547 * 2`。结果是 3804015094，已经超过了本机 32 位 `int` 的上限 2147483647。

::: warning 只改接收结果的变量，乘法仍然可能溢出
如果您写的是 `std::uint32_t s = x * 2`，而 `x` 还是 `int`，做乘法时用的也还是 `int`。等到给 `s` 赋值的时候，上面的乘法早就触发了未定义行为。咱们没法拿旧程序的耗时作比较。<RefLink :id="1" preview="C++17 草案：表达式结果超出类型能表示的范围" />
:::

这回咱们明确按模 2³² 运算，每步只保留结果的低 32 位。笔者在两版共用的头文件里写了 `using Word = std::uint32_t`，把 `s` 改成了 `Word`。负责计算的函数 `apply` 也用 `Word` 接收参数和返回结果，乘法改成了 `x * 2u`。<RefLink :id="2" preview="C++17 草案：无符号整数的模运算" />

## 两版循环怎么选操作

您可以在仓库的 `code/volumn_codes/ineffective-cpp/25-virtual-vs-template-dispatch/` 目录里找到配套代码。咱们从 `ineffective.cpp` 里摘出下面的循环，`seq` 里放的是操作编号，`ops` 里依次放着指向加法、乘法和异或对象的三个 `const Op*`：

```cpp
Word s = 0;
for (Word which : seq) {
    s = ops[which]->apply(s);
}
```

咱们在 `Op` 里把 `apply` 声明成了纯虚函数。假如读到的编号是 1，`ops[1]` 指向的对象是 `Mul`，所以程序调用的是 `Mul::apply`。您看循环本身，里面连 `Mul` 的名字都没出现。<RefLink :id="3" preview="C++17 草案：虚函数调用按对象的动态类型选择实现" />

到了 `fixed.cpp` 里，咱们让三个类各自提供普通的成员函数，不再继承 `Op` 了。您写下 `run(Add{}, Mul{}, Xor{}, seq)`，编译器就知道 `a`、`b`、`c` 各是什么类型了：

```cpp
template <class A, class B, class C>
Word run(A a, B b, C c, const Sequence& seq)
{
    Word s = 0;
    for (Word which : seq) {
        switch (which) {
            case 0: s = a.apply(s); break;
            case 1: s = b.apply(s); break;
            default: s = c.apply(s); break;
        }
    }
    return s;
}
```

咱们在编译时就知道 `b.apply` 做的是乘法了。不过究竟哪一步做乘法，还得看程序运行时读到的 `which` 是不是 1。<RefLink :id="4" preview="C++17 草案：switch 按条件值选择语句" />

这里咱们只生成 0、1、2，所以 `default` 只处理 2。如果您改成从文件里读操作编号，别忘了检查范围。比如读到了 3，虚函数版的 `ops[3]` 就越界了，而模板版会把 3 当成异或的编号。

## 用同一批输入跑五轮

咱们把生成输入和计时的代码放在了 `benchmark.hpp` 里。您看计时函数 `measure` 里的 `run(seq)`，怎么只传了一个参数？这里的 `run` 是 `measure` 的最后一个参数，接收的是两版程序各自传进来的回调。

您再看两个 `main` 传给 `benchmark` 的 lambda。虚函数版把查 `ops` 表的循环直接写在了回调里。到了模板版，咱们才在回调里补上三个操作对象，调用前面的四参数模板 `run(Add{}, Mul{}, Xor{}, seq)`。

等一千万个编号都准备好了，咱们再用两次 `std::chrono::steady_clock::now()` 量中间那次 `run(seq)` 花了多久。读编号、选择操作和计算的时间都包括在内，生成序列、打印和核对结果的时间就不算了。

笔者用的是 Intel Core i7-13700H，在 WSL2 的 x86-64 Linux 环境里用 GCC 16.2.1 编译。您在配套代码目录里用 Bash 执行下面的命令就行。咱们用 `taskset` 让两个程序都在逻辑 CPU 0 上跑，如果您的环境不允许用 0，换成允许使用的同一个编号就好。

```bash
set -eu
v=$(mktemp /tmp/dispatch25-virtual-XXXXXXXX)
t=$(mktemp /tmp/dispatch25-switch-XXXXXXXX)
TIMEFORMAT='%3R s'
for i in 1 2 3 4 5
do
    time g++ -std=c++17 -Wall -Wextra -O2 ineffective.cpp -o "$v"
    time g++ -std=c++17 -Wall -Wextra -O2 fixed.cpp -o "$t"
done
stat -c '%n %s' "$v" "$t"
for i in 1 2 3 4 5
do
    taskset -c 0 "$v"
    taskset -c 0 "$t"
done
```

咱们看第一轮的输出。`random` 就是前面用种子 1 生成的序列，`periodic` 用的是下标除以 3 的余数（`i % 3u`），而 `add_only` 里全是 0。三组输入的 `s` 都从 0 重新算起。

```text
virtual random: 62316 us, s=4233132378
virtual periodic: 6316 us, s=4294967294
virtual add_only: 3902 us, s=30000000
template+switch random: 23688 us, s=4233132378
template+switch periodic: 4023 us, s=4294967294
template+switch add_only: 3053 us, s=30000000
```

您可以拿最后一组验算，加了一千万次 3，结果正好是 30000000。另两组笔者用 64 位无符号整数计算，每步都拿计算的结果对 4294967296 取余，算出的期望值也写进了配套代码。只要有一组的 `s` 对不上，程序就会打印出它原本期望的值并返回 1。

咱们把同一版程序在同一组输入下的五次耗时从小到大排好，排在中间的就是中位数。表里的差值是用虚函数版的中位数减去模板版的中位数算出来的。

| 输入 | 虚函数（微秒） | 模板加 `switch`（微秒） | 差值（微秒） |
| --- | ---: | ---: | ---: |
| 随机 | 64289 | 24509 | 39780 |
| 周期 `0, 1, 2` | 5206 | 4151 | 1055 |
| 只做加法 | 4249 | 3721 | 528 |

咱们单看虚函数版，周期组做了 3333333 次乘法，随机组做了 3335648 次。两组做乘法的次数这么接近，耗时怎么差了五十多毫秒呢？咱们从循环里选操作的那几条指令看起。

## 虚函数版每次都执行了间接调用吗

您可以接着在同一个 Bash 里让 GCC 输出汇编，找到 `measure` 里两次读时钟之间的循环。下面摘的是本机这次 `-O2` 的结果，注释是笔者加的。

```bash
g++ -std=c++17 -Wall -Wextra -O2 -S ineffective.cpp -o "$v.s"
g++ -std=c++17 -Wall -Wextra -O2 -S fixed.cpp -o "$t.s"
```

咱们从虚函数版的 `.L17` 读起。GCC 在循环前就把三个 `apply` 的地址放进了寄存器，`%r12` 里放的是 `Add::apply` 的地址。

```asm
.L17:
    movl    (%rbx), %eax
    movq    0(%r13,%rax,8), %rdi  # ops[which]
    movq    (%rdi), %rax          # 从对象里读出虚表指针
    movq    16(%rax), %rax        # 从虚表里取出 apply 的地址
    cmpq    %r12, %rax
    jne     .L13
    addq    $4, %rbx
    addl    $3, %r15d             # 是 Add，直接加 3
```

如果地址不同，咱们就顺着 `jne` 去看 `.L13`。这里还要跟 `Mul::apply` 和 `Xor::apply` 的地址比较：

```asm
.L13:
    cmpq    %rdx, %rax
    je      .L24                  # 直接把 s 加到自身
    cmpq    %rbp, %rax
    je      .L25                  # 直接跟 7 做异或
    movl    %r15d, %esi
    call    *%rax
```

您看，只有三个地址都没对上才会走到最后的间接调用 `call *%rax`。咱们放进 `ops` 的对象恰好就来自三个已知的类。所以源码里虽然写的是虚函数调用，您却不能按一千万次间接调用来算开销。C++17 规定了该调用哪个实现，却没规定编译器得用什么指令。<RefLink :id="5" preview="C++17 草案：实现要保持抽象机的可观察行为" />

那模板版省掉了什么呢？咱们在它的循环里找不到上面那几次取函数地址和比较地址的操作了。读到的编号是 0 就直接加 3，否则 `jne` 会跳到下面的 `.L15`：

```asm
.L15:
    movl    %ebx, %ecx
    addl    %ebx, %ebx           # %ebx = s * 2
    xorl    $7, %ecx             # %ecx = s ^ 7
    cmpl    $1, %edx
    cmovne  %ecx, %ebx
```

这里咱们能看到两个结果都算出来了。您再看末尾的条件传送指令 `cmovne`，只有编号不等于 1 才会用异或的结果覆盖 `%ebx` 里的乘积。选结果的时候不用跳转，不过前面判断编号是不是 0 的 `jne` 还在。

您再看虚函数版 `.L17` 里的 `jne`。咱们读到 0 就顺着往下走，读到的要是 1 或 2，就得跳到 `.L13` 了。所以咱们把输入换成反复循环的 `0, 1, 2` 以后，跳转的方向也跟着有了规律。可咱们没测处理器预测错了多少次，光看汇编还解释不了两组相差的五十多毫秒。

您从表里读到的 39780 微秒又是另一种比较。咱们这回用的都是随机输入，换的是循环。两版取数据和做比较的指令都不同，没法从这段耗时差里单独算出分支预测失败花了多久。

## 编译和链接花了多久，可执行文件有多大

咱们再回头看 Bash 里 `time` 打印的时间。它量的是 `g++` 从启动到生成可执行文件花了多久，编译和链接都算进去了。`stat` 报的是最后一轮生成的整个文件的字节数，不能把它当成循环里那几条指令的大小。

| 程序 | 五次编译和链接的耗时（毫秒） | 中位数（毫秒） | 可执行文件（字节） |
| --- | --- | ---: | ---: |
| 虚函数 | 405、403、440、412、370 | 405 | 17912 |
| 模板加 `switch` | 382、445、366、417、391 | 391 | 16872 |

这次模板版的文件小了 1040 字节。您再看虚函数版的编译和链接时间，最快和最慢就差了 70 毫秒。光凭两版中位数相差的 14 毫秒，笔者不敢说哪版编得更快。况且咱们只用到了 `run<Add, Mul, Xor>`，如果您的程序实例化了多种组合，还得看编译器最后留下了哪些代码。<RefLink :id="6" preview="C++17 草案：函数模板特化何时隐式实例化" />

## 您的程序里要不要换

如果您的程序允许插件提供新的操作，笔者会保留 `Op`。插件把自己的对象注册到操作表里以后，循环用的依然是 `Op` 的接口。换成咱们这里的 `run`，要加第四个操作就得改它的模板参数和 `switch`，调用处也得传进新的对象。

如果操作种类已经定了，您又量出这段循环确实占了不少时间，那就让两版都按实际的操作顺序跑一遍。咱们开头算过 `(0 + 3) * 2` 的结果是 6。您要是为了把同类操作排在一起，把乘法挪到了加法前面，结果就成了 `0 * 2 + 3 = 3`。咱们可以拿周期序列做对照，可不能因此改变原来计算的顺序。

::: details C++17 工作草案 N4659 原文节选
您可以对照下面的条款，分别看表达式的取值范围和函数调用的规定。

| 条款 | 原文节选 |
| --- | --- |
| `[expr]` ¶4 | If during the evaluation of an expression, the result is not mathematically defined or not in the range of representable values for its type, the behavior is undefined. |
| `[basic.fundamental]` ¶4 | Unsigned integers shall obey the laws of arithmetic modulo 2ⁿ where n is the number of bits in the value representation of that particular size of integer. |
| `[expr.call]` ¶1 | Otherwise, its final overrider in the dynamic type of the object expression is called |
| `[stmt.switch]` ¶1 | The switch statement causes control to be transferred to one of several statements depending on the value of a condition. |
| `[intro.execution]` ¶1 | This International Standard places no requirement on the structure of conforming implementations. |
| `[temp.inst]` ¶4 | Unless a function template specialization has been explicitly instantiated or explicitly specialized, the function template specialization is implicitly instantiated when the specialization is referenced in a context that requires a function definition to exist. |

:::

<ReferenceCard title="C++17 工作草案 N4659">
  <ReferenceItem :id="1" title="Expressions [expr] ¶4" url="https://timsong-cpp.github.io/cppwp/n4659/expr#4" />
  <ReferenceItem :id="2" title="Fundamental types [basic.fundamental] ¶4" url="https://timsong-cpp.github.io/cppwp/n4659/basic.fundamental#4" />
  <ReferenceItem :id="3" title="Function call [expr.call] ¶1" url="https://timsong-cpp.github.io/cppwp/n4659/expr.call#1" />
  <ReferenceItem :id="4" title="The switch statement [stmt.switch] ¶1" url="https://timsong-cpp.github.io/cppwp/n4659/stmt.switch#1" />
  <ReferenceItem :id="5" title="Program execution [intro.execution] ¶1" url="https://timsong-cpp.github.io/cppwp/n4659/intro.execution#1" />
  <ReferenceItem :id="6" title="Implicit instantiation [temp.inst] ¶4" url="https://timsong-cpp.github.io/cppwp/n4659/temp.inst#4" />
</ReferenceCard>
