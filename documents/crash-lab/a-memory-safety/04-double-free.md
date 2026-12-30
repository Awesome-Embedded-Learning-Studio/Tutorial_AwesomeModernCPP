---
title: "同一块内存，我释放了两次:double free"
description: "同一个指针被 delete 了两次，Linux 下 glibc 留下一句 free(): double free detected in tcache 2 就 abort，退出码 134。GDB 扒出已释放内存里的两个 8 字节:一个是和块地址异或过的下一个空闲块指针，一个是进程里只有一份的随机记号，glibc 靠后者认出重复释放。把记号抹成 0 之后，第二次释放一声不吭，随后两次 new 拿到同一个地址。申请超过 1032 字节的块换了一句遗言 double free or corruption (top)。ASAN 报 attempting double-free，把两次释放的行号都摆出来。治本让释放只发生一次。"
chapter: 15
order: 4
difficulty: intermediate
platform: host
reading_time_minutes: 14
tags:
  - host
  - cpp-modern
  - intermediate
  - 内存管理
  - 智能指针
  - unique_ptr
prerequisites:
  - "卷一·ch04: 指针基础"
related:
  - "堆缓冲区溢出:多写一个没事,多写两个必死"
  - "悬垂指针:释放之后,指针还活着"
cpp_standard: [11, 17]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 同一块内存，我释放了两次:double free

这一案写给用过 `new` 和 `delete` 的您。您手边有 g++ 或者 clang++，再带上 GDB 的话，您就能跟着把程序跑崩，也能在崩溃的地方停下来，扒出堆管理器留在内存里的记号。您读完这篇，就能认出 double free 留下的遗言，说得出 glibc 凭什么认出它，手里带着裸指针的类也知道该怎么改。

## 把它造出来

最短的复现只有三行。依笔者读过的代码，手写成对的 `delete` 很少见，更常见的来路是两个对象都以为自己独占一块内存，各自析构的时候各释放一次，源码里一行多余的 `delete` 都找不到。咱们两样都做一遍，配套代码放在了 `code/volumn_codes/crash-lab/04-double-free/`，您克隆下来就能跑。

`crash.cpp` 的 `min` 模式是三行版，咱们另外 `new` 了一块 `q`，等它释放了，它和 `p` 也就排进了同一条空闲链表，多出来的 `q` 就是拿来和 `p` 作对照的:

```cpp
int* p = new int(42);
int* q = new int[4];  // 另一块落在同一个 tcache 桶里的堆内存,拿来和 p 作对比

delete[] q;           // q 回到堆管理器手里
delete p;             // 第一次释放 p,合法

delete p;             // 【崩溃点】第二次释放同一块内存
```

代码块里咱们省略了几处 `printf`，输出里 `allocated`、`freed once`、`freeing again` 那几行就是它们打的。

机器是笔者的 WSL2，g++ 16.2.1 配 glibc 2.44 的环境，选项用的是 `-g -O0`，咱们没挂任何消毒器，ASAN 就是消毒器里的一种，咱们把 ASAN 留到后面的章节再开。`./crash min` 跑出来的东西是这样的:

```text
allocated: p = 0x5e2f25fff020, q = 0x5e2f25fff040
freed once
freeing again...
free(): double free detected in tcache 2
```

最后一行是 glibc 自己喊出来的，咱们的代码里没有这句，它喊完进程就没了。咱们拿到的退出码是 134，Linux 的约定是 128 加上信号编号，134 对应的 6 号信号是 SIGABRT，也就是说 glibc 主动终止了进程。连跑的八次都是一样的退出码和同一句话。

`copy` 模式演的是真实来路，咱们让 `Session` 带着一个 `char*` 成员，把释放写在它的析构函数里，拷贝构造却是故意没写的:

```cpp
struct Session {
    char* name;
    explicit Session(const char* n);  // new char[] 存一份副本
    ~Session();                       // 打印一行 ~Session(...) 之后 delete[] name
    // 没有写拷贝构造,编译器生成的那一份把 name 指针原样复制过去
};

Session a("alice");
{
    Session b = a;  // 浅拷贝:a.name 和 b.name 是同一个地址
}                   // b 析构,把 name 释放了
// run_copy 返回时 a 析构,把同一块内存再释放一次
```

代码块里咱们省略了构造函数里的 `new char[]`、两处 `printf` 和成员函数之外的部分，输出里 `a.name` 那一行和 `leaving run_copy` 那一行就是它们打的。`./crash copy` 的输出里，咱们能看到两次析构打印的是同一个地址:

