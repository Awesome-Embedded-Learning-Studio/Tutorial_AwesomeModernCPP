---
title: "消毒器都抓不到的那一个:严格别名"
description: "同一个 int 对象，通过 int 指针写入 1，再通过 float 指针写入 0.0f，最后通过 int 指针读回来。按字节看应该是 0。-O0 下打出 0，-O2 下打出 1，加上 -fno-strict-aliasing 又回到 0，g++ 和 clang++ 都是这样。汇编显示 -O2 把读取内存的指令删掉了，返回值直接成了常量 1，依据是编译器有权假设 float 左值不会改动 int 对象。ASAN 和 UBSan 都不报，g++ 默认级别的别名警告不报，-Wstrict-aliasing=1 在 -O2 下报两条。标准 basic.lval 列出了允许访问一个对象的几种类型。治本是 memcpy、std::bit_cast，或者通过对象自己的类型去写。"
chapter: 15
order: 22
difficulty: advanced
platform: host
reading_time_minutes: 12
tags:
  - host
  - cpp-modern
  - advanced
  - 类型安全
  - 内存管理
prerequisites:
  - "卷一·ch04: 指针基础"
related:
  - "一条除法，四种死法，外加一个装没事的:整数除法的结局"
  - "借来的字符串，主人已经走了:string_view 接了临时 string"
cpp_standard: [11, 20]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 消毒器都抓不到的那一个:严格别名

这一案写过 `reinterpret_cast` 的您可能踩过:把一块内存的地址强转成另一种类型的指针，再通过它去读写的。您手边有 g++ 或者 clang++ 就够了，这一案里没有崩溃能让 GDB 停下来的，您需要的只是一条看汇编的命令。您读完这篇就能说清编译器凭什么敢删掉一次读取，知道哪几种类型访问是标准允许的，也知道真要把字节当成另一种类型来读的时候该走哪条路。

## 把它造出来

咱们写一个函数，它拿的是一个 `int` 指针和一个 `float` 指针，调用的时候让它们指向同一块内存。配套代码放在了 `code/volumn_codes/crash-lab/22-strict-aliasing/`，同一份源码编了三份可执行文件，不同的只有优化选项:

```cpp
int check(int* i, float* f) {
    *i = 1;
    *f = 0.0f;   // 把 int 的四个字节整体写成了 0
    return *i;   // 按 char 字节看，这里读到的应该是 0；编译器却可以直接返回 1
}
```

```text
=== ./crash             (-O0)                    === ./crash_o2          (-O2)
check:          0                                 check:          1
through_cast:   0                                 through_cast:   0
through_char:   0                                 through_char:   0

=== ./crash_o2_noalias  (-O2 -fno-strict-aliasing)
check:          0
through_cast:   0
through_char:   0
```

三份拿到的退出码都是 0，进程是一次都没有倒下的，可 `check` 的返回值在 `-O2` 下从 0 变成了 1。上面咱们把三份输出并排拼成了一张表，咱们在左边放了 `-O0`，在右边放了 `-O2`，又在底下单独放了 `-O2 -fno-strict-aliasing` 的输出，每份咱们都只留了三行计数。表里的 `through_cast` 和 `through_char` 是咱们另写的两个对照函数:`through_cast` 把一个局部 `int` 的地址用 `reinterpret_cast` 转成 `float*` 再写回去，`through_char` 走的是 `char*`，它逐字节去改的也是同一个 `int`。clang++ 咱们也跑了同样的三种选项，三个数字和 g++ 给的是一模一样的。咱们让每一份都连跑六次，每一份的输出都是稳定的，`-O2` 那个版本的六次都是 1。

## 编译器删掉了一条读取

咱们看不到崩溃，报错也是看不到的，证据是只能在汇编里找的。咱们用 `objdump -d` 看三份可执行文件里 `check` 函数的样子。下面贴的是节选:每行开头的地址咱们去掉了，`-O0` 那段里压栈、弹栈、把参数从寄存器存进栈再取回来的帧指针操作也略去了，一共略去了八条，分号后面是咱们加的注释，分号前面是 `objdump` 的原样:

```text
--- -O0 ---
    movl   $0x1,(%rax)          ; *i = 1
    pxor   %xmm0,%xmm0
    movss  %xmm0,(%rax)         ; *f = 0.0f
    mov    (%rax),%eax          ; 读回 *i，真的去内存里读
    ret

--- -O2 ---
    movl   $0x1,(%rdi)          ; *i = 1
    mov    $0x1,%eax            ; 返回值直接给了常量 1，读取没了
    movl   $0x0,(%rsi)          ; *f = 0.0f
    ret

--- -O2 -fno-strict-aliasing ---
    movl   $0x1,(%rdi)          ; *i = 1
    movl   $0x0,(%rsi)          ; *f = 0.0f
    mov    (%rdi),%eax          ; 读取回来了
    ret
```

`-O0` 的版本老老实实地写了两遍、读了一遍。`-O2` 的版本把读 `*i` 的指令删了，`%eax` 里装的是它自己认为 `*i` 应该有的值，也就是上一句写进去的 1，而且装返回值的指令被挪到了写 `*f` 之前。咱们加上 `-fno-strict-aliasing`，读取又被放了回来。编译器敢这么做，依据的是一条规则，行话里它的名字是严格别名，也就是编译器有权假设两个不同类型的指针不会指向同一块内存。`float*` 的写入在它眼里动不到 `int` 对象，所以 `*i` 的值还等于上一句写进去的 1，读取就成了多余的。

## 标准允许哪几种类型来读

