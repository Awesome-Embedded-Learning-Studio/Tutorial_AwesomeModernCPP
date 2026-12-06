---
title: "GDB 与 LLDB"
description: "两个有病的小程序带 GDB 入门：-g 的构建、条件断点、看变量、finish 抓返回值、bt 和 frame 翻崩溃的调用栈，LLDB 的定位和命令怎么对应"
chapter: 7
order: 1
tags:
  - host
  - cpp-modern
  - intermediate
  - 实战
difficulty: intermediate
platform: host
cpp_standard: [20]
reading_time_minutes: 20
prerequisites:
  - "vol7 ch02 02: FetchContent 与 CPM.cmake"
  - "vol7 engineering-intro 01: 从一个文件到用上一个库"
  - "vol7 engineering-intro 02: 一个 C++ 项目从写完到交付"
  - "vol7 ch00 04: CMakePresets.json——从 cmake -D 老式到 --preset 可复现"
  - "vol7 ch00 05: Modern CMake 项目结构：目录怎么摆，CMakeLists 怎么分"
related:
  - "一个 C++ 项目从写完到交付"
  - "CMakePresets.json——从 cmake -D 老式到 --preset 可复现"
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# GDB 与 LLDB

第 2 章咱们把别人的库接进了工程，fmt 用 FetchContent 拉下来，跟自己的代码一起编（[FetchContent 与 CPM.cmake][fetch-cpm]）。章号在这里交代一下：这一卷的章从 0 编起，第 0 章是三篇导论，第 1 章讲构建与 CMake，第 2 章讲依赖与包管理，第 3 章就是本篇所在的章，管调试。程序的行为和您想的不一样，或者干脆崩了，原因藏在跑着的程序里，这一章的工具负责把它翻出来。

本篇是这一章的起步。咱们用两个有病的小程序把 GDB 从头用一遍：程序编成什么样子调试器才吃得下，断点怎么设，变量怎么看，函数的返回值怎么抓，崩溃了怎么把调用栈翻出来。GDB 之外还有一件同类的工具 LLDB，咱们把它的定位和命令对应交代清楚。您读完这一篇，手上就有一套能对单线程程序下手的调试动作了。

## print 报得出不对，答不出为什么

调试器要对付的毛病，导论里咱们见过一回（[从换一台电脑到交给用的人][intro-one]）。greet.cpp 里的“你好，”被换成“你好 ”，全角逗号换成了空格，接口没变，`-Wall -Wextra` 全开着，编译一声不吭，程序照常跑。test_greet 报了不对，它的输出是这样的：

```terminal
$ ./test_greet
greet("世界") 得到 "你好 世界！"，期望 "你好，世界！"
```

检查程序说的是对不对，为什么不对，它答不上来，得咱们自己找。

想知道为什么，咱们手上还有 print 大法：在代码里塞一行 `std::cout << c << '\n';`，把想看的值在跑的时候打出来。办法能用，麻烦也摆在眼前。看一个值，动一轮代码，加一行，重新编译，跑一遍，看完还得把那行删掉。想多看一个值，再来一轮。而且值是跑过去就过去的：程序跑完，那一刻的现场就没了，想再确认一眼，只能再跑一遍。

碰上崩溃，print 更是够不着。咱们把示例程序 crash 裸跑一遍：

```terminal
$ ./crash
bash: line 83: 635733 Segmentation fault         ./crash 2>&1
[exit 139]
```

程序自己一行输出都没有。咱们把这几行读一遍。Segmentation fault 是段错误。程序访问了不该访问的内存，操作系统就把这个信号发给程序，crash 死在这一下上。bash 把程序死于信号这件事报了出来，[exit 139] 是实测记录里跟着的退出码。输出第一行开头的 bash: line 83: 和命令行末尾的 `2>&1`，是录制会话时留下的痕迹，跟程序本身无关。想在崩之前看一眼传进去的值，咱们得把 print 塞在崩点前面才来得及，塞哪儿，得靠猜。

