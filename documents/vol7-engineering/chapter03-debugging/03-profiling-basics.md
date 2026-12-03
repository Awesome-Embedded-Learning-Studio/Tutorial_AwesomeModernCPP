---
title: "性能分析入门"
description: "程序跑得对、只是慢的时候，断点帮不上忙。用两个只差一行 reserve 的程序走一遍 time、perf stat、perf record、Callgrind 和 gprof，看清每种量法看得见什么、看不见什么，改完再量一次"
chapter: 7
order: 3
tags:
  - host
  - cpp-modern
  - advanced
  - 实战
difficulty: advanced
platform: host
cpp_standard: [20]
reading_time_minutes: 22
prerequisites:
  - "vol7 ch03 01: GDB 与 LLDB"
  - "vol7 ch03 02: 高级调试"
  - "vol7 ch00 04: CMakePresets.json——从 cmake -D 老式到 --preset 可复现"
related:
  - "GDB 与 LLDB"
  - "高级调试"
  - "一个 C++ 项目从写完到交付"
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 性能分析入门

上一篇 [高级调试][advanced] 里，咱们让程序停下来的办法有好几种：core 留下崩掉那一刻的内存，watchpoint 等某个值变化，record 把走过的路记下来，线程栈看谁握着锁，gdbserver 把调试器和程序分到两台电脑上。这些场合的共同动作是让程序停下来，看那一刻的状态。这套动作对付的是程序做得不对。

## 程序跑得对，只是慢

可有些程序每一行都做对了，就是慢。停在哪一行，那一行本身都没毛病，断点打下去，除了多按几回 continue，问不出什么。导论篇二 [一个 C++ 项目从写完到交付][intro-two] 把调试和剖析放在同一环里：程序跑得不对，或者跑得慢。前两篇 [GDB 与 LLDB][gdb] 和 [高级调试][advanced] 管前半句，这一篇咱们接后半句。

慢不能靠眼睛猜。一段代码里真正花时间的地方，和咱们读代码时觉得可疑的地方常常对不上。照着猜改一版，可能白改一次，还把本来对的地方改出毛病。量出来的数才是下一步的依据。拿工具把时间花在哪儿量出来，这件事叫剖析，这一篇做的就是它。剖析和调试最不一样的地方也在这儿：调试让你看状态，剖析让你看时间和事件。

`slow.cpp` 和 `fast.cpp` 在 `code/examples/vol7/profiling/` 下，做的是同一件事：两个程序都调用 `repeat`，跑 200 轮，每轮把一百万个字符拼进一个 `std::string`，最后打出 `total 200000000`。两个文件只差一行，差在哪儿、为什么差，等讲改法的时候咱们并排看。这一篇拿 slow 和 fast 走四种量法，再用 gprof 对一次。编译命令和几种量法的命令都在同目录的 README 里，正文贴的会话就是从那儿跑出来的。

## 计时：慢多少，慢在哪段时间

咱们把两个程序都按 `-O2 -g` 编。`-O2` 让编译器优化，`-g` 把行号和变量名写进可执行文件，后面 Callgrind 把指令归到源文件行，靠的就是它。命令是下面两条：

```terminal
$ g++ -std=c++20 -O2 -g slow.cpp -o slow
$ g++ -std=c++20 -O2 -g fast.cpp -o fast
```

咱们编完用 shell 的 `time` 量一遍。`time` 跑完一条命令，最后打三行：`real`、`user`、`sys`。real 是从进程启动到结束的墙钟时间，user 是命令在用户态花掉的 CPU 时间，sys 是内核替它干活花掉的 CPU 时间。本机没有 `/usr/bin/time`，用的是 shell 自带的关键字，打出来的就是 real/user/sys 三行。

```terminal
$ time ./slow
total 200000000

real	0m0.346s
user	0m0.124s
sys	0m0.199s
```

```terminal
$ time ./fast
total 200000000

real	0m0.114s
user	0m0.107s
sys	0m0.000s
```

咱们把两段并排看，差别很清楚。slow 的 real 是 0.346 秒，user 0.124 秒，sys 0.199 秒。fast 的 real 0.114 秒，user 0.107 秒，sys 0.000 秒。slow 的墙钟里，sys 占了 0.199 秒，比 user 还多。fast 的 sys 是 0.000 秒，时间几乎全在用户态。