咱们看标准在 `[basic.lval]` 里列的清单，一个对象的存储值是只能通过这几种类型来访问的:和它自己的类型相似的类型，和它对应的有符号或者无符号类型，再就是字节类型了，也就是 `char`、`unsigned char` 还有 `std::byte` 了。清单之外的都是未定义行为，脚注里写明了清单的用意就是规定哪些情况下可以起别名。咱们的 `check` 用 `float` 的左值去写一个 `int` 对象，它不在清单上的，所以编译器怎么处理都不算错。`through_char` 那一行走的是 `char` 指针，是清单上的合法通道，两种优化等级下读到的都是 0，这就是它和 `check` 的区别。

咱们再看 `through_cast`，它把一个局部 `int` 的地址强转成 `float*` 之后写回去的，两种优化等级下读到的也都是 0。您可别把这当成写法安全的证据，编译器这一次只是把那个局部变量的全部读写都看在了眼里，它在这个函数里本来就知道局部变量 `x` 最后被写成了什么。一旦两个指针是从参数进来的，像 `check` 那样隔着一道函数边界的，读到的就未必还是 0 了。

## 消毒器和警告都靠不上

咱们把开了 `-O2` 的源码分别交给 UBSan 和 ASAN，UBSan 是 UndefinedBehaviorSanitizer 的简称，ASAN 是 AddressSanitizer 的简称，它们都是编译进程序里、运行时盯着未定义行为或内存错误的消毒器。咱们等了半天，咱们在这一案里连它们的一条报告都没有等到，拿到的退出码也都是 0。严格别名这一类未定义行为不在它们的检查范围里，UBSan 查的是除法、移位和对齐，别名规则它没有对应的探针。编译器的警告也要看级别，g++ 开着 `-O2 -Wall -Wextra` 给的是零条，把 `-Wstrict-aliasing` 调到最严的 1 级才报出两条，而且这个警告只在开了优化的时候才出得来，`-O0` 下咱们同样开着 1 级，得到的也是零条。clang++ 的 2 级在这套代码上同样是零条。这一案能靠的只有看汇编，再不然就是动笔的时候别写这样的代码。

## Windows 那一半还没有记录

这一案的 Windows 结局笔者还没有实测过，MSVC 开到 `/O2` 的时候 `check` 会打出什么数字，这里也就不贴输出了。笔者查到的公开资料说 MSVC 默认不做基于类型的别名分析，而且也没有选项能把它打开，simdjson 项目的一个 PR 里就是这么写的，笔者把链接放在了参考里。笔者按这个说法往下推，同一个 `check` 在 MSVC 的 `/O2` 下多半还是会打出 0 的。您手边要是有 MSVC，亲手跑一遍 `check` 是值得的。

## 治本:让每一次访问都走对象自己的类型

咱们看配套的 `fixed.cpp` 给的三条路。头一条路用的是 `std::memcpy`，它把一段字节复制进一个类型正确的新对象。编译器见到 `memcpy` 这个调用就不会再基于类型做任何假设了，在它的眼里这块内存就只是一串字节。第二条路换成了 C++20 的 `std::bit_cast`，语义和 `memcpy` 是一样明确的，而且它在编译期就能完成，用法见参考里的 cppreference 条目。第三条路针对改一个 `int` 的位模式的场合，写的时候咱们仍然用 `int` 自己的类型，要做的事情就是把 0 直接赋给它，别绕道别的类型的指针。三条路咱们都跑了，每一次访问走的都是对象自己的类型，结果也就和字节看到的一致了。

```cpp
// 修法一:memcpy 把字节复制进一个有正确类型的新对象
float bits_as_float(std::uint32_t bits) {
    float f;
    std::memcpy(&f, &bits, sizeof f);
    return f;
}

// 修法二:C++20 的 std::bit_cast，编译期就能做，语义和 memcpy 一样明确
constexpr float kBitsAsFloat = std::bit_cast<float>(0x3f800000u);  // 1.0f 的位模式

// 修法三:要改一个 int 的四个字节，仍然通过 int 自己写
int clear_through_int() {
    int x = 1;
    x = 0;
    return x;
}
```

咱们在片段里省去了 `main`，三种修法的函数本体和注释都是源码的原样。

```text
fix 1: 0x3f800000 as float = 1.000000
fix 2: bit_cast at compile time = 1.000000
fix 3: int written through its own type = 0
every access goes through its own type, exit code will be 0
```

原来那样的写法什么时候还能用? 咱们在这里只找到一种场合，就是访问的类型落在标准的清单上的时候。您用 `char` 或者 `unsigned char` 逐字节去看一块内存，标准是允许的，`through_char` 那一行就是一个现成的例子。除此之外的强转读写，哪怕它们在您手里当下还能跑对，您赌的也只是编译器这一次没有看出来而已。

配套代码放在了 `code/volumn_codes/crash-lab/22-strict-aliasing/`，构建出来的就是 `crash`、`crash_o2`、`crash_o2_noalias` 和 `fixed` 四份，您拿 `objdump -d` 对着前三份里的 `check` 函数各看一眼，上面贴的汇编就是对照用的底稿。想自己换编译器试的话，clang++ 给出的是同样的三个数字。

## 参考

- [C++ 标准草案的 `[basic.lval]`](https://eel.is/c++draft/basic.lval)
- [cppreference: std::bit_cast](https://en.cppreference.com/w/cpp/numeric/bit_cast)
- [GCC 的优化选项，含 -fstrict-aliasing 与 -Wstrict-aliasing](https://gcc.gnu.org/onlinedocs/gcc/Optimize-Options.html)
- [simdjson 的性能文档 PR:Visual Studio 和 clang-cl 下的严格别名，说 MSVC 默认不做类型别名分析](https://github.com/simdjson/simdjson/pull/2956)
