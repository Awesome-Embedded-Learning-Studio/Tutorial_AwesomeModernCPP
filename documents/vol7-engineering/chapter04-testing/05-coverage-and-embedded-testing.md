---
title: "覆盖率与嵌入式测试"
description: "测试全过不代表测全了：--coverage 编译、gcov 逐行报告，行覆盖从 45.45% 补到 100%，再看行覆盖的局限，然后把同一份库交叉编译到 ARM，在 qemu-user 里跑出覆盖率"
chapter: 7
order: 5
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
  - "vol7 ch04 02: Catch2 入门"
  - "vol7 ch04 04: Mock 与测试隔离"
  - "vol7 ch04 03: 高级技巧"
  - "vol7 ch00 04: CMakePresets.json——从 cmake -D 老式到 --preset 可复现"
related:
  - "高级技巧"
  - "Catch2 入门"
  - "测试框架选型"
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 覆盖率与嵌入式测试

上一篇[《Mock 与测试隔离》][prev]收尾时咱们说过，写测试的路子立住了：框架怎么挑，用例怎么写，进阶写法怎么铺，依赖怎么隔开。跑一遍 ctest，汇总行写着 `100% tests passed`，百分比打满，看着让人踏实。

全过和测全是两层事。`100% tests passed` 说的是注册进 CTest 的测试全过了，管的是“写下的测试”。代码的行为是不是都被查过，这一行汇总不回答。咱们这一篇的实验里就有现成的例子：头一批测试全过，被测库里有一个分支和一整个函数从头到尾没被执行过，测试结果对这件事一个字不提。

## 测试全过，测全了吗

这一篇的载体是一个 `clamp`/`sum_range` 小库，两个函数各几行，示例放在 `code/examples/vol7/testing/coverage/` 下。`clamp` 把值夹进区间，出了下界返回下界，出了上界返回上界，在区间里就原样返回。`sum_range` 把一段整数连加起来。头文件和实现咱们整份贴出来，一共就这么多东西：

```cpp
#pragma once

int clamp(int value, int low, int high);
int sum_range(int low, int high);
```

```cpp
#include "calc.h"

int clamp(int value, int low, int high) {
    if (value < low) {
        return low;
    }
    if (value > high) {
        return high;
    }
    return value;
}

int sum_range(int low, int high) {
    int total = 0;
    for (int i = low; i < high; ++i) {
        total += i;
    }
    return total;
}
```

咱们头一批只写了一个用例，查 `clamp` 的区间内取值和下界，文件叫 `test_calc.cpp`：

```cpp
#include <catch2/catch_test_macros.hpp>

#include "calc.h"

TEST_CASE("clamp keeps value inside bounds", "[clamp]") {
    REQUIRE(clamp(5, 0, 10) == 5);
    REQUIRE(clamp(-3, 0, 10) == 0);
}
```

两条断言都成立，测试全过。可咱们对着 `calc.cpp` 念一遍就看出问题了：`return high` 那一行没执行过，整个 `sum_range` 也没被调过，测试结果对这两件事一个字不提。

这个盲区，前几篇的工具帮不上忙，咱们挨个看。《Catch2 入门》里的 `-s` 能让通过的断言也打印出来，可它打印的是断言这一层，断言没碰到的代码，一行也进不了输出。《高级技巧》的生成器能让一组断言对多组输入跑，输入表再长，没写进用例的代码照样一行不执行。要看没测到的部分，观察位置得挪一挪，咱们从测试这边挪到代码那边。要让它现形，就得让编译器和运行器把“哪些行跑过”记下来，这一篇办的就是这件事。

## 开覆盖率：--coverage 与 gcov

把“哪些行跑过”记下来，编译器有现成的接口。咱们配置示例工程的时候，给编译选项加一个 `--coverage`，构建类型给 Debug（档位的差别[《CMakePresets.json》][presets]里对过），三条命令取自示例的 README：

```text
cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug -DCMAKE_CXX_FLAGS=--coverage
cmake --build build -j
ctest --test-dir build
```

`--coverage` 打开以后，编译器在编译时给每个源文件顺带产出一份 `.gcno` 结构文件，里面记着这个文件的行结构。程序每次运行结束，再写一份 `.gcda` 计数文件，把各行的执行次数记进去。gcov 跟 GCC 是一套，装了编译器就有它，咱们请它把两份文件对起来，出逐行的报告。