咱们看 slow 的用户态时间，只比 fast 多 0.017 秒，多出来的 0.199 秒是内核替它做事的时间。两个程序都做两亿次 push_back，用户代码没多算什么，慢的那一截主要记在 sys 上。

咱们从计时里拿到两样东西：差多少，差在哪一种时间。它给不出函数名，也说不清内核在那 0.199 秒里干什么。下一步换计数器，让计数器把发生过的事件一项项报出来。

## perf stat：计数器把缺页摆成数字

0.199 秒的 sys 花在哪儿，`time` 说不出来，咱们换 perf stat 来答。它跑一条命令，把性能计数器统计收上来，手册里就是这么定义的。计数器由 CPU 和内核维护，事件发生一次就加一，不是定时取样。perf stat 跑完一条命令，把计到的数排成一张表。

咱们把两个程序都跑一遍：

```terminal
$ perf stat ./slow
total 200000000

 Performance counter stats for './slow':

                 0      context-switches:u               #      0.0 cs/sec  cs_per_second
                 0      cpu-migrations:u                 #      0.0 migrations/sec  migrations_per_second
           138,770      page-faults:u                    # 322586.5 faults/sec  page_faults_per_second
            430.18 msec task-clock:u                     #      nan CPUs  CPUs_utilized
           262,794      branch-misses:u                  #      0.0 %  branch_miss_rate         (49.66%)
       608,107,935      branches:u                       #   1413.6 M/sec  branch_frequency     (66.70%)
       669,603,079      cpu-cycles:u                     #      1.6 GHz  cycles_frequency       (66.48%)
     2,992,745,124      instructions:u                   #      4.5 instructions  insn_per_cycle  (66.76%)
        53,788,315      stalled-cycles-frontend:u        #     0.08 frontend_cycles_idle        (67.10%)

       0.454621448 seconds time elapsed

       0.151409000 seconds user
       0.276322000 seconds sys
```

```terminal
$ perf stat ./fast
total 200000000

 Performance counter stats for './fast':

                 0      context-switches:u               #      0.0 cs/sec  cs_per_second
                 0      cpu-migrations:u                 #      0.0 migrations/sec  migrations_per_second
               624      page-faults:u                    #   5871.1 faults/sec  page_faults_per_second
            106.28 msec task-clock:u                     #      nan CPUs  CPUs_utilized
            41,620      branch-misses:u                  #      0.0 %  branch_miss_rate         (46.41%)
       601,995,287      branches:u                       #   5664.1 M/sec  branch_frequency     (64.28%)
       492,548,468      cpu-cycles:u                     #      4.6 GHz  cycles_frequency       (66.06%)
     2,972,220,957      instructions:u                   #      6.1 instructions  insn_per_cycle  (69.64%)
        30,075,815      stalled-cycles-frontend:u        #     0.06 frontend_cycles_idle        (69.72%)

       0.113399907 seconds time elapsed

       0.105081000 seconds user
       0.000000000 seconds sys
```

表里列不少，本机打印得也怪：task-clock 那一行的 CPU 利用率写着 `nan CPUs`，branch-misses 的 rate 两张表都写 `0.0 %`，slow 那一行的 miss 数却有六位数。这几列的格式本篇不解释，咱们只看 page-faults、instructions，还有 cpu-cycles 三行。命令和数照原样贴，没改过。

咱们一行一行说：page-faults 是缺页次数，程序访问的内存页当前不在页表里，内核要接手把页补上，补一次记一次。instructions 是执行过的指令条数。cpu-cycles 是 CPU 周期数，同一个核上一秒有多少周期，跟频率走。

slow 缺页 138,770 次，fast 624 次，差了两百多倍。指令数 2,992,745,124 条对 2,972,220,957 条，只差两千零五十万条左右，不到百分之一。cpu-cycles 669,603,079 对 492,548,468，咱们看到 slow 多出约三成六。time elapsed 是 0.454621448 秒对 0.113399907 秒。

指令几乎一样多，缺页差两百多倍，差的主要在 sys。用户态时间几乎一样，咱们看 sys 时间和缺页数对得上，大头在补页。

咱们能从 perf stat 拿到的到此为止。缺页是哪个函数引起的、哪一次 push_back 触发了扩容，它不回答。它给总量，定位要靠下一节的采样。

## perf record：采样找热点函数

