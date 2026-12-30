---
title: "谁在前面不是您说了算：全局对象的初始化顺序跟链接命令走"
description: "两个翻译单元，first_user.cpp 里的全局对象 g_first 要拿 table.cpp 里 g_table 的头一个元素当初值，链接命令里谁排前面，谁的初始化函数就落进 .init_array 靠前的格子。first_user.o 排前面时 g_table 还是原始字节，front() 里的断言在 main 之前触发，退出码 134，栈上找不到 main。链接顺序翻过来，g_first 就读到 7。被依赖的一方换成 int 这类常量初始化的类型，案子复现不了，值在编译期就进了镜像。修法是把表格收进函数，用静态局部变量按需构造，初始化的时机交给代码执行流。"
chapter: 15
order: 10
difficulty: intermediate
platform: host
reading_time_minutes: 11
tags:
  - host
  - cpp-modern
  - intermediate
  - 内存安全
  - 链接器
  - 调试
prerequisites:
  - "卷一·ch04：指针基础"
related:
  - "借来的字符串，主人已经走了:string_view 接了临时 string"
  - "把对象归零，虚表指针也没了：memset 抹掉了头八个字节"
cpp_standard: [11, 17]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 谁在前面不是您说了算：全局对象的初始化顺序跟链接命令走

这一案写给用惯了全局对象的您。代码里的每个全局对象，都得有人替它排好构造的次序，同一个 .cpp 里跟着定义的顺序走，散到别的 .cpp 里去了，次序就落到链接命令手里了。这一案备了两个 .cpp、两条链接命令，唯一的区别是 .o 的座次（`.o` 是源文件编译出来的目标文件，每个 `.cpp` 都编了一个），结局分了两边，一边的退出码是 134，一边是干干净净的 `g_first=7`。您手边有 g++ 就能全部复现，有 GDB 和 readelf 的话，还能跟咱们一起把现场翻个底朝天。读完了这一篇，您能说出崩在哪一步、为什么换成 int 就复现不了，也知道怎么写才能躲开链接顺序的摆布。

## 怎么走到这一步

案由是平平常常的一个。写这段代码的人想要一张全局的查找表，表住在了 `table.cpp` 里，而 `first_user.cpp` 那边又有全局对象，拿的正是表里最前面的元素。`extern` 声明告诉了编译器，表的主人在别人家，您得到 `table.cpp` 里才找得着它的定义。咱们把 `first_user.cpp` 的正文照源码贴在下面，文件头上给读者留的注释和两条构建命令省去了，命令随后就给您：

```cpp
#include <cstdio>
#include <vector>

extern std::vector<int> g_table;

int g_first = g_table.front();    // 依赖另一个翻译单元的全局对象

int main() {
    std::printf("g_first=%d\n", g_first);
    return 0;
}
```

`table.cpp` 本身短得不能再短了，文件头的注释咱们省去了，它讲的两件事后面两节都有交代。您别看它短，整个案子的关键就在它身上：

```cpp
#include <vector>

std::vector<int> g_table = {7, 8, 9};
```

咱们要敲的链接命令就两条，源码的注释里原样躺着它们，咱们逐字誊过来，行尾的批注省去了，您照着敲就能复现：

```text
g++ -std=c++17 -O0 -g first_user.cpp table.cpp -o order_a
g++ -std=c++17 -O0 -g table.cpp first_user.cpp -o order_b
```

order_a 把 `first_user.o` 排在了前面，order_b 把 `table.o` 排在了前面。源文件咱们一个字都没改，能改的只有座次。咱们把 order_b 跑起来，它顺顺当当地跑完了，输出的就是 main 里那句话：

```text
g_first=7
exit=0
```

order_a 就没这个福气了。咱们把它留在终端里的输出逐字誊过来：

```text
bits/stl_vector.h:1336: std::vector<_Tp, _Alloc>::reference std::vector<_Tp, _Alloc>::front() [with _Tp = int; _Alloc = std::allocator<int>; reference = int&]: Assertion '!this->empty()' failed.
exit=134
```

