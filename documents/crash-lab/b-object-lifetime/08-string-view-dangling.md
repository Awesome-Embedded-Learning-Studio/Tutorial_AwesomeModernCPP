---
title: "借来的字符串，主人已经走了:string_view 接了临时 string"
description: "等号右边造出临时的 std::string，左边用 string_view 借它的字符，语句一结束临时对象销毁，string_view 还指着原处。短字符串存在临时对象自己的栈空间里，读到原值，连跑五次都侥幸。换 64 个字符的长字符串，字符在堆上，前 16 个字节被 tcache 的指针和记号盖掉，后面 48 个还在。把临时对象挪进被调用的函数，栈帧被后面的调用复用，两个字符全变。三种模式退出码都是 0。ASAN 分别报 stack-use-after-scope、heap-use-after-free、stack-use-after-return。clang++ 报 -Wdangling-gsl，g++ 不报。治本给字符安一个有名字的主人。"
chapter: 15
order: 8
difficulty: intermediate
platform: host
reading_time_minutes: 13
tags:
  - host
  - cpp-modern
  - intermediate
  - 内存管理
  - 类型安全
prerequisites:
  - "卷一·ch04: 指针基础"
related:
  - "悬垂指针:释放之后,指针还活着"
  - "同一块内存，我释放了两次:double free"
cpp_standard: [11, 17]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 借来的字符串，主人已经走了:string_view 接了临时 string

这一案写给用过 `std::string_view` 的您。您也许拿它接过等号右边造出来的临时字符串，也许拿它接过一个函数返回的 `string_view`，而那个函数自己造的临时 `string` 早就没了，两种接法都在本案的范围里。您手边有 g++ 或者 clang++，有 GDB 的话可以跟着看它到底指着哪里。您读完这篇就能说出它为什么有时读得到原值，有时读到的是半截乱码，也知道该在哪里给字符安一个有名字的主人。

## 把它造出来

咱们要造的案子，起因只有一行:等号右边造出来的是一个临时的 `std::string`，左边的 `std::string_view` 只是从它那里借来了字符的地址和长度，等整条语句结束的时候，右边那个临时对象就销毁了。配套代码放在了 `code/volumn_codes/crash-lab/08-string-view-dangling/`，`short` 模式演的是这一行加上一次事后访问，下面贴的是 `crash.cpp` 里 `run_short` 这个函数的开头三行:

```cpp
std::string_view sv = std::string("hi");  // 临时 string,整条语句末尾销毁
noise();
print_view("after noise:", sv);
```

咱们在片段里省去了中间一行打印 `temporary is gone` 的 `printf` 和打印函数的定义。

```text
temporary is gone
after noise: sv.data() = 0x7ffef9186400, sv.size() = 2, sv = [hi]
still running
```

拿到的退出码是 0，读到的也还是 `hi`，咱们连跑的五次读到的都是 `hi`。您要是只跑过这么几次，多半要以为代码是没有错的。咱们把这个侥幸放到 GDB 里看清楚，断点下在配套代码的 39 行，也就是调用 `print_view` 之前的那一行:

```text
(gdb) p sv
$1 = "hi"
(gdb) p &sv
$2 = (std::string_view *) 0x7fffffffd580
(gdb) p sv._M_str
$3 = 0x7fffffffd5a0 "hi"
```

`_M_str` 是 libstdc++ 里 `string_view` 存字符地址的那个成员。咱们把 `sv` 自己住的 `0x7fffffffd580` 和它指着的 `0x7fffffffd5a0` 摆在一起看，差的是 32 个字节，前者是 `run_short` 的栈帧，后者是同一帧里往前数 32 个字节的地方，那就是临时 `string` 对象待过的位置。对象已经没了，栈上的那 32 个字节却还没有人去写，所以那儿的两个字符也就原封不动了。咱们再开 ASAN 看一眼，它是消毒器里最常用的一种，编译的时候咱们加上的是 `-fsanitize=address`，程序访问了不该访问的内存时它会当场报错。它的报告把这块位置画得更直白，会告诉你被读的地址落在 `run_short` 栈帧里一个 32 字节的无名对象里。

## 短字符串住在对象自己身上