两个程序的热点会不会落在同一个函数上，如果是，墙钟的三倍差又从哪来。要回答这个，得让样本落到函数上。perf record 跑一条命令，把 profile 记进 perf.data，记的办法是采样：隔一段时间中断一次，记下当时程序停在哪个函数，跑完按函数把样本归拢。样本多的函数，就是咱们要找的热点。

咱们采完用 perf report 看。perf 默认采的事件叫 `cpu/cycles/Pu`：`cycles` 是 CPU 周期，`P` 是精确采样，末尾的 `u` 只统计用户态，perf stat 表里 `page-faults:u`、`cpu-cycles:u` 的 `:u` 是同一个限定。报告里的 `[.]` 标用户态符号，`[k]` 标内核符号。`--stdio` 让报告打在终端上，`-i` 指定输入文件，`--no-children` 不把子函数的开销并进调用者，`--sort symbol` 按符号排，`--percent-limit 1` 只留占比不低于百分之一的行。slow 的会话：

```terminal
$ perf record -o slow.data ./slow
total 200000000
[ perf record: Woken up 1 times to write data ]
[ perf record: Captured and wrote 0.059 MB slow.data (1489 samples) ]

$ perf report --stdio -i slow.data --no-children --sort symbol --percent-limit 1
# To display the perf.data header info, please use --header/--header-only options.
#
#
# Total Lost Samples: 0
#
# Samples: 1K of event 'cpu/cycles/Pu'
# Event count (approx.): 688081140
#
# Overhead  Symbol                                      IPC   [IPC Coverage]
# ........  ..........................................  ....................
#
    82.04%  [.] repeat[abi:cxx11](char, unsigned long)  -      -
     5.45%  [k] 0xffffffffa8001320                      -      -
     2.91%  [.] 0x000000000018f62b                      -      -
     1.20%  [.] 0x000000000018f654                      -      -


#
# (Tip: To compare hot regions in two workloads use perf record -b -o file ... ; perf diff --stream file1 file2)
#
```

咱们让 fast 同样跑一遍：

```terminal
$ perf record -o fast.data ./fast
total 200000000
[ perf record: Woken up 1 times to write data ]
[ perf record: Captured and wrote 0.025 MB fast.data (598 samples) ]

$ perf report --stdio -i fast.data --no-children --sort symbol --percent-limit 1
# To display the perf.data header info, please use --header/--header-only options.
#
#
# Total Lost Samples: 0
#
# Samples: 598  of event 'cpu/cycles/Pu'
# Event count (approx.): 564715544
#
# Overhead  Symbol                                      IPC   [IPC Coverage]
# ........  ..........................................  ....................
#
    99.10%  [.] repeat[abi:cxx11](char, unsigned long)  -      -


#
# (Tip: To compare hot regions in two workloads use perf record -b -o file ... ; perf diff --stream file1 file2)
#
```

1489 个样本里，82.04% 落在 repeat。报告里写作 `repeat[abi:cxx11]`，方括号里是 GCC 给 C++11 ABI 函数名加的后缀，读的时候当 `repeat` 看。fast 的 598 个样本里，99.10% 也落在 repeat 上，两段报告的第一热点都是 `repeat`。报告头把 slow 的样本数写成 `Samples: 1K`，是取整的说法。slow 的报告里还有 5.45% 落在 `[k]` 地址上，另外两行没有符号，这几行本篇不解释，咱们只看 repeat 那一行。fast 的报告只剩 repeat 一行，别的都低于百分之一。

咱们在这里停一下：两次的第一热点是同一个函数，可 fast 的墙钟只有 slow 的三分之一。采样没有撒谎，perf 报的事件是 `cpu/cycles/Pu`，用户态时间几乎一样，样本也绝大多数落在 repeat 上。slow 多出来的那截在缺页和扩容的系统调用里。

咱们让采样回答哪段代码在烧 CPU，它回答不了哪段代码在等内核。缺页的数还在 perf stat 的输出里。

## Callgrind：把指令数一条条数出来

咱们来认一下 Callgrind，它是 Valgrind 的一个工具。手册里有两句话。第一句：

> Callgrind is a profiling tool that records the call history among functions in a program's run as a call-graph.

第二句说默认收哪些数据，咱们接着看：

> By default, the collected data consists of the number of instructions executed, their relationship to source lines, the caller/callee relationship between functions, and the numbers of such calls.