做这件事有专门的工具，就是调试器。[一个 C++ 项目从写完到交付][intro-two] 里给过它的定位：断点让程序停在某一行，单步让它一次走一行，看变量，是停在半路的时候把值显示出来。落到实处，它是一个咱们让它停它就停、停下来随咱们看的工具：程序停在指定的位置，咱们往里面看变量、看调用关系，看完让它接着跑。单步，本篇的会话没有用上，咱们用断点直接跳到出事的位置，比一行一行走快。导论里只交代了它的定位，本篇咱们把它用起来。

材料是两个配套的小程序，一个犯逻辑病，一个犯崩溃。犯逻辑病的叫 vowels，数一个英文单词里的元音字母。您看，它跑得好好的：

```terminal
$ ./vowels
visualization 里有 6 个元音字母
```

输出、退出码，样样正常，只有报的数不对：visualization 里的元音是 7 个，它报 6 个。犯崩溃的就是上面那个 crash，三层函数调用，把一个空指针一路传到最里面解引用。咱们挨个看。

## 调试器要吃带调试信息的构建

调试器读的是可执行文件。默认编出来的文件里装的是机器指令，没有源码的行号，也没有变量名。`-g` 让编译器把调试信息一并写进可执行文件：哪条指令对应源码哪一行，哪个变量叫什么名字，都记在里面。调试器拿着它，才能把 0x21f1 这样的地址说成 vowels.cpp 第 5 行。往后咱们贴会话时，行号能跟源码一一对上，就是 `-g` 在场干活的证据。

`-O0` 把优化关掉，写在命令里是把它说在明处。优化开着的时候，编译器会重排和合并指令，机器实际走的路径跟源码对不上，断点停下的位置会飘。调试的时候咱们要的是程序走的路径跟源码对得上，停在第 5 行，源码第 5 行就是它正在做的事。

这套口味跟构建的档位是一回事。第 1 章配 preset 的那一篇（[CMakePresets.json][presets]）里咱们配过 debug 和 release 两档，还把两档的构建文件翻出来对过：debug 档的编译命令带 `-g`，release 档带 `-O3 -DNDEBUG`，preset 里写的 CMAKE_BUILD_TYPE，真的流到了编译器手里。调试会话对着 debug 档的构建做，发布用别的档，两种构建怎么切换，那篇讲过。本篇的两个小程序是单文件，导论起点那篇的一条 g++ 就够用，走 CMake 反而多余，编译命令直接敲，口径跟 debug 档一致，两个程序各一条：

```terminal
$ g++ -std=c++20 -g -O0 -Wall -o vowels vowels.cpp
$ g++ -std=c++20 -g -O0 -Wall -o crash crash.cpp
```

`-std=c++20` 和 `-Wall` 咱们在导论里就见过：标准写明，常用警告都开着。能被警告抓住的问题，编译那一段就报了，轮不到调试器出场。警告抓不住的，导论里行为改坏那次就是例子，咱们得等程序跑起来才看得出毛病，那时候就轮到调试器了。

::: details 《一个 C++ 项目从写完到交付》里讲过调试信息
[一个 C++ 项目从写完到交付][intro-two] 交代过：调试器能把机器码对回源码的行号和变量名，靠的是编译时写进可执行文件的调试信息，咱们调试的时候一般用不优化、带调试信息的构建，发布用另一个。本篇的 `-g -O0`，就是那句话落到命令行上的样子。
:::

## 找逻辑病：让程序停在出事的那一刻

咱们把 vowels 的源码全文贴出来，配套示例就是它，住在 `code/examples/vol7/debugging/vowel-count/` 目录下：

```cpp
#include <iostream>
#include <string>

bool is_vowel(char c) {
    return c == 'a' || c == 'e' || c == 'i' || c == 'o';
}

std::size_t count_vowels(const std::string& text) {
    std::size_t count = 0;
    for (char c : text) {
        if (is_vowel(c)) {
            ++count;
        }
    }
    return count;
}

int main() {
    const std::string text = "visualization";
    std::cout << text << " 里有 " << count_vowels(text) << " 个元音字母\n";
    return 0;
}
```