侥幸有它自己的道理，而原因和 `std::string` 存放字符的方式有关。libstdc++ 的 `std::string` 对象占 32 个字节，15 个字符及以内的时候，字符就直接存在对象自己内部的那块小空间里，这个做法的行话叫小字符串优化。到了 16 个字符，对象内部放不下了，字符也才搬到了堆上。咱们拿 14 到 17 个字符各造了一个 `string`，咱们让每个长度单独跑一次程序，看字符的地址是不是落在对象的内部。咱们把这个实验和下面一个引用对照实验都放在了 `probe` 这个程序里，构建出来的 `probe` 和 `crash` 是放在同一个配套目录下的，`./probe sso 14` 到 `./probe sso 17` 各跑一次得到的就是下面四行:

```text
len=14  object at 0x7ffca39a43d0, chars at 0x7ffca39a43e0, chars inside the object (stack)
len=15  object at 0x7ffc92206bd0, chars at 0x7ffc92206be0, chars inside the object (stack)
len=16  object at 0x7fff90d466c0, chars at 0x5f1920cdb020, chars on the heap
len=17  object at 0x7ffc3e842670, chars at 0x56e4dbc50020, chars on the heap
```

咱们回到 `short` 模式。`"hi"` 的长度只有两个字符，所以字符一直在临时对象的栈空间里，而 `noise()` 是 `run_short` 调进来的函数，它的栈帧排在更低的地址上，盖不到 `run_short` 自己的地盘。侥幸的条件就是刚才说的两条:字符短到留在了栈上，而且事后没有别的调用复用 `run_short` 的栈帧。咱们把第二条破坏掉看看。

## 把临时对象挪进被调用的函数

咱们用 `nested` 模式让另一个函数来造那个临时 `string`，它返回的 `string_view` 指着自己栈帧里的字符。等那个函数返回了，那块栈就腾给了后面的调用:

```cpp
__attribute__((noinline)) static std::string_view make_view() {
    return std::string_view{std::string("hi")};
}

std::string_view sv = make_view();
another_call();
print_view("after another call:", sv);
```

片段里咱们省去了中间一行打印 `helper has returned` 的 `printf`。`make_view` 和 `another_call` 头上咱们加了 `noinline` 属性，它拦住的是编译器把函数内联掉这件事，内联了就没有被调用函数自己的栈帧了。咱们的代码是 `-O0` 编的，咱们实测过这个等级下不加它也不会被内联的，可读者要是开了优化再跑，g++ 在 `-O2` 下内联掉的恰好就是 `make_view`，实验也就不成立了。

```text
helper has returned
after another call: sv.data() = 0x7ffe2cfce1e0, sv.size() = 2, sv = [??]
still running
```

这回两个字符都没了。咱们让 GDB 在调用打印函数之前停下，也就是配套代码的 66 行，`sv` 指着的两个字节是 `0x2e 0x2e`，那是 `another_call` 里一个 512 字节的缓冲区填进去的句点，`another_call` 干的事就是在栈上开这么一块缓冲区并用句点填满它。可咱们再在打印函数的入口停一次，同一个地址上的两个字节已经变成了 `0x02 0x00`:

```text
[1] at line 66, before print_view is called: 0x7fffffffd570:	0x2e	0x2e
[2] at print_view entry, after the call frame is set up: 0x7fffffffd570:	0x02	0x00
```

句点是在调用打印函数的这一步被盖掉的，函数的调用栈本身就落在了这块已经没人管的地盘上。所以打印函数读到的两个字节是 `0x02` 和 `0x00`，它们都不是可打印的字符，咱们的打印函数把它们显示成了问号，`sv.size()` 倒是还认认真真地记着长度 2。咱们看到的是同样的疏忽，仅仅因为临时对象换了个地方住，结局就从侥幸变成了错数据，而且这块栈每被一次函数调用经过，上面的内容就会再换一次。

## 换成长字符串，尸体只剩半截

咱们用 `long` 模式把字符串换成 64 个 `L`，字符住到了堆上:

```text
temporary is gone
after noise: sv.data() = 0x610d271f5020, sv.size() = 64, sv = [?q???????}C?????LLLLLLLLLLLLLLLLLLLLLLLLLLLLLLLLLLLLLLLLLLLLLLLL]
still running
```