有一个脾气咱们提前交代：`.gcda` 是累加的，跑几遍攒几遍，到下一节它还会出来对数。

测试跑完，计数文件落在构建树里。构建树中的 `CMakeFiles/calc.dir` 是 `calc` 库放目标文件的目录，`.gcda` 就落在这里，名字取源文件名加后缀，咱们把它找出来：

```terminal
$ find build -name 'calc.cpp.gcda'
build/CMakeFiles/calc.dir/calc.cpp.gcda
```

咱们把它喂给 gcov，`-o` 告诉它目标文件所在的目录：

```terminal
$ gcov -o build/CMakeFiles/calc.dir build/CMakeFiles/calc.dir/calc.cpp.gcda
File '/tmp/covdemo/calc.cpp'
Lines executed:45.45% of 11
Creating 'calc.cpp.gcov'
```

汇总行写 `Lines executed:45.45% of 11`：`calc.cpp` 一共 11 行可执行行，跑到的占 5 行。分母 11 咱们也数一数，两个函数里能执行的行加起来正是 11 行，花括号、空行都不算，百分比的分母是可执行行，给源码加一行注释，分母不动。45.45% 这个数把“测全了吗”从感觉变成了数字，数字怎么算出来的，咱们打开生成的 `calc.cpp.gcov`，一行一行看：

```text
        -:    0:Source:/tmp/covdemo/calc.cpp
        -:    0:Graph:build/CMakeFiles/calc.dir/calc.cpp.gcno
        -:    0:Data:build/CMakeFiles/calc.dir/calc.cpp.gcda
        -:    0:Runs:2
        -:    1:#include "calc.h"
        -:    2:
        2:    3:int clamp(int value, int low, int high) {
        2:    4:    if (value < low) {
        1:    5:        return low;
        -:    6:    }
        1:    7:    if (value > high) {
    #####:    8:        return high;
        -:    9:    }
        1:   10:    return value;
        -:   11:}
        -:   12:
    #####:   13:int sum_range(int low, int high) {
    #####:   14:    int total = 0;
    #####:   15:    for (int i = low; i < high; ++i) {
    #####:   16:        total += i;
        -:   17:    }
    #####:   18:    return total;
        -:   19:}
```

读法咱们挨段说。每一行分三段，左边的执行次数，中间的行号，右边是源码。

咱们接着认开头。`-` 开头的行不是可执行行，include、空行、只有花括号的行都在这类里。数字开头的行是可执行行，数字就是这一行跑过的次数：`clamp` 的入口跑了 2 次，`return low` 跑了 1 次。`#####` 也是可执行行，只是从来没被执行过。

判断行的次数咱们也对一对。第 4 行的下界判断记 2 次，中了 1 次，是 -3 走的。另 1 次是区间里的 5，它没进分支，落到第 10 行的 `return value`，也是 1 次。第 7 行的上界判断只记 1 次，走到这里的只有 5，一回都没中过，`#####` 就落在第 8 行。次数之间的差，把每个值走的路摆得清清楚楚。

`#####` 落在两处，咱们一处一处看。第 8 行的 `return high`，上界分支：头一批传给 `clamp` 的值是 5 和 -3，一个在区间里，一个出了下界，上界碰都没碰到。第 13 到 18 行是整个 `sum_range`，里面可执行的几行全是 `#####`，这个函数压根没被调过。哪里没测到，报告直接指到行。

开头还有一行 `Runs:2`，记着计数文件攒了几次运行。头一批只有一个用例，ctest 里也是一条，[《测试框架选型》][ch04-01]讲过的发现机制在这里起作用：构建时 `catch_discover_tests` 跑一遍可执行文件问用例清单，ctest 再跑一遍，一共两趟，`Runs:2` 正好对上。这个累加咱们记着。

另有 gcovr、lcov 等汇总工具，本篇不展开，咱们用的就是 gcov 本身。

## 补两条测试，再看数字

数字指到了行，补测试就照着行补。`return high` 缺上界的用例，`sum_range` 缺一整条用例，咱们补在 `test_calc_extra.cpp` 里，整份贴出来：

```cpp
#include <catch2/catch_test_macros.hpp>

#include "calc.h"

TEST_CASE("clamp catches values above the bound", "[clamp]") {
    REQUIRE(clamp(15, 0, 10) == 10);
}

TEST_CASE("sum range adds consecutive numbers", "[sum]") {
    REQUIRE(sum_range(1, 5) == 10);
}
```