咱们把它翻过来：Callgrind 把一次运行里函数之间的调用关系记成调用图，默认收的数据是指令执行条数、指令和源码行的对应、调用者和被调用者的关系，以及调用的次数。

Callgrind 报告里的 `Ir` 是 Instruction Reads，数的是执行过的指令条数。咱们跑 slow：

```terminal
$ valgrind --tool=callgrind --callgrind-out-file=slow.callgrind ./slow
total 200000000
==777043==
==777043== Events    : Ir
==777043== Collected : 3394530754
==777043==
==777043== I   refs:      3,394,530,754

$ callgrind_annotate --auto=yes --threshold=95 slow.callgrind | head -30
--------------------------------------------------------------------------------
Profile data file 'slow.callgrind' (creator: callgrind-3.25.1)
--------------------------------------------------------------------------------
I1 cache:
D1 cache:
LL cache:
Timerange: Basic block 0 - 990966252
Trigger: Program termination
Profiled target:  ./slow (PID 777043, part 1)
Events recorded:  Ir
Events shown:     Ir
Event sort order: Ir
Thresholds:       95
Include dirs:
User annotated:
Auto-annotation:  on

--------------------------------------------------------------------------------
Ir
--------------------------------------------------------------------------------
3,394,530,754 (100.0%)  PROGRAM TOTALS

--------------------------------------------------------------------------------
Ir                      file:function
--------------------------------------------------------------------------------
1,800,027,600 (53.03%)  /usr/include/c++/16/bits/basic_string.h:repeat[abi:cxx11](char, unsigned long)
  800,017,204 (23.57%)  /usr/include/c++/16/bits/char_traits.h:repeat[abi:cxx11](char, unsigned long)
  400,003,800 (11.78%)  slow.cpp:repeat[abi:cxx11](char, unsigned long) [/tmp/prof/slow]
  390,468,212 (11.50%)  ???:0x0000000000176380 [/usr/lib/libc.so.6]
```

表里 repeat 被拆成三行，分别记在 `basic_string.h`、`char_traits.h` 和 `slow.cpp` 上，53.03%、23.57%、11.78%，libc 还占 11.50%。同一个函数拆到几个文件，是因为 `push_back` 和字符操作在头文件里展开，指令按它落在哪个源文件归行。要算 repeat 的总开销，咱们得把这几行合起来看。

咱们再看 fast 那边：

```terminal
$ valgrind --tool=callgrind --callgrind-out-file=fast.callgrind ./fast
total 200000000
==777411==
==777411== Events    : Ir
==777411== Collected : 3002864550
==777411==
==777411== I   refs:      3,002,864,550

$ callgrind_annotate --auto=yes --threshold=95 fast.callgrind | head -30
--------------------------------------------------------------------------------
Profile data file 'fast.callgrind' (creator: callgrind-3.25.1)
--------------------------------------------------------------------------------
I1 cache:
D1 cache:
LL cache:
Timerange: Basic block 0 - 600523350
Trigger: Program termination
Profiled target:  ./fast (PID 777411, part 1)
Events recorded:  Ir
Events shown:     Ir
Event sort order: Ir
Thresholds:       95
Include dirs:
User annotated:
Auto-annotation:  on

--------------------------------------------------------------------------------
Ir
--------------------------------------------------------------------------------
3,002,864,550 (100.0%)  PROGRAM TOTALS

--------------------------------------------------------------------------------
Ir                      file:function
--------------------------------------------------------------------------------
1,800,001,600 (59.94%)  /usr/include/c++/16/bits/basic_string.h:repeat[abi:cxx11](char, unsigned long)
  800,000,400 (26.64%)  /usr/include/c++/16/bits/char_traits.h:repeat[abi:cxx11](char, unsigned long)
  400,003,200 (13.32%)  fast.cpp:repeat[abi:cxx11](char, unsigned long) [/tmp/prof/fast]

--------------------------------------------------------------------------------
```

slow 是 3,394,530,754 条 Ir，fast 是 3,002,864,550 条，两边一对，咱们看到 slow 比 fast 多约 13%。可 fast 的墙钟只有 slow 的三分之一。

咱们拿指令计数比较两版代码算得少了多少，正合适，因为它是确定性的：同一份二进制、同一组输入，Ir 每次都一样，跟机器忙不忙无关。局限也一样明显：Valgrind 在用户态模拟执行，缺页和系统调用进内核以后的那部分，它看不见。它跑得还慢，本篇不给倍数，机器上跑一遍就能感觉到。它数得清指令，数不出内核替程序搬了多少页。