咱们看结构，是两层。is_vowel 收一个字符，判它是不是元音，判的依据就是第 5 行那串比较，count_vowels 把 text 的字符挨个送进去，is_vowel 返回 true 一次，count 就加一。

程序报 visualization 里有 6 个元音字母。咱们自己数一遍：v、i、s、u、a、l、i、z、a、t、i、o、n，元音是 i、u、a、i、a、i、o，7 个。程序少报了一个。哪一次判断出错、错在哪个字符上，咱们从输出里看不出来。print 大法查这个也行，代价是改一轮代码看一眼，咱们直接进 GDB。

进 GDB，会话从头到尾贴在下面。`(gdb)` 是 GDB 的提示符，跟 shell 里 `$` 的地位一样，咱们在它后面敲命令。头一段：

```text
$ gdb -q ./vowels
Reading symbols from ./vowels...
(gdb) list 4,11
4	bool is_vowel(char c) {
5	    return c == 'a' || c == 'e' || c == 'i' || c == 'o';
6	}
7
8	std::size_t count_vowels(const std::string& text) {
9	    std::size_t count = 0;
10	    for (char c : text) {
11	        if (is_vowel(c)) {
(gdb) break is_vowel if c == 'u'
Breakpoint 1 at 0x21f1: file vowels.cpp, line 5.
(gdb) run
Starting program: /tmp/dbg2.XtBNOB/vowels

This GDB supports auto-downloading debuginfo from the following URLs:
  <https://debuginfod.archlinux.org>
Enable debuginfod for this session? (y or [n]) [answered N; input not from terminal]
Debuginfod has been disabled.
To make this setting permanent, add 'set debuginfod enabled off' to .gdbinit.
[Thread debugging using libthread_db enabled]
Using host libthread_db library "/usr/lib/libthread_db.so.1".

Breakpoint 1, is_vowel (c=117 'u') at vowels.cpp:5
5	    return c == 'a' || c == 'e' || c == 'i' || c == 'o';
```

咱们一条一条看。`gdb -q ./vowels` 进会话，`-q` 是安静模式，GDB 的开场介绍不打，第一行直接就是 Reading symbols from ./vowels...，GDB 在这一行里读的，就是上一节讲 `-g` 时写进文件的调试信息。`list 4,11` 把源码第 4 到 11 行带着行号显示出来，范围正好把 `is_vowel` 整个函数和 `count_vowels` 的开头看全。GDB 会话里看得到带行号的源码，靠的就是调试信息里记的行号，行号跟 .cpp 文件对得上，`-g` 在场就有了证据。

`break is_vowel if c == 'u'` 设了一个带条件的断点。is_vowel 每个字符都会进一次，visualization 有 13 个字符，不带条件的话，咱们得连着按十几回让它继续。条件 c == 'u' 让断点只在参数是 u 的那次停。GDB 回了一行：断点编号 1，落在 vowels.cpp 第 5 行，就是 is_vowel 函数体那一行，0x21f1 是它落在程序里的位置。条件挑哪个字符，您自己定，断点停下的那一刻，is_vowel 对那个字符的判决当场就能看到。咱们在实测会话里把条件定在 u，下面的走向就从 u 开始。

::: details 条件断点的条件写成什么样
条件写成一个表达式，GDB 在断点每次命中时求它的值，值是真的那次才停。本篇咱们用的是 c == 'u'，拿参数做比较。换别的表达式，思路一样：让 GDB 每次命中时求值，真才停，假就放行。表达式里能用的变量，就是断点位置咱们看得见的那些。
:::

`run` 把程序跑起来。中间插进来几行，咱们认一下：GDB 问要不要启用 debuginfod，一种从服务器自动下载调试信息的服务，实测的会话里答了 n，接着往下走。

Thread 两行是 GDB 加载线程调试库的报告，本篇的程序是单线程，跟咱们要看的东西无关。您自己跑会话时，GDB 要是也这么问，答 n 就行，不影响要看的任何东西。嫌每回都问，输出里那行 `To make this setting permanent` 也给了做法：把 `set debuginfod enabled off` 写进 .gdbinit 文件。这个文件是 GDB 启动时读的初始化文件，默认在您的主目录，照 GDB 自己说的，这一问以后就不出现了。