第二批的文件要接进构建。示例的 `add_executable` 把两份测试文件都编进 `test_calc` 这个可执行文件，咱们照它重编、重跑，gcov 再来一遍：

```terminal
$ gcov -o build/CMakeFiles/calc.dir build/CMakeFiles/calc.dir/calc.cpp.gcda
File '/tmp/covdemo/calc.cpp'
Lines executed:100.00% of 11
Creating 'calc.cpp.gcov'
```

45.45% 变成了 100.00%，ctest 里现在是三条测试，全部通过。报告里 `#####` 一处都不剩，咱们把整份贴出来对着看：

```text
        -:    0:Source:/tmp/covdemo/calc.cpp
        -:    0:Graph:build/CMakeFiles/calc.dir/calc.cpp.gcno
        -:    0:Data:build/CMakeFiles/calc.dir/calc.cpp.gcda
        -:    0:Runs:6
        -:    1:#include "calc.h"
        -:    2:
        5:    3:int clamp(int value, int low, int high) {
        5:    4:    if (value < low) {
        2:    5:        return low;
        -:    6:    }
        3:    7:    if (value > high) {
        1:    8:        return high;
        -:    9:    }
        2:   10:    return value;
        -:   11:}
        -:   12:
        1:   13:int sum_range(int low, int high) {
        1:   14:    int total = 0;
        5:   15:    for (int i = low; i < high; ++i) {
        4:   16:        total += i;
        -:   17:    }
        1:   18:    return total;
        -:   19:}
```

咱们挑三个显眼的数看。`return high` 从 `#####` 变成 1 次，补进去的上界用例干的活就在这里。`sum_range` 从头到尾走了一遍，for 的循环体执行 4 次，`sum_range(1, 5)` 从 1 加到 4 正好四趟。`return low` 记着 2 次，新用例没碰下界，头一批的 `clamp(-3, 0, 10)` 在这一批又跑了一遍，计数从 1 涨到 2。

剩下的数咱们也过一遍。入口第 3 行记 5 次：头一批 5 和 -3 各来一遍，这一批 5 和 -3 又各来一遍，再添 15 一遍，2 加 3 正好 5。第 15 行是 for 那一行，记 5 次，循环体只记 4 次，多出来的 1 次是 i 涨到 5、条件不成立的那一趟，判断做了，循环体没进。

判断行的数咱们也看看涨了多少。第 4 行记 5 次，中了 2 次，-3 两批各中一回。第 7 行记 3 次，中了 1 次，是 15 走的。第 10 行记 2 次，区间里的 5 两批各走了一回。哪一行中过几回，表上记得清清楚楚。

`Runs` 从 2 涨到 6，咱们拿数对一对：现在一共三个用例，ctest 里三条，构建时问用例清单的一趟加三条测试各跑一趟，1 加 3 正好多出 4 次，头一批的 2 次还在计数里。所以看报告的时候咱们心里要有数，表里的次数是攒出来的，从头一直攒到眼前。想分批量，跑之前把旧的 `.gcda` 删掉就行。

到这一步，缺哪补哪，补完再量，跟第 3 章《性能分析入门》做的是同一个循环：量一遍，补一遍，再量一遍。覆盖率的价值也在这里，它把“该补哪条测试”指到具体的行，咱们不用凭感觉猜哪里漏了。

## 行覆盖是下界

100.00% 看着圆满，咱们给它泼一瓢冷水。往测试里再加两条断言，`clamp(-1, 0, 10)` 和 `clamp(11, 0, 10)`：一个比下界小 1，一个比上界大 1，跟已有的 -3 和 15 各在同一侧。两条新断言碰到的行，是已经跑过的那几行，按行覆盖的算法，加完之后那个百分点不会动。

咱们挑的 -1 和 11 并不是随手拿的。边界附近正是 `clamp` 最容易写错的地方，条件写成 `<` 还是 `<=`，边界上见分晓。行覆盖量的是行执行过没有，量不出算得对不对，两版行为不同的代码，行覆盖可以都是 100.00%。边界外再怎么换组合，这一栏数字都纹丝不动。

数字的口径咱们也要挑明。行覆盖按行算，还有按分支统计的口径，一个判断的两个走向各算一支，同一份代码在这个口径下的数字跟行覆盖不是一回事，本篇不展开它的定义。