## gprof：用 -pg 再采一次

gprof 的平表（flat profile）带两列：每个函数被调用了多少次，每次摊到多少时间。它是 binutils 里的另一个剖析工具，要程序在编译时带 `-pg`，运行时把调用次数记下来，退出时把数据写进 gmon.out。手册说剖析让你知道程序的时间花在哪儿、哪个函数调用了哪个函数。平表把调用次数和每次摊到的时间并排摆出来，读起来和前几种量法不一样。

三条命令，咱们照着跑：

```terminal
$ g++ -std=c++20 -O2 -g -pg slow.cpp -o slow-pg
$ ./slow-pg
total 200000000
$ gprof ./slow-pg gmon.out | head -40
Flat profile:

Each sample counts as 0.01 seconds.
  %   cumulative   self              self     total
 time   seconds   seconds    calls  us/call  us/call  name
100.00      0.12     0.12      200   600.00   600.00  repeat[abi:cxx11](char, unsigned long)

 %         the percentage of the total running time of the
time       program used by this function.

cumulative a running sum of the number of seconds accounted
 seconds   for by this function and those listed above it.

 self      the number of seconds accounted for by this
seconds    function alone.  This is the major sort for this
           listing.

calls      the number of times this function was invoked, if
           this function is profiled, else blank.

 self      the average number of milliseconds spent in this
ms/call    function per call, if this function is profiled,
	   else blank.

 total     the average number of milliseconds spent in this
ms/call    function and its descendents per call, if this
	   function is profiled, else blank.

name       the name of the function.  This is the minor sort
           for this listing. The index shows the location of
	   the function in the gprof listing. If the index is
	   in parenthesis it shows where it would appear in
	   the gprof listing if it were to be printed.
```

gprof 在这后面印的版权说明与读数无关，咱们截到平表末尾。

平表里 repeat 占 100.00%，self 0.12 秒，200 calls，600.00 us/call。200 次调用对得上：main 跑 200 轮，每轮调一次 repeat。0.12 秒除以 200 是 600 微秒。表头按实际单位印 `us/call`（微秒/次），表下那段 gprof 自带的说明还写着 `ms/call`，以表头为准。采样间隔 gprof 自己印在表头，咱们照着读：`Each sample counts as 0.01 seconds.`，一个样本算 0.01 秒，表里的秒数是样本数乘出来的。

gprof 的样本落在程序自己的代码上，time 里 sys 的 0.199 秒它记不到，咱们别拿它去解释 sys。它的 0.12 秒和 time 的 real 0.346 秒别直接相减：带 `-pg` 的这一版构建多了插桩，和计时的二进制不是同一份，两个数各说各的。

咱们用 gprof，图的是调用次数和每次摊到的时间一起给，200 calls 和 600.00 us/call 在 time 和 perf stat 里都没有。

咱们用过的三件热点工具，perf record、Callgrind、gprof，都指向 repeat。

## 改完再量：reserve 一行

函数头上的 `[[gnu::noinline]]` 让 GCC 别把它内联，报告里才留得住 `repeat` 这个符号。咱们把两个程序的 repeat 整段贴出来。slow 的：

```cpp
[[gnu::noinline]] std::string repeat(char c, std::size_t n) {
    std::string out;
    for (std::size_t i = 0; i < n; ++i) {
        out.push_back(c);
    }
    return out;
}
```

咱们再看 fast 的：

```cpp
[[gnu::noinline]] std::string repeat(char c, std::size_t n) {
    std::string out;
    out.reserve(n);
    for (std::size_t i = 0; i < n; ++i) {
        out.push_back(c);
    }
    return out;
}
```

咱们把两段对一下，差别只有一行：`out.reserve(n)`。reserve 做的事是一下把容量要到 n，之后 push_back 往这块已经够大的内存里写，容量一直够用，不再扩容。

咱们回到不 reserve 的那一版看。字符串从空开始，push_back 每遇到容量不够就换一块更大的内存：申请新的，把旧内容搬过去，释放旧的。长度到一百万字符，换的次数不少，每回都要搬一遍。200 轮下来，申请和搬家的次数乘上去，内核要补的页也就上来了。

