---
title: "少了一对中括号:unique_ptr<T> 管住了 new T[n]"
description: "数组用 new T[n] 分配，却交给 unique_ptr<T> 保管。元素带析构函数时，Linux 下只析构了第一个元素，glibc 留下 free(): invalid pointer，退出码 134。GDB 看到数组前面多出 8 个字节记录元素个数，delete 却把这 8 个字节后面的地址交给了 free。换成 int 就一个症状都没有，退出码 0。g++ 与 clang++ 开着 -Wall -Wextra 都不吭声，clang-tidy 的 bugprone-unique-ptr-array-mismatch 能报出来，ASAN 报 bad-free 与 alloc-dealloc-mismatch。治本把中括号写进类型。"
chapter: 15
order: 5
difficulty: intermediate
platform: host
reading_time_minutes: 13
tags:
  - host
  - cpp-modern
  - intermediate
  - 内存管理
  - 智能指针
  - unique_ptr
prerequisites:
  - "卷一·ch04: 指针基础"
  - "同一块内存，我释放了两次:double free"
related:
  - "同一块内存，我释放了两次:double free"
  - "堆缓冲区溢出:多写一个没事,多写两个必死"
cpp_standard: [11, 14, 17]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 少了一对中括号:unique_ptr<T> 管住了 new T[n]

这一案写给用过 `std::unique_ptr` 的您。您手边有 g++ 或者 clang++，有 GDB 的话还能跟着停下来看内存。您读完这篇，就能说出它为什么有时崩、有时一点动静都没有，也知道该把哪个检查项挂进自己的工程。

## 把它造出来

[上一案](04-double-free.md)结尾说的那对中括号，就是它了。`new Widget[3]` 分配了一串元素，保管它的类型却写成了 `std::unique_ptr<Widget>`，模板参数里少了那对中括号。咱们看代码:

```cpp
struct Widget {
    int value;
    explicit Widget(int v);   // 构造和析构都会打印自己的地址,方便数次数
    ~Widget();
};

std::unique_ptr<Widget> p{new Widget[3]{Widget{1}, Widget{2}, Widget{3}}};  // 少了 []
// 离开作用域时,unique_ptr 执行的是 delete p.get()
```

机器是笔者的 WSL2，g++ 16.2.1 配 glibc 2.44 的环境，选项用的是 `-g -O0`，咱们没挂任何消毒器。消毒器是编译进程序里的检查器，程序干了不该干的内存操作，越界访问、不成对的释放、泄漏这一类，它就会当场报错的，ASAN 是其中最常用的一种，咱们把它留到后面再开。下面贴的输出是分成两类的。`crash` 程序的 `widget`、`int` 两种模式各自的普通输出是原样的。GDB 的回显只留了命令和它的结果，断点停下的那几行和前后夹杂的程序输出截去了。崩溃堆栈和 ASAN 报告的删节最多:只留和本案有关的帧，崩溃堆栈开头报告信号的那一行、libc 和 libasan 的系统帧截去了，ASAN 报告里 `main` 与 `_start` 的帧、报告首尾的横线和提示行也截去了，`int` 模式的报告还截去了记录分配位置的那一段。两处的路径都有删节，崩溃堆栈里 `main` 的参数缩成了 `(...)`，源文件的路径缩成了 `.../05-unique-ptr-owns-array/`，标准库头文件的路径是没有动的，ASAN 报告里的长路径则缩成了 `.../05-unique-ptr-owns-array/` 和 `.../bits/`。配套代码放在了 `code/volumn_codes/crash-lab/05-unique-ptr-owns-array/`，下面咱们从 `./crash widget` 的输出看起:

```text
new Widget[3]
  Widget(1) constructed at 0x60fb5770c028
  Widget(2) constructed at 0x60fb5770c02c
  Widget(3) constructed at 0x60fb5770c030
p.get() = 0x60fb5770c028
leaving scope, the unique_ptr will do its delete...
  ~Widget(1) destroyed at 0x60fb5770c028
free(): invalid pointer
```

您数一下析构的次数。构造发生了三次，析构只发生了一次，连 `Widget(2)` 和 `Widget(3)` 的告别咱们都没等到，glibc 留下的那句 `free(): invalid pointer` 一出来，进程也就跟着 abort 了。咱们拿到的退出码是 134，也就是 glibc 主动终止的 SIGABRT，连跑的八次都一样。所以这一案里其实错了两件事:`delete` 只把 `p.get()` 当成了一个对象来析构，它交给堆管理器的地址也不是当初分配的起点。咱们用 GDB 看第二件。