所以行覆盖是个下界：到 100% 只说明每一行都执行过，不说明每条行为都查过。它当筛子用很称手，替咱们筛出没碰过的行。别拿它当及格证，100% 挡不住边界之外的漏。

筛出来的行，还得靠断言去查行为。拿 -1 和 11 说，咱们各写成一条断言，期望值分别给 0 和 10，行覆盖一个数不动，边界的行为查得更紧。覆盖率和断言是配合关系，一个指位置，一个查对错，缺了哪一个都查不严。

## 交叉覆盖：同一份库，另一个架构

宿主上的 100.00% 证明的是宿主上的事。咱们把场景换一下：这个库要跑在一块 ARM 的 Linux 板子上，编译它的是交叉工具链，运行它的是另一颗处理器，宿主的覆盖率报告管不到那么远。想知道板上执行了哪些行，就得让板上跑的程序自己留下计数。

办法还是覆盖率这一套，换个地方用：交叉工具链带着 `--coverage` 编译，程序在 qemu-user 里运行，报告拿目标工具链自带的 gcov 读。qemu-user 是 qemu 的用户态模拟器，把 ARM 指令翻到宿主的 CPU 上跑，计数照记。工具链文件怎么写，第 1 章那篇《交叉编译和 CMake 简单指南》讲过雏形，更细的工具链文件篇目还没写出来，这里不展开，咱们把覆盖率的链路走通。

交叉编译用的入口 `main.cpp` 放在示例的 `arm/` 子目录里，咱们看它调了什么：

```cpp
#include <cstdio>

#include "calc.h"

int main() {
    std::printf("clamp %d %d\n", clamp(-3, 0, 10), clamp(15, 0, 10));
    std::printf("sum %d\n", sum_range(1, 5));
    return 0;
}
```

编译咱们换 ARM 的 g++，`--coverage` 原样带上，两个源文件编成一个 `calc_arm`，命令照实贴：

```terminal
$ arm-none-linux-gnueabihf-g++ -std=c++20 --coverage -I.. ../calc.cpp main.cpp -o calc_arm
```

命令里两处路径咱们说一下。`main.cpp` 在 `arm/` 里，`calc.cpp` 在上一级，所以写成 `../calc.cpp`。`-I..` 让编译器到上一级目录找 `calc.h`。`--coverage` 的写法跟宿主那次一模一样，交叉工具链一样认。编译过了。

这一段用的工具，咱们把版本报一下：交叉编译器和目标 gcov 是一套，都出自 Arm GNU Toolchain 15.2.Rel1。qemu 用的是 qemu-arm-static，版本 11.1.2。版本号跟机器走，您那边装的号多半不同，链路是同一条，逐项的版本号收在下面的折叠块里：

::: details 交叉部分的工具版本

```text
交叉编译器: arm-none-linux-gnueabihf-g++ (Arm GNU Toolchain 15.2.Rel1 (Build arm-15.86)) 15.2.1 20251203
目标 gcov: gcov (Arm GNU Toolchain 15.2.Rel1 (Build arm-15.86)) 15.2.1 20251203
qemu: qemu-arm version 11.1.2

```

:::

`calc_arm` 是 ARM 的程序，宿主的 Linux 直接跑不了它，咱们请 qemu-arm-static 来执行：

```terminal
$ qemu-arm-static ./calc_arm
qemu-arm-static: Could not open '/lib/ld-linux-armhf.so.3': No such file or directory
```

报错说的是动态链接器。ARM 的程序要找 `/lib/ld-linux-armhf.so.3`，qemu 到宿主的根目录下去找，那里自然没有。咱们拿 `-L` 给它指一个目录，让它到工具链的 sysroot 里找动态链接器和库：

```terminal
$ qemu-arm-static -L /opt/arm-gnu-toolchain/arm-none-linux-gnueabihf/libc ./calc_arm
clamp 0 10
sum 10
```

咱们读这两行输出：`clamp(-3, 0, 10)` 给 0，`clamp(15, 0, 10)` 给 10，`sum_range(1, 5)` 给 10，跟宿主上跑的结果一致。同样的命令咱们一共跑了两次，一回试跑工具链，一回正式做记录，后面报告里的计数是两回攒出来的。

程序退出，咱们在运行目录里看到两份计数文件：`calc_arm-calc.gcda` 和 `calc_arm-main.gcda`，命名是可执行文件的名字连上源文件的名字，两个源文件各攒各的。