换到 fast 这一版，缺页从 138,770 降到 624，sys 从 0.199 秒降到 0.000 秒，real 从 0.346 秒降到 0.114 秒。用户态时间几乎没动，咱们看到的是 0.124 秒对 0.107 秒。Callgrind 数出来的 Ir 也只比 slow 少一成多。reserve 改的是内存的用法，算法一行没动。

咱们改完再量，这一步和量本身一样要紧。不量就不知道这行改对了没有，也不知道省下来的是哪一段时间。只看 real 从 0.346 变成 0.114，容易以为算法变快了。sys 和 page-faults 一起降下来，省下的是内核补页这一段。

量完改，改完再量，这三步循环下去。这一篇咱们只走了其中一圈，改法也只有 reserve 一行。真实项目里，一圈走完常常发现热点换了一个，下一圈从新的数开始。

## 几种量法各看见什么

咱们拿四把尺子量同一对程序，各量各的。time 给总量，还把用户态和内核态分开，一眼看出时间丢在哪一边。perf stat 给计数器，数出来的都是整数，适合把缺页、指令、周期三项数确定下来。perf record 采样，按函数归样本，回答哪段代码在烧 CPU。Callgrind 数指令，确定、可重复，适合比较两版代码算得少了多少。

回过头看，咱们把四种量法的数摆在一起，没有哪一个是全能的。perf stat 看见缺页，函数名不在它的表里。perf record 能给出函数，内核样本只有 5.45%，而且没有符号，sys 的大头没法归到函数。Callgrind 数得清指令，缺页它看不见。time 什么都看见一点，什么都不细。它们的数要互相印证：time 的 sys 对 perf stat 的 page-faults，perf record 的热点对 Callgrind 的 Ir，对得上，slow 慢在哪一段才说得清。

再往下的火焰图和具体优化，咱们去卷六《性能优化》看，入口是[性能思维与正确性前置][vol6-mindset]。

## 关于输出可复现

咱们看 `real`、`user`、`sys` 这三行，每次跑都会浮动，采样数、占比也会浮动，贴的是某一次实测，量的方法不变。perf stat 那一回是另一次运行，它自己也要花时间，所以同一份 slow，在 `time` 和 `perf stat` 两份输出里的墙钟对不齐，0.346 秒和 0.454621448 秒都是真的，只是两回运行。

咱们把工具版本列一下：GCC 16.2.1、perf 7.3.1-1、Valgrind 3.25.1、gprof 2.47 (GNU Binutils 2.47)、WSL2 内核 6.18.33.2。计时用的是 shell 的 `time` 关键字（原因见前文），贴的就是 shell 的 `real`、`user`、`sys` 三行。

咱们看 Callgrind 的输出，里面的进程号、`/tmp/prof` 路径，还有 perf 报告里的内核地址，换一台电脑就会变。`nan CPUs` 和 `0.0 %` 这样的打印格式也跟着版本和机器走，不影响 page-faults、instructions，还有 cpu-cycles 三行。

## 配套示例

咱们把配套程序放在 `code/examples/vol7/profiling/` 下，`slow.cpp`、`fast.cpp` 和 `README.md`。README 里有编译命令和几种量法的命令，正文贴的会话都来自它们，都是实测。两个程序只差 `repeat` 里的一行，可以拿 diff 对着看，也可以把那一行注释掉再编一遍，自己量一次。

## 参考资料

- [perf-stat 手册][perf-stat]，perf stat 的定位原句出自这里。
- [perf-record 手册][perf-record]，perf record 的定义原句出自这里。
- [gprof 手册，Introduction][gprof]，gprof 的定位原句出自这里。
- [Valgrind 手册，Callgrind][callgrind]，Callgrind 的定位和默认收集的数据出自这里。

[advanced]: 02-advanced-debugging.md
[gdb]: 01-gdb-and-lldb.md
[intro-two]: ../chapter00-engineering-intro/02-from-code-to-delivery.md
[vol6-mindset]: ../../vol6-performance/ch00-performance-mindset/index.md
[perf-stat]: https://man7.org/linux/man-pages/man1/perf-stat.1.html
[perf-record]: https://man7.org/linux/man-pages/man1/perf-record.1.html
[gprof]: https://sourceware.org/binutils/docs/gprof/Introduction.html
[callgrind]: https://valgrind.org/docs/manual/cl-manual.html