报错的位置落在 libstdc++ 的 `stl_vector.h` 第 1336 行，出事的正是 `front()` 自己，退出码也就停在了 134。您要是只看终端里的两份输出，多半要当它们是两个不同的程序，其实源文件一个字没动，咱们动的只是链接命令。

## 为什么换成 int 就复现不了

全局对象跨了翻译单元就一定崩吗？咱们把对照组也跑了，源码放在了 `code/volumn_codes/crash-lab/10-static-init-order/` 里，对照组的两个文件叫 `int_control_a.cpp` 和 `int_control_b.cpp`。`int_control_a.cpp` 里写的声明是 `int g_value = g_base();`，`int_control_b.cpp` 那边给了 `int g_base_value = 21;`，`g_base` 也定义在了那边，它是个返回 `int` 的函数，返回的是 `g_base_value` 的两倍 42。两种链接顺序拿到的都是同一个 `g_value=42`，连退出码都是干干净净的 0，案子没了，您换哪条命令都撬不动它。这一组在 CMake 里的编译目标叫 `int_a` 和 `int_b`。

咱们查过 `g_base_value` 的去处，您拿 readelf 也能查到同一个答案：它落在了 `.data` 段里，编译期就把 21 写进了镜像，它的就位不需要任何构造函数。`g_value = g_base()` 本身倒是动态初始化，照样登记进了 `.init_array`，也就是可执行文件里的一张表，记下了哪些函数要在 main 之前跑，它的座次怎么排，咱们后面单开一节讲。可这行初始化被执行到的时候，`g_base_value` 早就躺在那儿是 21 了，连垃圾的边都沾不上。

所以窗口只在被依赖方要跑构造函数时才出现。被依赖的一方是 `std::vector`、`std::string` 这类要跑构造函数的类型，它的字节才有机会还是原始的，依赖方的初始化函数才有机会扑空。咱们眼前的案子恰好两边的对象都要跑构造函数，窗口也就开了。您把变量换成 int 这类类型，AddressSanitizer（后面咱们叫它 ASAN）都是请不出来的，因为没有可报的坏访问。

## 栈上没有 main

退出码 134 您分成 128 加 6 来看，看到的就是 6 号信号 SIGABRT，abort 留下的记号。咱们把 order_a 挂进 GDB，让它崩给咱们看，栈是这样的（3 号帧结尾的 `/usr/` 和 4 号帧结尾的 `bit` 是咱们实测时终端按行宽截掉的，截掉的部分咱们用不上，咱们也不补了）：

```text
#0  0x00007ffff789a2fc in ?? () from /usr/lib/libc.so.6
#1  0x00007ffff783e5d0 in raise () from /usr/lib/libc.so.6
#2  0x00007ffff7825685 in abort () from /usr/lib/libc.so.6
#3  0x00007ffff7c9d5bd in std::__glibcxx_assert_fail(char const*, int, char const*, char const*) () from /usr/
#4  0x0000555555555280 in std::vector<int, std::allocator<int> >::front (this=0x555555558080 <g_table>) at bit
#5  0x0000555555555213 in __static_initialization_and_destruction_0 () at first_user.cpp:17
#6  0x0000555555555227 in _GLOBAL__sub_I_g_first () at first_user.cpp:22
#7  0x00007ffff7827934 in __libc_start_main () from /usr/lib/libc.so.6
#8  0x0000555555555105 in _start ()
```

栈顶的头四个帧，都落在 libc 和断言处理的地盘上，4 号帧停在了 `front()` 里，`this` 指着的正是 `g_table`。5 号帧的名字才要紧：`__static_initialization_and_destruction_0 () at first_user.cpp:17`，您对着源码数，第 17 行住的正是 `int g_first = g_table.front();`。这个名字是编译器给带动态初始化的翻译单元生成的入口函数，真正逐个调用构造函数的就是它，6 号帧的 `_GLOBAL__sub_I_g_first` 是它对外的那层壳。再往下是启动过程自己的 `__libc_start_main` 和 `_start`，咱们找遍了栈，`main` 的影子都没有。进程断气的那一瞬间，`main` 的第一行都还没跑，咱们看到的 134 就是这么来的。