```text
a.name = 0x5654e6fa4020, b.name = 0x5654e6fa4020
~Session(0x7fffa1d765d0): delete[] name = 0x5654e6fa4020
leaving run_copy, a will be destroyed...
~Session(0x7fffa1d765c8): delete[] name = 0x5654e6fa4020
free(): double free detected in tcache 2
```

您看，`b` 析构的时候那块内存就已经还回去了，`a` 手里的 `name` 从那一刻起就成了悬垂指针，[悬垂指针那一案](02-use-after-free.md)讲过的事，在这里等着它了。等到 `a` 析构的时候，同一块内存被释放了第二次，glibc 到这时候才开的口。源码里一行多余的 `delete[]` 都找不到，可它确实执行了两次，前面说的来路落到代码里就是这样的。

## glibc 凭什么认得出来

两次 `delete` 之间的那段时间里，咱们的代码没有碰过这块内存，glibc 却知道这块已经还过了。它靠的是释放的时候写进内存里的两个 8 字节。咱们用 GDB 在第二次释放之前停下来看，断点下在配套代码的 42 行，也就是上面标了崩溃点的那一行，无关的行已略去:

```text
(gdb) break crash.cpp:42
(gdb) run min
(gdb) x/2gx p
0x55555556b020:	0x000055500003e52b	0x2ae57afa3faa89ca
(gdb) x/2gx q
0x55555556b040:	0x000000055555556b	0x2ae57afa3faa89ca
(gdb) p/x (unsigned long)p >> 12
$1 = 0x55555556b
(gdb) p/x (unsigned long)q >> 12
$2 = 0x55555556b
(gdb) p/x ((unsigned long)p >> 12) ^ (unsigned long)q
$3 = 0x55500003e52b
```

GDB 默认关掉了地址随机化，所以这里的 `p` 和 `q` 是 `0x55555556b020` 和 `0x55555556b040`，您直接运行时看到的会是另一组数。咱们看 `p` 那一行的两组数，前面的 8 个字节是 `0x000055500003e52b`，后面的 8 个字节是 `0x2ae57afa3faa89ca`。`q` 那一行的后 8 个字节和 `p` 的一模一样。

后面的 8 个字节是记号，代码和输出里管它叫的是 key。glibc 每次把一块内存收进 tcache(线程自己的空闲缓存，新还回来的块挂在链表头)的时候，往这个位置写的都是同一个值。这个值是进程运行期间只生成一次的随机数，而整个进程里它只有一份。等到有人再来释放一块内存的时候，glibc 就比较这个位置上的值和它自己存着的那个值，对上了才会去链表里走一遍，好确认这块内存是不是已经在里面了。咱们刚才在 GDB 里看到 `p` 和 `q` 的记号相同。重开一次 GDB 就换了一个新进程，记号也跟着重新生成了，同一个进程里不管咱们释放多少块，这个值也就都是同一个了。

咱们再看前面的 8 个字节，那里的内容更有意思。`q` 的前 8 个字节是 `0x000000055555556b`，看着像把 `q` 自己的地址右移了 12 位，上面输出里 `(unsigned long)q >> 12` 算出来的 `0x55555556b` 和它是同一个数，只是没有补足 16 位的写法。原因是 `q` 释放的时候链表还是空的，它的后面还没有别的块，glibc 存进去的下一个块指针就是空指针，而存法是把真实值和块地址右移 12 位做异或。和空指针异或过的结果，剩下的就是那串右移过的地址。

`p` 就不一样了。`p` 释放的时候 `q` 已经在链表里，所以 `p` 的下一个就是 `q`。上面 `(p >> 12) ^ q` 算出来的 `0x55500003e52b`，和 `p` 前 8 个字节的 `0x000055500003e52b` 分毫不差。到这儿咱们看明白了，glibc 把空闲块串成了一条链表，后还回去的排在最前面，而每个 next 指针都和所在块的地址搅在一起的。

```mermaid
graph LR
  T["tcache 的桶头"] --> P["p 块<br/>next = 0x000055500003e52b<br/>key = 0x2ae5…89ca"]
  P -. "异或还原之后指向" .-> Q["q 块<br/>next = 0x000000055555556b<br/>key = 0x2ae5…89ca"]
  style P fill:#fee,stroke:#c33,color:#900
```

轮到第二次释放的时候，glibc 一看记号对上了，顺着链表走了一遍，在头一个位置就遇到了 `p` 自己，于是给咱们留下了那句 `free(): double free detected in tcache 2`。句子末尾的 2 是 glibc 源码里这句报错原文自带的，和桶的编号没有关系，本机 glibc 2.44 的 libc 里，您还能找到同一家族的另一句 `free(): unaligned chunk detected in tcache 2`。