然后断点命中，程序停在 is_vowel 里，GDB 把现场报了出来：停在 is_vowel，参数 c 的值是 117 'u'。117 是字符 u 的 ASCII 编码，GDB 把数值和字符两种样子一起给了。u 是 visualization 里第 4 个字符，咱们就停在把 u 送进来判定的这一次。接着往下敲：

```text
(gdb) print c
$1 = 117 'u'
(gdb) finish
Run till exit from #0  is_vowel (c=117 'u') at vowels.cpp:5
0x0000555555556279 in count_vowels (text="visualization") at vowels.cpp:11
11	        if (is_vowel(c)) {
Value returned is $2 = false
(gdb) print count
$3 = 1
(gdb) continue
Continuing.
visualization 里有 6 个元音字母
[Inferior 1 (process 636088) exited normally]
```

`print c` 把 c 的值打出来。打出来的值前面带着 $1，这是 GDB 给每次求值的结果编的号，会话里编号往下排。`finish` 让程序把当前函数跑完、停在返回的那一刻，输出有四行。头一行 Run till exit from #0 报的是从 is_vowel 退出来，第二行回到 count_vowels，停在调用的第 11 行，text 的值也顺带印在那一行上。第三行把第 11 行源码重打了一遍，最后一行 Value returned is $2 = false，报的是返回值。返回值也占一个编号，排到 $2。u 送进 is_vowel，is_vowel 给了 false，咱们当场就看见了。

`print count` 看累加器，咱们拿到 $3 = 1。程序处理到 u 的时候，count 停在 1。这个数对得上：visualization 的头四个字符是 v、i、s、u，前面只有 i 算进了元音，数到此刻是 1。`continue` 让程序接着跑，跑到退出，输出还是 6 个元音字母。病还在，调试器只负责看，不改程序一行。Inferior 1 是 GDB 给被调试进程的编号，括号里的 636088 是它的进程号，程序正常退出了。

`continue` 和 `finish` 都让程序接着跑，远近不一样。continue 一口气跑到下一个断点或者程序结束，本例没有别的断点，它一口气跑到了退出。finish 只把当前函数跑完就停下，把咱们送回调用它的那一行，上面会话里它停在 count_vowels 的第 11 行，正是调用发生的地方。

病根到这儿不用猜了。两样证据都在眼前：is_vowel 收到 u，判了 false，count 停在 1。咱们回头对着源码第 5 行看：

```cpp
return c == 'a' || c == 'e' || c == 'i' || c == 'o';
```

比较串里有 a、e、i、o，没有 u。病根就是它，漏了一个字母。把 u 补进比较，vowels 报的数就和咱们自己数的一样了。

修完了怎么验？重新编译，把会话重走一遍：条件断点还是停在 u 进来的那一次，finish 的返回值变成 true，count 会接着往上加。会话就是复查的地方，改没改对，命令会告诉咱们。

GDB 的常用命令都有短名：break 写 b，run 写 r，print 写 p，continue 写 c，list 写 l，敲短名和敲全名一个效果。本篇贴的会话用全名，您自己敲的时候用哪个都行。

## 看崩溃：调用栈把出事的路径摆出来

咱们把 crash 的源码全文也贴出来，配套示例住在 `code/examples/vol7/debugging/crash-lab/` 目录下：

```cpp
#include <cstddef>
#include <iostream>

int first_value(const int* data, std::size_t n) {
    return data[0];
}

int run_report(const int* data, std::size_t n) {
    const int value = first_value(data, n);
    std::cout << "第一项是 " << value << '\n';
    return 0;
}

int main() {
    const int* data = nullptr;
    const std::size_t n = 0;
    return run_report(data, n);
}
```

咱们把三层调用从外往里看一遍。main 里 data 是一个空指针（nullptr），n 是 0。main 把它们交给 run_report，run_report 原样传给 first_value。first_value 里 return data[0]，拿空指针解引用，程序死在这一行。