ASAN 咱们也请出来试了一回。挂上了以后再跑 order_a，您看到的报错还是 `stl_vector.h` 的 1336 行，只是同一行被截得更短了，退出码还是原来的 134：

```text
bits/stl_vector.h:1336: std::vector<_Tp, _Alloc>::reference std::vector<_Tp, _Alloc>::front() [with _Tp = int; _Alloc =
exit=134
```

这一案从头到尾没有越界的访问，坏掉的是次序。您请 ASAN 来，它也没有可报的东西，咱们只能看着它陪断言一起收场。

## `.init_array` 怎么排座次

崩溃报告里的 `_GLOBAL__sub_I_g_first`，有个正经的身份。它是编译器自动生成的初始化函数，带动态初始化的翻译单元，编译器都给它配了一份。您在上一节的栈里见过 `first_user.o` 配的 `_GLOBAL__sub_I_g_first`，`table.o` 配的叫 `_GLOBAL__sub_I_g_table`，管的正是 `g_table`。咱们把 `table.o` 交给 readelf 查过，它的 `.init_array` 里登记了正好一个函数，`g_table` 的构造全从它走。每个 `.o` 各带自己的一小段 `.init_array`，里面登记的就是它自己的 `_GLOBAL__sub_I`，链接器照链接命令里的顺序把这些小段首尾相接，拼成可执行文件里的一张表。运行时的启动流程会在最前面加一格自己的 `frame_dummy`，所以两个 `.o` 各占一格，加上运行时自带的头一格，您后面看到的就是三格了。程序一启动的时候，运行时赶在 `main` 前面把整张表从头到尾地调过去。

两个程序的 `.init_array`，咱们实测后誊了过来，字节和符号的值都照了原样，只有排法改了，readelf 的原始输出是一行两格，咱们誊成了一行一格，名字就用前面命令里的 order_a 和 order_b。每段头三行是 `.init_array` 里的字节，一个格子装了 8 个字节，您按小端序把它倒过来读，得到的才是地址值。下面两行是符号表里两个初始化函数的地址：

```text
--- order_a(first_user 在前) ---
d0110000 00000000
1e120000 00000000
be140000 00000000
  000000000000121e _GLOBAL__sub_I_g_first
  00000000000014be _GLOBAL__sub_I_g_table
--- order_b(table 在前) ---
d0110000 00000000
96120000 00000000
48190000 00000000
  0000000000001296 _GLOBAL__sub_I_g_table
  0000000000001948 _GLOBAL__sub_I_g_first
```

每段都排了三格。头一格的值，两个程序给的都是同一串 `d0 11 00 00`，您把它倒过来一读，`0x11d0` 就出来了，可它跟符号表里的任何一个 `_GLOBAL__sub_I` 都对不上，frame_dummy 住进了头一格，那是运行时启动流程自己的固定开销，跟咱们这一案没关系，咱们把它放到一边。要紧的是后两格，您把它们跟符号表对一遍。order_a 的第二格是 `0x121e`，您去符号表里一查，对上的就是 `_GLOBAL__sub_I_g_first`，第三格的 `0x14be` 对着 `_GLOBAL__sub_I_g_table`。order_b 那边整个翻了过来，第二格的 `0x1296` 换成了 `_GLOBAL__sub_I_g_table`，第三格的 `0x1948` 轮到了 `_GLOBAL__sub_I_g_first`。链接命令里排在后面的那个 .o，它的初始化函数就落进 `.init_array` 靠后的格子。

格子的次序就是执行的次序，咱们拿结局来对一遍。order_a 里 `g_first` 的初始化函数赶在 `g_table` 的前面跑，`front()` 敲上去的时候，`g_table` 还是没动过的原始字节，断言就通不过了，abort 也就在 `main` 之前把进程带走了。order_b 里整个翻了过来，`g_first` 等到了 7。您之前在栈上看到的帧，跟这里的格子是同一件事的两头。