## 数组前面多出来的 8 个字节

咱们让 GDB 停在离开作用域之前，也就是配套代码 `crash.cpp` 的 29 行，再把 `p` 里存的指针取出来放进一个叫 `$raw` 的便利变量，再往前多看两个 8 字节的地方。下面咱们会看到 `p.get()` 是 `0x55555556b028`，和上面普通输出里的 `0x60fb5770c028` 是不同的，原因是 GDB 默认关掉了地址随机化，直接运行和开着 ASAN 运行时堆的地址另算，往后每一组地址都只和它自己那一组比:

```text
(gdb) set $raw = *(char**)&p
(gdb) p $raw
$1 = 0x55555556b028 "\001"
(gdb) p sizeof(Widget)
$2 = 4
(gdb) x/6gx $raw - 16
0x55555556b018:	0x0000000000000021	0x0000000000000003
0x55555556b028:	0x0000000200000001	0x0000000000000003
0x55555556b038:	0x0000000000020fd1	0x0000000000000000
(gdb) p *(long*)($raw - 8)
$3 = 3
(gdb) x/5dw $raw - 8
0x55555556b020:	3	0	1	2
0x55555556b030:	3
```

咱们按字读。`$raw` 是 `p` 保管着的地址 `0x55555556b028`，而 `Widget` 的 size 是 4 个字节。咱们从它往左数两个 8 字节，落在地址 `0x…018` 上，那里的 `0x21` 是 glibc 的块头，和[堆缓冲区溢出](03-heap-buffer-overflow.md)那一案里见过的 `0x21` 是同一个东西，说的都是 32 字节的块。紧挨着指针之前的那个 8 字节落在地址 `0x…020` 上，那里放着的是 3，按 4 字节看就更清楚了，`0x…020` 起的四个是 3、0、1、2，下一行 `0x…030` 还有一个 3:最前面的 3 是元素个数，中间的 0 是为了对齐补的，后面三个才是咱们的 `Widget`。

咱们看这多出来的 8 个字节，它是数组专用的。`delete[] ptr` 的任务是把每一个元素都析构掉，而逐个析构的前提是知道一共有几个，所以 `new[]` 在分配的时候就多要了 8 个字节，把个数写在了那里，然后把后面的那个地址交给您。`delete[]` 拿到指针的时候会往回退这 8 个字节，交给堆管理器的是真正的起点。`unique_ptr<Widget>` 的删除器执行的是单个对象的 `delete`，它是不退的，直接把 `0x55555556b028` 交了出去，glibc 查了一下，这个地址不是它当初分出去的起点，于是留下了那句 `free(): invalid pointer`。标准在 [expr.delete] 里给这件事留了位置，数组形式的 `delete` 会把地址按数组分配的开销调整过后再交给释放函数，单个对象的形式不做这个调整。那 8 个字节具体放在哪、放什么，标准是没有规定的，上面看到的是 glibc 配 libstdc++ 的做法。

```mermaid
graph LR
  A["0x…018<br/>块头 0x21"] --> B["0x…020<br/>个数 3"] --> C["0x…024<br/>对齐补的 0"] --> D["0x…028<br/>Widget(1)"] --> E["0x…02c<br/>Widget(2)"] --> F["0x…030<br/>Widget(3)"]
  D -. "p.get() 指着这里<br/>delete 把它交给了 free" .-> D
  B -. "分配的起点<br/>在这里" .-> B
  style D fill:#fee,stroke:#c33,color:#900
  style B fill:#efe,stroke:#3a3
```

崩溃的堆栈也值得您看一眼:

```text
#6  0x0000555555555885 in std::default_delete<Widget>::operator() (this=0x7fffffffd590, __ptr=0x55555556b028) at /usr/include/c++/16/bits/unique_ptr.h:92
#7  0x000055555555569f in std::unique_ptr<Widget, std::default_delete<Widget> >::~unique_ptr (this=0x7fffffffd590) at /usr/include/c++/16/bits/unique_ptr.h:408
#8  0x00005555555552d1 in run_widget () at .../05-unique-ptr-owns-array/crash.cpp:31
#9  0x000055555555558e in main (...) at .../05-unique-ptr-owns-array/crash.cpp:55
```