输出那行 std::cout 排在崩点后面，没轮到它跑，所以裸跑一行输出都没有。想看 data 在各层是什么值，print 得塞在崩点前面才来得及，塞哪儿得靠猜。在 GDB 里跑，程序崩的那一刻就地停下，咱们站在崩溃的位置上往回看。会话全程如下：

```text
$ gdb -q ./crash
Reading symbols from ./crash...
(gdb) run
Starting program: /tmp/dbg.Rqq7Ef/crash

This GDB supports auto-downloading debuginfo from the following URLs:
  <https://debuginfod.archlinux.org>
Enable debuginfod for this session? (y or [n]) [answered N; input not from terminal]
Debuginfod has been disabled.
To make this setting permanent, add 'set debuginfod enabled off' to .gdbinit.
[Thread debugging using libthread_db enabled]
Using host libthread_db library "/usr/lib/libthread_db.so.1".

Program received signal SIGSEGV, Segmentation fault.
0x0000555555555169 in first_value (data=0x0, n=0) at crash.cpp:5
5	    return data[0];
(gdb) bt
#0  0x0000555555555169 in first_value (data=0x0, n=0) at crash.cpp:5
#1  0x0000555555555190 in run_report (data=0x0, n=0) at crash.cpp:9
#2  0x00005555555551f9 in main () at crash.cpp:17
(gdb) frame 2
#2  0x00005555555551f9 in main () at crash.cpp:17
17	    return run_report(data, n);
(gdb) info locals
data = 0x0
n = 0
(gdb) frame 1
#1  0x0000555555555190 in run_report (data=0x0, n=0) at crash.cpp:9
9	    const int value = first_value(data, n);
(gdb) print data
$1 = (const int *) 0x0
(gdb) quit
A debugging session is active.

	Inferior 1 [process 635759] will be killed.

Quit anyway? (y or n) [answered Y; input not from terminal]
```

`run` 跑起来，程序收到 SIGSEGV，停了。Program received signal SIGSEGV, Segmentation fault. 是 GDB 的报告：程序收到段错误信号，GDB 把它截住，程序停在收到信号的那一刻，没有像裸跑那样直接死掉。紧接着 GDB 报出停在哪儿：first_value，参数 data=0x0、n=0，第 5 行，正是 data[0] 那一行。咱们还没敲任何查看的命令，崩的函数和参数值已经摆在眼前了。

`bt` 是 backtrace 的缩写，打印调用栈。程序每调一层函数，这次调用的现场，从哪儿调的、传了什么参数，就在栈上记一层，函数返回的时候靠它找回去的路。新调用的那层摞在上面，返回时从最上面一层层退掉，调得越晚的退得越早，这样的结构叫栈。咱们把本例的三层从上往下读：

- #0 是 first_value，data=0x0、n=0，第 5 行，出错的那一层。
- #1 是 run_report，data=0x0、n=0，第 9 行，调用 first_value 的地方。
- #2 是 main，第 17 行，调用 run_report 的地方。

每一层叫一帧（frame），bt 的输出里每个 # 号就是一帧。#0 是栈顶，也是出错的那一帧。号往上数，一层比一层靠外，直到 main。咱们看参数值，传参的两层都带着：空指针从 main 传给 run_report，再传给 first_value，一路的路径全在栈上。每帧末尾 at crash.cpp:5 这样的行号标注，跟前面 list 打出来的行号同出一个来源，都记在调试信息里。栈能把机器地址说成函数名和行号，靠的还是 `-g`。

`frame 2` 切到 2 号帧，GDB 把那一帧重报一遍，main 的当前行是第 17 行。咱们切过去之后，看变量的命令查的就是 main 名下的变量。`info locals` 列出当前帧的局部变量：data 是 0x0，n 是 0。空指针的出生地就在 main，源码第 15 行那句 `const int* data = nullptr`。

`frame 1` 切到 run_report 帧。`print data` 给出 $1 = (const int *) 0x0：data 是指向 const int 的指针，值是空。它从 main 出生，经 run_report 转手，first_value 拿它去解引用。一路上每一层的值，咱们把栈翻到哪层，就能看到哪层。