读报告换 gcov。宿主的 gcov 读交叉的计数会带版本警告，咱们用工具链自带的 `arm-none-linux-gnueabihf-gcov`，读起来不带警告，报告是这样：

```text
File '../calc.cpp'
Lines executed:90.91% of 11
Creating 'calc.cpp.gcov'
```

```text
        4:    3:int clamp(int value, int low, int high) {
        4:    4:    if (value < low) {
        2:    5:        return low;
        2:    7:    if (value > high) {
        2:    8:        return high;
    #####:   10:    return value;
        2:   13:int sum_range(int low, int high) {
        2:   14:    int total = 0;
       10:   15:    for (int i = low; i < high; ++i) {
        8:   16:        total += i;
        2:   18:    return total;
```

90.91%，比宿主那一回的 100.00% 又低了，咱们看差在哪：差的正是第 10 行 `return value`。数清单之前有一处要说清：交叉跑出的 `.gcda` 攒了两回运行（前面说过一共跑了两遍），清单里的数是单次的两倍，报告头部的 `Runs` 行写着 2，跟宿主第一份报告一个道理。`main` 传给 `clamp` 的两个值，-3 出下界走 `return low`，15 出上界走 `return high`，区间中间的值一个都没传，`return value` 没执行过，`#####` 如实记着。传进去的值就这些，报告没有替咱们圆场。

哪天想把这里补满，办法跟宿主那次是一样的：给 `main` 添一个区间内的输入，比如 `clamp(5, 0, 10)`，`return value` 就有了计数。本篇没有做这个改动，咱们照实停在 90.91%。

两条边界咱们如实摆出来，都是链路自带的限制：

::: warning qemu-user 不是真正的开发板
qemu-user 把 ARM 指令翻译到宿主的 CPU 上执行，程序的逻辑走得通，计数也照记。可咱们要记得，板上的外设、时序跟 qemu 里的环境并不相同，qemu 里跑过的不能当成板上跑过的。要验证板子本身的行为，得让程序在真正的开发板上跑。
:::

::: warning gcov 版本要配套
`.gcda` 是 GCC 15.2.1 写出的，咱们宿主上的 gcov 是 16.2.1。实测宿主 gcov 也能读，报告照出，不过它多提醒两句版本的事：`version 'B52*', prefer 'B62*'`。配套的做法是哪个工具链编出来，就用哪个工具链自带的 gcov 读，`arm-none-linux-gnueabihf-gcov` 跟交叉编译器同版本，读起来不带警告。
:::

咱们把两边的链路对着看（交叉那段是摘录，取的是关键几行），机制是同一套：编译带 `--coverage`，运行写 `.gcda`，gcov 读两份出报告。差别落在两处，编译用交叉工具链，运行在 qemu-user 里，读报告的 gcov 跟着工具链走。宿主的这套走熟了，交叉这边就是换一套工具再走一遍。

## 板上跑测试，差在哪

qemu-user 那一段是实打实跑过的，命令和输出都在上面。板上跑测试这件事，本篇没有实测：手边没有板子，咱们也就不编流程，只把差在哪说清楚。

跟 qemu-user 比，板上跑测试多出来三层事，咱们一层一层摆开。部署是头一层，测试的可执行文件和被测的库得进到板子的文件系统里去，网络拷贝也好，挂载也好，镜像烧写也好，进了板子才算数。运行环境是第二层，板上有板子自己的 libc，动态链接器和库的版本都是板上那套，qemu 里咱们还能拿 `-L` 指个目录过渡，板子上没有这层缓冲。

回传是第三层。测试跑完除了过没过，还留下 `.gcda` 计数文件，得从板子里带回来，才有报告可读。这三层都没有动到覆盖率机制本身，它两边一致，前面交叉覆盖那一段已经走过一遍。板上多出来的部分是部署和回传，解决的是编译产物怎么送进去、结果怎么拿出来的问题，板上实测本篇没做，具体的操作流程咱们一个字都不编。

为什么停在 qemu-user，咱们把原因摆上台面。板子的型号、镜像、烧写的方式各有各的一套，写成步骤就成了某一块板子的操作手册，换块板子就对不上。qemu-user 这一段跟板子型号无关，命令在哪都能跑，所以它进了本篇。板上那一程超出这一篇实测的边界。

这一篇的边界咱们摆在明处。qemu-user 已经能把“编译能过、逻辑不对”这类问题拦下一大部分，指令按 ARM 走，计数按 ARM 攒。它拦不住的是板上才有的那些变量。