前 16 个字符坏了，后面 48 个 `L` 还好好的。这个形状您在 [double free 那一案](../a-memory-safety/04-double-free.md)里见过:临时的 `string` 析构的时候把堆还了回去，那块内存被 glibc 收进了它的 tcache，也就是线程自己的空闲块缓存，新还回来的块挂在链表头，头 8 个字节被写上了指向下一个空闲块的指针，再 8 个字节被写上了记号。咱们用 GDB 在同一个位置停下来，`sv._M_str` 指着的内存是这样的:

```text
(gdb) x/4gx sv._M_str
0x55555556d020:	0x000000055555556d	0x336aa57e71bf4b08
0x55555556d030:	0x4c4c4c4c4c4c4c4c	0x4c4c4c4c4c4c4c4c
```

咱们看，第一个 8 字节 `0x000000055555556d` 就是块地址右移 12 位的结果，紧跟在后面的 8 字节 `0x336aa57e71bf4b08` 是随机记号，再往后的 `0x4c` 正是大写字母 `L`。所以 `string_view` 长长的 64 个字符里，只有没被这两段盖住的后 48 个保住了原样。

| 模式 | 字符原来住在哪 | 退出码 | 读到的 |
|---|---|---|---|
| `short` | 临时对象的栈空间 | 0 | `hi`，原值 |
| `nested` | 被调用函数的栈帧 | 0 | 两个问号，栈被后来的调用复用 |
| `long` | 堆 | 0 | 前 16 个字节乱码，后 48 个 `L` |

咱们上面跑过的模式，没有一个让进程倒下的，三种模式咱们各连跑了八次，拿到的退出码都是 0。前面说的 `short` 连跑五次，那五次是专门去数读到的内容的，和这里的八次是两回事。`std::string_view` 记的只是一对指针和长度，它没有能力知道自己借的东西还在不在。

## ASAN 给三种结局各起了一个名字

咱们开 ASAN 把三种模式各跑一遍，下面咱们只贴 `short` 的报告，另外两份的格式和它是同一套，咱们在后面用几句话转述。贴出来的报告咱们做了删节:长路径缩成了 `.../08-string-view-dangling/`，`main`、libc 和 `_start` 的帧截去了，报告前面重复的程序输出行、末尾的提示行、用一句话写下出错位置的汇总行、以及把内存布局画成字节的影子内存段也截去了，其余的部分是原样的。`short` 报的是 stack-use-after-scope，报告把栈帧里的对象一个个列了出来，被读的地址落在一个没名字的 32 字节对象里，那就是临时的 `string`:

```text
==160==ERROR: AddressSanitizer: stack-use-after-scope on address 0x7affc84f0070 at pc 0x617c778bb47c bp 0x7ffde9b82780 sp 0x7ffde9b82770
READ of size 1 at 0x7affc84f0070 thread T0
    #0 0x617c778bb47b in print_view .../08-string-view-dangling/crash.cpp:20
    #1 0x617c778bb8c5 in run_short .../08-string-view-dangling/crash.cpp:39

Address 0x7affc84f0070 is located in stack of thread T0 at offset 112 in frame
    #0 0x617c778bb737 in run_short .../08-string-view-dangling/crash.cpp:35

  This frame has 3 object(s):
    [48, 49) '<unknown>'
    [64, 80) 'sv' (line 36)
    [96, 128) '<unknown>' <== Memory access at offset 112 is inside this variable
```

咱们看 `long` 报的是 heap-use-after-free，释放的位置指明了是 `basic_string` 的析构函数在 43 行干的，分配的 65 个字节就是 64 个 `L` 加上结尾的零。`nested` 报的是 stack-use-after-return，它说那块地址在 `make_view` 的栈帧里，而那个栈帧已经返回了。三份报告各自把行号、栈帧和分配的位置都指了出来，`short` 指的是 36 行 `sv` 的声明旁边那个无名对象，`long` 指的是 43 行的临时 `string`，`nested` 指的是 `make_view` 已经返回的栈帧。

## 编译器这边，clang 报，g++ 不报

咱们把 `crash.cpp` 交给两个编译器，`-Wall -Wextra` 都是开着的，g++ 给的是零条警告，clang++ 报了两条，类别写的是 `-Wdangling-gsl`，下面的路径前缀已缩成文件名，源代码行下面那一行用来指示位置的符号也截去了:

```text
crash.cpp:36:27: warning: object backing the pointer will be destroyed at the end of the full-expression [-Wdangling-gsl]
    36 |     std::string_view sv = std::string("hi");  // 临时 string,整条语句末尾销毁
crash.cpp:43:27: warning: object backing the pointer will be destroyed at the end of the full-expression [-Wdangling-gsl]
    43 |     std::string_view sv = std::string(64, 'L');  // 超过 15 字节,字符在堆上
2 warnings generated.
```

clang 的静态检查工具 clang-tidy 也报了两处，用的是它的 `bugprone-dangling-handle` 检查项，原话写的是 `std::basic_string_view outlives its value`。用 g++ 的工程想让编译器帮忙的话，在 g++ 这边暂时是指望不上的，能靠的只有 clang-tidy，再不然就是把 ASAN 挂进测试里去了。g++ 那边咱们另试了 `-Wdangling-pointer`，得到的同样是零条。

## 标准怎么说

标准在 `[class.temporary]` 里写的是很直白的，临时对象在它所在的完整表达式的最后一步销毁。同一节还列了几种让临时对象多活一会儿的情形，其中一种就是引用直接绑定到临时对象上的时候。所以 `const std::string& ref = std::string("hi")` 这样的写法是合法的，那个临时对象的寿命也就被延长到了和 `ref` 一样长。而 `std::string_view` 是靠 `string` 的转换函数拿到指针的一个值类型，多活一会儿的待遇也就轮不到它了。咱们把上面说的两种写法放在同一个函数里跑过，就是配套目录里 `./probe ref` 跑的那个，`ref` 读到的是 `hi`，这是标准保证的，`sv` 读到的也是 `hi`，这是栈还没被盖住的侥幸。

::: warning
`string_view` 借来的东西只要没有名字的主人，读到什么全看那块内存后来被谁用过，咱们这一案里它被后来的函数调用一层层盖过去，测试碰巧过线不代表代码是对的。
:::

## Windows 那一半还没有记录

这一案的 Windows 结局还没有实测记录。MSVC 的 `std::string` 内部怎么安排、堆块释放后长什么样，笔者都没在 MSVC 上验证过，这里也就不贴输出了。

## 治本:给字符安一个有名字的主人

`string_view` 的本分是借用，它自己是不存字符的，而能借的前提是那些字符活得比它久。咱们看配套的 `fixed.cpp` 给的三种写法。头一种是把 `string` 写成有名字的变量，然后让 `string_view` 去借它的，销毁顺序也就由作用域管着了，`string_view` 也就不会比主人活得久了。第二种是函数要交出一段文本的时候返回 `std::string`，这样所有权就跟着交到调用方手里了，函数交出的就不再是像前面那样还在借的 `string_view` 了。第三种是确实只想借用的时候，调用方把主人当参数传了进来，函数从传进来的对象上切一段借出去。

```cpp
std::string owner = "hi";       // 有名字的 string,离开作用域才销毁
std::string_view sv = owner;    // 借用
```

```text
fix 1: sv = [hi], still alive after the statement
fix 2: function hands out an owner, sv = [hi]
fix 3: borrow with the owner in sight, part = [he]
every view has its owner alive, exit code will be 0
```

原来那样的写法什么时候还能用? 那一行本身的未定义行为不会因为长度而消失，所以咱们能免则免。读起来像合法的只有一种相近的情形，那就是引用直接绑定临时对象的时候。两种写法挨在一起的时候，不同的只是左边的类型。

配套代码放在了 `code/volumn_codes/crash-lab/08-string-view-dangling/`，`crash` 带的那个参数选的是 `short`、`long` 或者 `nested`，您构建好以后三种都跑一遍。[下一案](09-memset-wipes-vptr.md)还在对象生存期这一类，`memset` 把对象归零，虚表指针也跟着没了，抹掉的是头八个字节。

## 参考

- [C++ 标准草案的 `[class.temporary]`](https://eel.is/c++draft/class.temporary)
- [cppreference: std::basic_string_view](https://en.cppreference.com/w/cpp/string/basic_string_view)
- [clang-tidy: bugprone-dangling-handle](https://clang.llvm.org/extra/clang-tidy/checks/bugprone/dangling-handle.html)