细看 first_value 的签名，咱们还能发现一件事：它收到了 n，函数体里却没拿 n 做任何检查，data[0] 一伸手就出去了。n 是 0，就算 data 不是空指针，data[0] 取的也是一个不存在的元素。空指针是崩溃的直接原因，n 没用上，是躲在旁边的另一个毛病。

会话咱们用 `quit` 收尾。退出的时候 GDB 提醒：被调试的程序还没跑完，退出 GDB 会把它杀掉，Inferior 1 [process 635759] will be killed，问确定退出吗。答 y，会话结束。

程序崩在 GDB 手里，现场是保住的：崩在哪一帧、传参那两层的参数值、每层调用停在哪一行，bt 一条命令全列出来，咱们想细看哪一帧就 frame 过去，想回到出错的那一帧，frame 0 就回去了。崩的位置和病根的位置，还不一定在同一处：崩在 first_value 的 data[0]，病根是 main 里那个 nullptr。从 #0 往上翻帧，翻到值开始不对的那一层，病根多半就住在那一带。本例里翻到 #2 就到头了，data 一进 main 就是空的。

咱们把两遍会话放在一起看，走的路子是同一条：让程序停在有问题的那一刻，然后看。逻辑病是让它停在函数里，看参数和返回值。崩溃是让它停在信号上，看栈和每一层的变量。停在信号上之后，第一件事是 bt，栈把从 main 到崩点的一路摆出来。

## LLDB：同一套思路，另一件工具

GDB 之外还有一件同类的工具：LLDB。咱们实测用的机器上没有装它，实测记录里敲 lldb，shell 的回答是：

```terminal
$ lldb
bash: line 9: lldb: command not found
```

所以本篇的会话全是 GDB 跑的。LLDB 的部分咱们讲两样：它是什么，命令怎么对应。装了它的时候，怎么把本篇的东西平移过去。

咱们去看 LLDB 官网首页给它的定位，原句是：

> LLDB is a next generation, high-performance debugger.

翻成中文：LLDB 是一个新一代的高性能调试器。LLDB 出自 LLVM 这个工程。导论里咱们跟 `g++` 对比过 `clang++`（[从换一台电脑到交给用的人][intro-one]），第 1 章 [CMakePresets.json][presets] 那篇里也提过 clangd，两个都是这个工程里的工具，LLDB 是它管调试的那一件。它的官网和文档都住在 lldb.llvm.org，域名里的 llvm 正是工程的名字，参考资料里有入口。

命令怎么对应，咱们去 LLDB 的文档里找，那里有一页专门列，叫 GDB to LLDB command map，那页开头的一句是：

> Below is a table of GDB commands with their LLDB counterparts.

翻成中文：下面是一张 GDB 命令和它们 LLDB 对应命令的表。咱们把本篇会话里用过的命令，从那页上取三组：

| GDB 里咱们敲的 | LLDB 里的对应 | 干什么 |
| --- | --- | --- |
| `break` | `breakpoint set` | 设断点 |
| `run` | `process launch` | 把程序跑起来 |
| `bt` | `thread backtrace` | 打印调用栈 |

run 在 LLDB 里也有缩写 `r`，两边通用。`print`、`frame` 这几个命令，LLDB 里同名或者写法相近，对照表里也列了。别的命令您照着那页查，本篇只列上面三组。

::: tip 命令对照出自官方文档
本篇的 LLDB 命令写法，出处是 LLDB 文档里 `GDB to LLDB command map` 那一页。实测机器上没有装 LLDB，这些命令没有在本篇的实测会话里跑过。您机器上装了 LLDB 的话，照着对照表把本篇的命令翻成 LLDB 的写法，两个小程序的会话可以重走一遍。
:::

本篇练下来的动作，在两个调试器里是同一套：咱们设断点让程序停，停下来看变量，崩了翻栈。GDB 和 LLDB 换的只是命令名。实测机器上装的是 GDB 18.1，本篇用它。您自己的机器上，`gdb --version` 和 `lldb --version` 各敲一下，装了哪个，从哪个进门。