## 测试这一章的五篇

到这里，测试这一章的五篇收齐了，咱们回头排一排：[《测试框架选型》][ch04-01]挑框架，[《Catch2 入门》][ch04-02]写用例，[《高级技巧》][ch04-03]铺进阶写法，[《Mock 与测试隔离》][prev]隔开依赖，这一篇把覆盖率接上，又把同一套机制送进了交叉编译的场景。

测试能写、能跑、能量之后，剩下的问题是拿它对付真东西。实践话题里讲配置文件和日志的两篇会拿真库把测试用起来，别的真依赖场景还没有成文的篇目，咱们不做没有篇目撑着的许诺。

您手头的工程要是已经在跑测试，把 `--coverage` 加上量一遍，百分比落在哪、`#####` 指到哪，就从哪里补起。

## 关于输出可复现

覆盖率百分比跟着源码走，咱们贴的数字都守这个理。`calc.cpp` 不动，11 行可执行行就不动，45.45% 和 100.00% 就一直不变。源码改一行，分母变了，数字跟着变。

咱们贴的报告来自一次实测：WSL2，GCC 16.2.1，CMake 4.4.4，Catch2 v3.16.1，2026-11-29。

交叉那一段的工具版本咱们也单独交代，它们跟机器走：Arm GNU Toolchain 15.2.Rel1，qemu-arm 11.1.2，命令里的 `qemu-arm-static` 是本机的二进制名，sysroot 的路径是工具链装在哪就写哪。版本和路径换了，报错的字句可能跟着换，链路不变。

计数文件是累加的，`Runs` 一行记得清楚。咱们贴的计数攒到 6 次，里头有头一批的 2 次。您自己量的时候要想从头数，把旧的 `.gcda` 删掉再跑，要想累计，就让它攒着。

报告里的路径都是当时的。`/tmp/covdemo/calc.cpp` 是那回实验放源码的位置，Graph 和 Data 两行记着构建树里的文件在哪，您那边跑出来是您自己的路径，行号和百分比不跟着路径变。

## 配套示例

咱们把示例目录过一遍，`code/examples/vol7/testing/coverage/` 下六份文件加一个 `arm/` 子目录：

- `calc.h` 声明 `clamp` 和 `sum_range`，一共四行。
- `calc.cpp` 是两个函数的实现，正文贴过整份。
- `test_calc.cpp` 是第一批测试，一个用例两条断言，查区间内取值和下界。
- `test_calc_extra.cpp` 是第二批，补上界和 `sum_range` 各一条，正文整份贴过。
- `CMakeLists.txt` 用 FetchContent 拉 Catch2 v3.16.1（接入的细节见[《FetchContent 与 CPM.cmake》][fetch-cpm]），编出 `calc` 库和 `test_calc`，两份测试文件编进同一个可执行文件，末尾接 `catch_discover_tests`。
- `README.md` 记着构建命令和看点，宿主部分的命令都从那里取，交叉部分的三条按实测记录贴。
- `arm/main.cpp` 是交叉编译的入口，调 `clamp(-3, 0, 10)`、`clamp(15, 0, 10)` 和 `sum_range(1, 5)`，打印两行。

您想自己走一遍，进示例目录跑 README 里的四条命令，打开 `calc.cpp.gcov` 数一数 `#####`。把 `test_calc_extra.cpp` 从 `add_executable` 的源文件列表里拿掉，删掉 build 里的旧 `.gcda`（或换一个干净的 build 目录），重编重测再量，45.45% 就回来了。`.gcda` 会把每次运行攒起来，不删旧的，看到的还是 100.00%。

## 参考资料

- [GCC 手册的 GCov 页][gcov-docs]，`--coverage` 与 gcov 的用法出自这里。
- [Catch2 仓库][catch2-repo]，示例固定的 v3.16.1 和测试宏的文档在这里。

[prev]: 04-mock-and-isolation.md
[ch04-01]: 01-framework-selection.md
[ch04-02]: 02-catch2-basics.md
[ch04-03]: 03-catch2-advanced.md
[presets]: ../chapter01-cmake-fundamentals/04-cmake-presets.md
[fetch-cpm]: ../chapter02-dependencies/02-fetchcontent-and-cpm.md
[gcov-docs]: https://gcc.gnu.org/onlinedocs/gcc/Gcov.html
[catch2-repo]: https://github.com/catchorg/Catch2