::: warning
上面讲的记号、异或和链表，全是 glibc 的实现细节，咱们换个分配器就全变了。C++ 标准那边对重复释放只有未定义行为的说法，[expr.delete] 把合法的操作数限定为空指针和此前 `new` 得到的指针等几类，一块已经还回去的内存再释放一次，也就得不到标准的保证。glibc 检测得到是它的好意，检测不到的时候程序也不算对。
:::

## 把记号抹掉以后

既然 glibc 认的是那个记号，咱们做个不太老实的实验:释放之后把记号改成 0，第二次释放会怎样就一目了然了。`variant.cpp` 的 `bypass` 模式干的就是这件事，起作用的是那两行:

```cpp
int* p = new int[4];
delete[] p;
reinterpret_cast<void**>(p)[1] = nullptr;   // 把记号抹成 0,这本身是在写已释放的内存
delete[] p;                                  // glibc 没有报 double free
```

代码块里咱们同样省略了两次打印记号的调用和四处 `printf`，输出里 `key after free`、`key cleared`、`freeing again`、`freed twice` 和 `x`、`*x` 那几行都是它们打的。

跑出来的结果，笔者看着后背发凉:

```text
key after free:   0x5e823f04f020: e9 a9 d6 0e 72 fa 98 fa
key cleared:      0x5e823f04f020: 00 00 00 00 00 00 00 00
freeing again...
freed twice without a word
x = 0x5e823f04f020, y = 0x5e823f04f020
*x = 2, *y = 2
```

第二次释放一句没吭就过去了，退出码变成了 0。可同一块内存现在在空闲链表里挂了两次，接下来连续两次 `new` 拿到的是同一个地址 `0x5e823f04f020`。咱们往 `*y` 里写了 2，`*x` 跟着变成了 2，因为它们俩指的本来就是同一块内存。真实项目里到了这一步，再往后谁从这里 `new` 到了这块内存，写进去的数据就会把前面的数据悄悄盖掉了。

连跑的八次退出码都是 0，第二次释放始终是没有报错的，两次 `new` 拿到的也都是同一个地址，变的只是地址和记号本身。这个实验当然不该搬进正式代码。把两次实验对到了一起，咱们能确定的是:glibc 的检测认的就是内存里的那个值，值一变检测就失效了。[堆缓冲区溢出](03-heap-buffer-overflow.md)里的越界写和悬垂指针，都有可能不经意地改到它。更稳的保障在检测之外，怎么让同一块内存只被释放一次，咱们放到讲治本的那一段里去说。

## 换一块大一点的内存

tcache 只收小的块，64 位 glibc 的上限是 1032 字节。咱们拿 `variant size N` 把申请的字节数从 24 一路换到 65536，每换一个数都释放了两遍，glibc 留下的话是这样的:

```text
N=24     exit=134  free(): double free detected in tcache 2
N=1024   exit=134  free(): double free detected in tcache 2
N=1032   exit=134  free(): double free detected in tcache 2
N=1033   exit=134  double free or corruption (top)
N=1040   exit=134  double free or corruption (top)
N=2048   exit=134  double free or corruption (top)
N=65536  exit=134  double free or corruption (top)
```

咱们把分界线找到了，它画在的位置是 1032 和 1033 之间。1033 字节往上的块就不再进 tcache 了，而这样的块刚释放的时候往往紧挨着堆顶那片还没分出去的空闲区，glibc 直接把它并了过去。第二次释放的时候，glibc 发现要释放的地址就是堆顶空闲区的起点，于是按另一条检查报了错。这回没有 `free():` 的前缀，括号里换成了 top。退出码和前面的实验相同，都停在了 134，连跑的八次都相同。

| 实验 | 退出码 | glibc 留下的话 |
|---|---|---|
| 三行最小版 `./crash min` | 134 | `free(): double free detected in tcache 2` |
| 浅拷贝 `./crash copy` | 134 | 同上 |
| 申请不超过 1032 字节 | 134 | 同上 |
| 申请 1033 字节及以上 | 134 | `double free or corruption (top)` |
| 抹掉记号后 `./variant bypass` | 0 | 没有报错，之后两次 `new` 拿到同一个地址 |

## ASAN 把两次释放都记着

咱们开 ASAN 再跑一遍，编译时加上的是 `-fsanitize=address`，`min` 模式的报告截去系统帧和长路径之后是这样:

```text
==188==ERROR: AddressSanitizer: attempting double-free on 0x7af95e7e0010 in thread T0:
    #1 0x5f78ae77b36b in run_min .../04-double-free/crash.cpp:42
    #2 0x5f78ae77b692 in main .../04-double-free/crash.cpp:64

0x7af95e7e0010 is located 0 bytes inside of 4-byte region [0x7af95e7e0010,0x7af95e7e0014)
freed by thread T0 here:
    #1 0x5f78ae77b337 in run_min .../04-double-free/crash.cpp:38
    #2 0x5f78ae77b692 in main .../04-double-free/crash.cpp:64

previously allocated by thread T0 here:
    #1 0x5f78ae77b28a in run_min .../04-double-free/crash.cpp:33
    #2 0x5f78ae77b692 in main .../04-double-free/crash.cpp:64

SUMMARY: AddressSanitizer: double-free .../04-double-free/crash.cpp:42 in run_min
```

三行行号就把案子给咱们说完了:33 行分配的，38 行释放了第一次，42 行释放了第二次。glibc 的检测靠的是内存里的记号，ASAN 靠的是自己给每块内存留的记录，记号被抹掉了也拦不住它。到了 ASAN 手里，`bypass` 模式就根本走不到第二次释放了，ASAN 把程序读记号的那一行按住了，报告写的是 heap-use-after-free。`copy` 模式的两次释放都指向了 `Session` 的析构函数 27 行，一次来自 52 行 `b` 离开作用域的时候，另一次来自 55 行 `run_copy` 返回的时候，析构的正是 `a`，两个对象抢同一块内存的事，堆栈已经替您摆出来了。

ASAN 的兄弟工具还有好几个，想把工具家族看全的话，您可以接着读[卷六的 ASAN 家族](../../vol6-performance/ch00-performance-mindset/03-asan-family-and-memory-safety.md)，这里就不再重复了。

## Windows 那一半还没有记录

这一案的 Windows 结局还没有实测记录。MSVC 的堆不是 glibc，记号、链表和遗言也就跟着变了，退出码多半是 `0xC0000374` 这样的状态码，那是 Windows 报告堆损坏时用的 `STATUS_HEAP_CORRUPTION`，这是笔者的猜测，笔者没在 MSVC 上跑过，这里也就不贴输出了。等笔者补测过后，上面这段会换成真实的输出。

## 治本:让释放只发生一次

咱们查得到它了，还得治得了它。double free 的病根，笔者一句话就讲完了:同一块内存，有两个地方在释放它。治法的方向也就一个，要做的只是让同一块内存只被释放一次，而负责释放的只有一处代码。配套的 `fixed.cpp` 给了三种做法。

仍然用裸指针的时候，`delete` 之后咱们立刻把指针置成 `nullptr`。按标准的说法，操作数是空指针的时候，析构函数是不会被调用的，释放函数调不调用是未指定的，咱们实测的结果是什么都没发生。那之后哪怕咱们再手滑释放一次，也不会出事的。它管得住的是同一个指针，管不住两个指针指向同一块内存的场面。

```cpp
int* p = new int(42);
delete p;
p = nullptr;  // delete 空指针是无操作,之后谁再 delete p 都没事
delete p;
```

咱们更省心的做法是把所有权交给 `unique_ptr`，释放写在它的析构函数里，整个程序里会去 `delete` 它的代码也就一处。

```cpp
auto p = std::make_unique<int>(42);
// 离开作用域时 unique_ptr 自己释放,代码里没有手写的 delete
```

真实来路里带着资源成员的类，您要做的选择是有几份所有权。不想让拷贝存在的话，您就用 `= delete` 把拷贝构造和拷贝赋值删掉，想另起一份的，您各自构造一个，想转手的话就用移动。想每个副本各有一块的，您可以自己写深拷贝，更省事的做法是把成员换成 `std::string` 或者 `std::vector`，它们拷贝的时候各复制一份内存，析构的时候各释放各的。`fixed.cpp` 里 `SessionLocked` 和 `SessionSimple` 演的是这两类写法，跑起来的退出码是 0。

配套代码放在了 `code/volumn_codes/crash-lab/04-double-free/`，目录里的三个可执行文件 `crash`、`variant`、`fixed`，您构建好之后挨个跑一遍，再按上面的 GDB 命令停一次。[下一案](05-unique-ptr-owns-array.md)咱们看一个只差一对中括号的写法:`unique_ptr<T>` 管住了 `new T[n]`，三个元素只析构了一个，释放的地址还错了。

## 参考

- [C++ 标准草案的 `[expr.delete]`](https://eel.is/c++draft/expr.delete)
- [cppreference: delete expression](https://en.cppreference.com/w/cpp/language/delete)
- [glibc 的 malloc.c](https://sourceware.org/git/?p=glibc.git;a=blob;f=malloc/malloc.c;hb=HEAD)
- [tcache 键随机化下的双释放绕过](https://mdr.skyeye.qianxin.com/forum/share/5012)，奇安信攻防社区，梳理了 glibc 2.34 起记号改成随机值的前后