紧挨着崩溃的那几帧全在 libstdc++ 的头文件里，`default_delete` 在 `unique_ptr.h` 的 92 行执行了 `delete`，`~unique_ptr` 在 408 行调的它。这些帧都是无辜的，写错的地方在 `crash.cpp` 的 27 行，也就是 `new Widget[3]` 被交给 `unique_ptr<Widget>` 的那一行。您以后在堆栈里看到紧挨着崩溃的几帧全是标准库的析构函数，自己的函数只在底下露出一两个帧，就可以往回找那个正要离开作用域的对象。

## 换成 int，它就不吭声了

咱们把同样的疏忽换成 `int`，结局就更让人不安心了:

```cpp
std::unique_ptr<int> p{new int[4]{1, 2, 3, 4}};  // 同样少了 [],同样是未定义行为
```

```text
new int[4]
p.get() = 0x5bcce3f35020, *p = 1
leaving scope, the unique_ptr will do its delete...
  later new int(0) at 0x5bcce3f35020
  later new int(1) at 0x5bcce3f35020
  later new int(2) at 0x5bcce3f35020
still running, exit code will be 0
```

咱们连一个症状都见不到，拿到的退出码是 0，连跑的八次都是这样。原因咱们到 GDB 里看，同一个位置上的 `p.get()` 是 `0x55555556b020`，块头之后紧跟的就是四个元素，中间没有那个记录个数的 8 字节:

```text
(gdb) set $raw = *(char**)&p
(gdb) p $raw
$1 = 0x55555556b020 "\001"
(gdb) x/6gx $raw - 16
0x55555556b010:	0x0000000000000000	0x0000000000000021
0x55555556b020:	0x0000000200000001	0x0000000400000003
0x55555556b030:	0x0000000000000000	0x0000000000020fd1
```

咱们看 `int` 这边，它是没有析构函数的，逐个析构这一步在 `delete[]` 里省了，个数也就用不着记了，于是 `new[]` 连那 8 个字节也省掉了，`p.get()` 本来就是分配的起点。于是单个对象的 `delete` 交出去的地址碰巧是对的，glibc 也就没有什么可抱怨的了。按标准的说法它仍然是未定义行为，单对象 `delete` 的操作数应该来自非数组的 `new`，只是这次的实现在地址上没有露出破绽。程序就这样接着往下跑了，后面三次 `new int` 拿到的还都是刚被释放的同一个地址，这类错误就这样混过了所有不挂工具的测试。

| 元素类型 | 数组前面有没有个数记录 | 退出码 | 症状 |
|---|---|---|---|
| 带析构函数的 `Widget` | 有，8 个字节 | 134 | 只析构了一个元素，`free(): invalid pointer` |
| 平凡的 `int` | 没有 | 0 | 没有任何症状 |

## 编译器不吭声，clang-tidy 吭声

咱们把 `crash.cpp` 交给 g++ 和 clang++ 各编译了一遍，`-Wall -Wextra` 都是开着的，得到的还是零条警告，g++ 自带的静态分析器 `-fanalyzer` 也没有报。能提前报出来的是 clang-tidy，它是 LLVM 项目里一个基于编译器前端做静态检查的工具，它的 `bugprone-unique-ptr-array-mismatch` 检查项:

```text
crash.cpp:27:31: warning: unique pointer to non-array is initialized with array [bugprone-unique-ptr-array-mismatch]
crash.cpp:35:28: warning: unique pointer to non-array is initialized with array [bugprone-unique-ptr-array-mismatch]
```

两处写法都被它认了出来，`int` 那一行它也照样报了出来。编译器不报是有原因的，咱们做了个对照:同样是用 `new int[4]` 分配出来的一块内存，把它交给一个叫 `q` 的指针，咱们直接手写 `delete q` 的话 g++ 会报一条 `-Wmismatched-new-delete`，原话写的是 `called on pointer returned from a mismatched allocation function`。可 `delete` 写在了 `default_delete` 的函数体里，和 `new[]` 不在同一个地方，靠配对关系的警告够不着它。工程里接得上 clang-tidy 的话，这个检查项值得您一直开着。

## ASAN 把错位量了出来

咱们开 ASAN 再跑，`widget` 模式的报告里有一句话正好说中了那 8 个字节:

```text
==157==ERROR: AddressSanitizer: attempting free on address which was not malloc()-ed: 0x6f6fe5fe0048 in thread T0
    #1 0x5dd1f4795ffc in std::default_delete<Widget>::operator()(Widget*) const .../bits/unique_ptr.h:92
    #2 0x5dd1f4795c96 in std::unique_ptr<Widget, std::default_delete<Widget> >::~unique_ptr() .../bits/unique_ptr.h:408
    #3 0x5dd1f4795437 in run_widget .../05-unique-ptr-owns-array/crash.cpp:31

0x6f6fe5fe0048 is located 8 bytes inside of 20-byte region [0x6f6fe5fe0040,0x6f6fe5fe0054)
allocated by thread T0 here:
    #1 0x5dd1f4795332 in run_widget .../05-unique-ptr-owns-array/crash.cpp:27

SUMMARY: AddressSanitizer: bad-free .../05-unique-ptr-owns-array/crash.cpp:31 in run_widget
```