标准在这一步帮不了咱们。`[basic.start.dynamic]` 只把同一翻译单元里的动态初始化按定义顺序定下来，出了翻译单元的边界，谁前谁后就没有保证了，落地成什么排法是工具链说了算的事。g++ 走的是 Itanium C++ ABI 那一套，初始化函数排进了 `.init_array`，链接命令的座次就这样进了运行时。您把代码挪到 clang++ 或者 Windows 上，登记的段叫什么名字、按什么排，都得由您重新采一遍。

## Windows 那一半的实测还没做

这一案的实测都做在 WSL2 x86_64 的 g++ 16.2.1 上。MSVC 那边的初始化函数怎么登记、MinGW 又怎么排，咱们都还没实测过，这里就不贴输出了，咱们也不瞎猜。您在 Windows 上跑这一案的话，结局得由您重新采一遍。

## 治本：把构造挪到第一次用到它的地方

修法的思路是把座次的问题直接取消。全局对象的初值要是非要跨翻译单元去找，命就押给了链接器。您把表格收进函数，让它等到有人来取的时候再构造，链接器就插不上手了。`fixed.cpp` 里咱们就是这么改的（文件头的注释省去了）：

```cpp
#include <cstdio>
#include <vector>

const std::vector<int>& table() {
    static const std::vector<int> t = {7, 8, 9};   // 第一次调用时才构造
    return t;
}

int main() {
    int first = table().front();    // 到这一行 table() 才构造，顺序是我们定的
    std::printf("first=%d\n", first);
    return 0;
}
```

咱们把 `fixed` 编出来跑，干干净净的：

```text
first=7
exit=0
```

函数内的静态局部变量，标准在 `[stmt.dcl]` 里写得明白：初始化在控制流头一次穿过它的声明时执行，谁调到了它，初始化的活就归谁。并发也照顾到了，两个线程同时闯了进来，标准的要求是等到初始化完成，构造的次数只有一次。这个保证 C++11 就已经给了，这一案的代码您拿 C++11 和 C++17 都能编出来。

::: warning
这个办法管的是构造的时机，全局状态本身还是在那儿的。初始化要是抛了异常，标准说了，有人再调用的话还会再试一遍。您要是让初始化又调回了 `table()` 自己，递归进入声明的下场就是未定义行为，标准写明了的。
:::

## 这一案带走了什么

咱们在这一案里来来回回看的其实就一件事：同一组的源文件，链接命令里两个 .o 的座次一换，结局就从退出码 134 换到了 `g_first=7`。跨翻译单元的全局对象，构造的次序由链接器决定，标准在这个位置给不了您保护。

咱们把现场的认法给您理一遍。`main` 还没进场就崩了，栈里翻遍了也找不着 `main`，帧里还冒出了 `_GLOBAL__sub_I_xxx` 和 `__static_initialization_and_destruction_0` 的名字，您就该往初始化顺序上想。对照组您也别忘了做：被依赖的一方换成 int 这类常量初始化的类型，案子就复现不出来了，得用 `std::vector`、`std::string` 这类要跑构造函数的类型才开得了窗。

配套代码放在了 `code/volumn_codes/crash-lab/10-static-init-order/`，您把两条链接命令都编出来跑一遍，再拿 readelf 对一对 `.init_array` 的字节，格子里的座次跟结局对得上。

## 参考

- [C++ 标准草案 [basic.start.dynamic]](https://eel.is/c++draft/basic.start.dynamic)，跨翻译单元初始化顺序的条款
- [C++ 标准草案 [stmt.dcl]](https://eel.is/c++draft/stmt.dcl)，函数内静态局部变量的初始化时机
- [Itanium C++ ABI](https://itanium-cxx-abi.github.io/cxx-abi/abi.html)，初始化函数登记与调用的排法