## 再往深处走，去处在哪

本篇的几条命令，咱们对付单线程程序的大半毛病够用了。程序跑得对、只是慢，那是剖析管的事。有一类工具专门量时间花在哪些函数上，它叫 profiler，用它查慢叫剖析。剖析的入门在本章后面，深入在卷六《性能优化》，入口是[性能思维与正确性前置][vol6-mindset]。多线程、反向调试、离线 core dump 这些深水区，也按规划排在这一章的后面，篇目从[章首页][ch03-index]看。

两个毛病都定位了，命令您今天就能拿去用：程序不对，进 GDB，让它停下来，看一眼。

练手不挑程序。您拿导论的 greet，或者第 1 章骨架工程（[Modern CMake 项目结构][structure]）里链接 greet 的可执行文件 greet_app，用 `-g -O0` 编一遍，断点设在 main，run 起来停一眼，再 bt 翻一下栈，进门那几步就走了一遍。

## 配套示例

本篇的配套示例在 `code/examples/vol7/debugging/` 下，本篇用其中两个目录。vowel-count/ 里是 vowels.cpp，crash-lab/ 里是 crash.cpp，就是正文里逐字贴过的两份，构建说明在 `code/examples/vol7/debugging/README.md`。同目录的 advanced/ 留给下一篇高级调试，本篇不碰。两个程序都不走 CMake，编译命令本篇贴过，您进到各自目录里照敲，编出 vowels 和 crash，再照着会话重走一遍。

您自己跑会话，输出和本篇贴的会有几处不同。Starting program 后面的路径，实测的两回是 /tmp/dbg2.XtBNOB 和 /tmp/dbg.Rqq7Ef，那是当时的工作目录，您那里是您自己的。进程号 636088、635733、635759，还有断点的地址 0x21f1 和栈帧里的地址，每次运行都可能不一样。debuginfod 那几行跟着您机器上 GDB 的配置走，有的机器不问，直接就到断点。问了的话答 n，不影响要看的任何东西。其余的行，断点报告、finish 的返回值、bt 的三层栈、$ 编号的顺序，源码不变就应该一样。

想再动手，两个方向都值得一试。把 vowels.cpp 第 5 行的比较补上 u，重新编译再跑，程序报的数就变成咱们数出来的 7，逻辑病治好了。或者把断点的条件从 c == 'u' 换成别的字符，把会话重走一遍，看 is_vowel 对那个字符的判决，治病的路子是同一条。crash 那边也能动手，把断点不带条件地设在 first_value，在 GDB 里再跑一遍，看看崩之前那一停是什么样子。

## 参考资料

- [LLDB 官网][lldb-site]，定位原句出自首页。
- [LLDB 文档，GDB to LLDB command map][lldb-map]，那页的开头句和三组命令对应出自这里。
- [GDB 文档][gdb-doc]，本篇会话命令的语义以实测会话为据，这里给手册的总入口，不逐条挂引文。
- [GDB 手册，Startup][gdb-startup]，.gdbinit 是 GDB 启动时读的初始化文件，这句出自这里。

[fetch-cpm]: ../chapter02-dependencies/02-fetchcontent-and-cpm.md
[intro-one]: ../chapter00-engineering-intro/02-from-another-machine-to-delivery.md
[intro-two]: ../chapter00-engineering-intro/02-from-code-to-delivery.md
[presets]: ../chapter01-cmake-fundamentals/04-cmake-presets.md
[ch03-index]: index.md
[structure]: ../chapter01-cmake-fundamentals/05-modern-project-structure.md
[vol6-mindset]: ../../vol6-performance/ch00-performance-mindset/index.md
[gdb-startup]: https://sourceware.org/gdb/current/onlinedocs/gdb.html/Startup.html
[lldb-site]: https://lldb.llvm.org/
[lldb-map]: https://lldb.llvm.org/use/map.html
[gdb-doc]: https://sourceware.org/gdb/documentation/