您看括号前面的那半句，原文写的是 `8 bytes inside of 20-byte region`。整块区域的 20 个字节里，其中的 8 个是个数记录，另外的 12 个是三个 `Widget`，被释放的地址在区域里面偏了 8 个字节。`int` 模式在 ASAN 下换了一句话:

```text
==161==ERROR: AddressSanitizer: alloc-dealloc-mismatch (operator new [] vs operator delete) on 0x759a051e0010
    #1 0x5b0376e6c0f3 in std::default_delete<int>::operator()(int*) const .../bits/unique_ptr.h:92
    #2 0x5b0376e6be98 in std::unique_ptr<int, std::default_delete<int> >::~unique_ptr() .../bits/unique_ptr.h:408
    #3 0x5b0376e6b794 in run_int .../05-unique-ptr-owns-array/crash.cpp:39

0x759a051e0010 is located 0 bytes inside of 16-byte region [0x759a051e0010,0x759a051e0020)
SUMMARY: AddressSanitizer: alloc-dealloc-mismatch .../05-unique-ptr-owns-array/crash.cpp:39 in run_int
```

地址这一次是对上的，ASAN 报的是分配和释放的函数不成对，`operator new []` 配了 `operator delete`。连一个症状都没有的 `int` 版，到了 ASAN 这里咱们看它也躲不过去。

## Windows 那一半还没有记录

这一案的 Windows 结局还没有实测记录。MSVC 另有自己的一套堆管理器，检查方式和遗言也就跟着不同了，笔者没在 MSVC 上跑过，这里也就不贴输出了。

## 治本:把中括号写进类型

咱们修法的思路其实只有一条，而办法是让类型自己带上数组的身份，于是析构走的才是 `delete[]`。配套的 `fixed.cpp` 给了三种做法。

```cpp
// 修法一:类型写成 unique_ptr<Widget[]>,它的删除器执行的是 delete[]
std::unique_ptr<Widget[]> p{new Widget[3]{Widget{1}, Widget{2}, Widget{3}}};
// 修法二:std::vector 自己记长度,也自己管理内存
std::vector<Widget> v;
v.reserve(3);
v.emplace_back(1);
v.emplace_back(2);
v.emplace_back(3);
// 修法三:长度在编译期就知道,std::array 连堆都不用碰
std::array<Widget, 3> a{Widget{1}, Widget{2}, Widget{3}};
```

`fixed` 跑起来三个元素都析构了，拿到的退出码是 0。`unique_ptr<Widget[]>` 的析构顺序是从后往前的 3、2、1，和 `new[]` 的构造顺序相反，`vector` 这里咱们看到的是 1、2、3，`std::array` 的地址落在栈上。选哪一种看您要不要改长度:长度在编译期定下来就用 `std::array`，运行期长度会变的话就用 `std::vector`，只想要一根独占的指针而不想多带一个长度字段，这时候才轮得上 `unique_ptr<T[]>` 了。想从源头杜绝的话，`std::make_unique<T[]>(n)` 返回的本来就是 `unique_ptr<T[]>`，用它的前提是元素类型有默认构造函数。咱们拿一个能默认构造的类型试过，把它的结果交给 `unique_ptr<T>` 是编译不过的，编译器报的是 `to non-scalar type 'unique_ptr<int,default_delete<int>>' requested`。

配套代码放在了 `code/volumn_codes/crash-lab/05-unique-ptr-owns-array/`，`crash` 带的那个参数选的是 `widget` 或者 `int`，您构建好以后两种都跑一遍。[下一案](06-huge-stack-array.md)还在内存安全，`main` 里开了一个 40 MB 的局部数组，第一行都没跑到:栈装不下。

## 参考

- [C++ 标准草案的 `[expr.delete]`](https://eel.is/c++draft/expr.delete)
- [cppreference: std::unique_ptr](https://en.cppreference.com/w/cpp/memory/unique_ptr)
- [clang-tidy: bugprone-unique-ptr-array-mismatch](https://clang.llvm.org/extra/clang-tidy/checks/bugprone/unique-ptr-array-mismatch.html)
