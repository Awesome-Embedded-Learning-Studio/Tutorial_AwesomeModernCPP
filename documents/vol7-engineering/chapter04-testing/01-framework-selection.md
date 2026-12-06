---
title: "测试框架选型"
description: "同一个 add/join 小库，在 GoogleTest、Catch2、doctest 里各写一遍，接进 CMake、用 CTest 跑，再用实测的构建时间、二进制大小和失败信息，给出按场景挑的判断"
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
reading_time_minutes: 22
prerequisites:
  - "vol7 ch02 02: FetchContent 与 CPM.cmake"
  - "vol7 ch00 04: CMakePresets.json——从 cmake -D 老式到 --preset 可复现"
  - "vol7 ch03 03: 性能分析入门"
related:
  - "FetchContent 与 CPM.cmake"
  - "Modern CMake 项目结构：目录怎么摆，CMakeLists 怎么分"
  - "一个 C++ 项目从写完到交付"
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 测试框架选型

上一章管程序出错和跑得慢。调试器让咱们停在出问题的那一行，[性能分析入门][profiling] 告诉咱们时间花在哪。这一篇换一个问题：程序跑得通，改完一处，别处有没有被改坏。导论 [一个 C++ 项目从写完到交付][intro-two] 把调试和测试放在同一条线上，调试管程序不对，测试管改完以后原来对的地方还对不对。

咱们拿导论里的 `test_greet.cpp` 起步，它出自[《从换一台电脑到交给用的人》][intro-one]。它一个 `main`，一次检查，不对就以 1 退出。把 `add` 和 `join` 的三个检查也塞进同一个 `main`，写成三行 `assert`，一个最小规模的测试集就有了。这一篇从这三行 `assert` 缺什么讲起，再看三个框架各自把缺的部分补成什么样。

## 手写 main 加 assert，五个缺口

三行 `assert` 排进 `main`，跑起来只有一条路，从第一行往下走。哪个检查对应哪个行为，咱们读的时候得靠行号和注释去认。想再加一个边界值，得回到 `main` 里添一行。想在另一个文件里查另一组函数，得再写一个 `main`，再想办法把两个 `main` 串起来。测试要自己注册、自己排顺序、自己想办法在一个检查失败以后还把后面的跑完，这些事全落在写测试的人手上。

`assert` 不成立的时候，程序打一句诊断就 abort。诊断里带着源码行和断言原文，`add(2, 3)` 算出来是几、期望是几，都看不到。咱们只知道某一行断言没成立，不知道传进去的实参是什么、函数返回了什么。要看到这些，得在 `assert` 前面自己加打印，或者把它换成手写的 `if`。

发布构建里还有一层。构建里定义 NDEBUG 以后，`assert` 整个被预处理掉，三行检查一行不剩，程序照样编过。咱们要是只靠 `assert` 写检查，发布版里这些检查就是空的。

断言一失败，abort 把整个进程带走，后面两个检查没有跑。三个都成立，`main` 返回 0，可没有任何一行告诉咱们三个检查各过了没有。CTest 读的是进程的退出状态，abort 和正常返回 1 在它眼里都是失败，失败的是哪一个、另外两个跑没跑，它说不出来。

把整个 `main` 交给 CTest，只能写一条 `add_test(NAME calc_tests COMMAND test_add)`。CTest 眼里这就是一个测试，名字叫 `calc_tests`，跑完给一个结果。三个检查里坏了哪一个，咱们得回到程序输出里翻。想让 CTest 按用例名逐个跑、逐个报，得让每个用例变成 CTest 认识的测试，手写 `main` 做不到这件事。

缺口摆到一起，咱们能数出五个：用例没有名字，失败没有值，发布构建里断言会消失，跑完没有逐条汇总，CTest 看不见单独的用例。测试框架把这五样都接过去：给每个用例一个名字，失败时把表达式两边打印出来，断言宏不靠 `assert`、定义了 NDEBUG 也照样报，跑完汇总几个过几个没过，再把用例名交给 CTest 的发现机制。发布构建里的断言，咱们实测过：把 `-DNDEBUG` 打开重编，三家的断言照样报失败。

CTest 是 CMake 带来的测试运行器，跑测试、报结果，写测试不归它。咱们翻一下手册，开头就是这么写的：

> The ctest executable is the CMake test driver program. CMake-generated build trees created for projects that use the enable_testing() and add_test() commands have testing support. This program will run the tests and report results.

这句话翻过来：ctest 是 CMake 的测试驱动程序，用 `enable_testing()` 和 `add_test()` 建出来的构建树带测试支持，它负责跑测试、报结果。测试框架管用例怎么组织、断言怎么报，CTest 管把注册好的测试跑一遍、把结果收上来。咱们写测试时面对的是框架，跑测试时面对的是 CTest。

示例里每一份 CMakeLists 都在头部调用 `enable_testing()`，再把测试可执行文件注册进去。少了这一行，构建树里没有 CTest 要读的测试文件，ctest 跑起来会告诉咱们没有测试可跑。

这一篇的载体是一个 `add`/`join` 小库。`add` 把两个整数相加，`join` 把两个字符串接起来，头文件和实现一共几行，示例里变动的只有框架那几行。三个测试查的是同一组行为，两个正数相加、两个负数相加、两个单词拼接，咱们在三家框架里各写一遍。示例放在 `code/examples/vol7/testing/framework-comparison/` 下，gtest、catch2、doctest 三个子目录各是一个独立工程。

## 三家各是什么

头一家是 GoogleTest，Google 的 C++ 测试与 mock 框架，mock 指的是测试里替代真实依赖的假对象。咱们翻官方用户指南，第一句是：

> GoogleTest is Google's C++ testing and mocking framework.

GoogleTest 还带 gmock，和测试框架在同一套里。mock 的用法归本章后面讲 Mock 的那一篇（按规划，篇目从[章首页][ch04-index]看），这一篇只说它带 gmock，咱们不展开。版本 1.18 要求 C++17，仓库 README 的原句是：

> The 1.18.x branch requires at least C++17.

示例用的版本是 v1.18.0，用 C++20 编，许可为 BSD 3-Clause，咱们把版本和许可记进表里。

第二家是 Catch2。仓库 README 说它主要是一个 C++ 单元测试框架，也提供基本的 micro-benchmark（微基准测试）功能和简单的 BDD（行为驱动开发）宏，咱们看原句：

> Catch2 is mainly a unit testing framework for C++, but it also provides basic micro-benchmarking features, and simple BDD macros.

同一页还有一句讲写法，咱们一并引全：

> Test names do not have to be valid identifiers, assertions look like normal C++ boolean expressions, and sections provide a nice and local way to share set-up and tear-down code in tests.

翻成中文，测试名不必是合法标识符，断言看起来就是普通的 C++ 布尔表达式，section 用来就近共享 setup 和 teardown，也就是一段测试的准备和收尾代码。它支持 C++14、C++17 及以后的版本，C++11 留在 v2.x 分支。示例用的版本是 v3.16.1，许可为 Boost 软件许可 1.0（BSL-1.0），咱们接进 CMake 的就是这个版本。

第三家是 doctest，咱们看它的 README 怎么自称：

> doctest is a new C++ testing framework but is by far the fastest both in compile times (by orders of magnitude) and runtime compared to other feature-rich alternatives.

这句话是官方自称，本篇的实测在后面。它说自己和别的框架最大的不同是轻、不侵入，咱们看原句：

> The key differences between it and other testing frameworks are that it is light and unintrusive

形态上它是一份单头文件，许可 MIT，示例用的版本是 v2.5.3。咱们把三家摆成一张表，版本、许可、形态各占一列：

| 框架 | 版本 | 许可 | 形态 |
| --- | --- | --- | --- |
| GoogleTest | v1.18.0 | BSD 3-Clause | 库，带 gmock |
| Catch2 | v3.16.1 | BSL-1.0 | 库 |
| doctest | v2.5.3 | MIT | 单头文件 |

生态里还有 Boost 自带的测试框架 Boost.Test。咱们这一篇没装也没测，不对它下性能或功能的判断。

三家都用 FetchContent 接入，版本固定在 `GIT_TAG` 里。固定版本这件事第 2 章 [FetchContent 与 CPM.cmake][fetch-cpm] 讲过，标签底下是具体的提交，咱们写示例 CMakeLists 时照那一篇的写法来。

## 同一个库，三套测试

三个测试文件并排放，咱们一份一份看。GoogleTest 的写法是 `TEST` 宏，两个参数分别是测试套件名和用例名，失败时输出把它们拼成 `AddTest.Positive` 这样的名字。

```cpp
#include <gtest/gtest.h>

#include "add.h"

TEST(AddTest, Positive) {
    EXPECT_EQ(add(2, 3), 5);
}

TEST(AddTest, Negative) {
    EXPECT_EQ(add(-2, -3), -5);
}

TEST(JoinTest, TwoWords) {
    EXPECT_EQ(join("hello", "world"), "helloworld");
}
```

第二份是 Catch2。它用 `TEST_CASE`，名字是一整个字符串，里面可以有空格，不必是合法的 C++ 标识符。第二个字符串是标签，用来按组筛选用例，`[add]` 和 `[join]` 就是两个标签。断言用 `REQUIRE`，失败就退出当前用例，咱们拿它和 `TEST` 宏比，差别在名字、标签和断言三处。

```cpp
#include <catch2/catch_test_macros.hpp>

#include "add.h"

TEST_CASE("add positive", "[add]") {
    REQUIRE(add(2, 3) == 5);
}

TEST_CASE("add negative", "[add]") {
    REQUIRE(add(-2, -3) == -5);
}

TEST_CASE("join two words", "[join]") {
    REQUIRE(join("hello", "world") == "helloworld");
}
```

第三份是 doctest。它也用 `TEST_CASE`，名字同样是字符串。断言用 `CHECK`，失败以后当前用例接着跑。文件第一行的宏 `DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN` 给测试文件所在的翻译单元补一个 `main`，咱们不用自己写。

```cpp
#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include <doctest/doctest.h>

#include "add.h"

TEST_CASE("add positive") {
    CHECK(add(2, 3) == 5);
}

TEST_CASE("add negative") {
    CHECK(add(-2, -3) == -5);
}

TEST_CASE("join two words") {
    CHECK(join("hello", "world") == "helloworld");
}
```

把三份文件对一遍，差别落在名字、标签和断言上。名字的写法差一层：GoogleTest 的套件名和用例名是两个标识符，Catch2 和 doctest 的用例名是自由字符串。标签这一层只有 Catch2 有：`TEST_CASE` 的第二个字符串，用来按组筛选用例，GoogleTest 和 doctest 不写。断言的行为差一层：`EXPECT_EQ` 失败以后当前用例继续跑，`REQUIRE` 失败就退出当前用例，`CHECK` 失败也继续。三家在失败时都会把表达式两边打印出来，形式各不同，失败信息那一段咱们再并排对。

三个文件都是三个测试，行数也接近：GoogleTest 和 Catch2 各 15 行，doctest 16 行，多出来的一行是 `main` 宏。三份文件的差别在写法，行数不作依据，咱们别拿这一行说谁更省事。

库这边，三个子目录里各有一份 `add.h` 和 `add.cpp`，内容一样，咱们只看其中一份。头文件一共几行：

```cpp
#pragma once

#include <string>

int add(int a, int b);
std::string join(const std::string& a, const std::string& b);
```

`add` 返回两个参数的和，`join` 返回两个字符串接起来的结果，两个函数的实现都是一行 `return a + b`，没有别的分支。三份测试文件都只 include 自己目录里的 `add.h` 和框架的头文件，没有共享的测试工具头，三份文件因此能各自独立编。咱们读到的依赖就这么多。

测试里的取值范围也窄，两个正数、两个负数、两个单词，三个检查各占一个用例，没有参数化，也没有 fixture（测试夹具）。三份文件想查的是同一组行为，咱们把其他条件收掉，只剩写法上的差别。

## 接进 CMake

三份 CMakeLists 的结构一样，声明依赖、拉取、编库、编测试、链接、注册各占一段。gtest 的头部是这样，另外两份把 `project` 挪到 `enable_testing` 前面，其余两行一样，咱们对照着看：

```cmake
cmake_minimum_required(VERSION 3.20)
enable_testing()
project(gtest_demo CXX)
set(CMAKE_CXX_STANDARD 20)
```

`enable_testing()` 这一行让 CMake 在构建树顶层写一份 CTest 读的测试清单，位置在 `add_test` 和发现函数之前。这一行漏掉，ctest 会说没有测试可跑，前面注册得再多也看不见，咱们在三份文件里都能找到它。

`FetchContent_MakeAvailable` 把声明的依赖填充到位，源码进 `_deps`，后面链接用的 target 名才存在。第 2 章讲过，`FetchContent_MakeAvailable` 会检查有没有填充过，有就复用，没有就自己克隆，咱们不用手动去拉。

接入框架的那几行在下面，`add_library`、`add_executable` 这些共有的行省掉了，每条片段都从示例文件里逐字摘出来，咱们对照示例目录就能核。库目标叫 `calc`，测试可执行文件叫 `test_add`，这两行也省掉了。

```cmake
include(FetchContent)
FetchContent_Declare(
    googletest
    GIT_REPOSITORY https://github.com/google/googletest.git
    GIT_TAG v1.18.0
    GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(googletest)
target_link_libraries(test_add PRIVATE calc GTest::gtest_main)
include(GoogleTest)
gtest_discover_tests(test_add)
```

这几行各管一件事，咱们一行一行看。`GTest::gtest_main` 是 GoogleTest 自带的 main 库，链接它，测试文件里就不用写 `main`。`include(GoogleTest)` 把发现用例的 CMake 模块引进来，`gtest_discover_tests` 在构建后跑一遍测试程序，用 `--gtest_list_tests` 拿到用例名，再把每个用例注册成一条 CTest 测试。

```cmake
include(FetchContent)
FetchContent_Declare(
    Catch2
    GIT_REPOSITORY https://github.com/catchorg/Catch2.git
    GIT_TAG v3.16.1
    GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(Catch2)
target_link_libraries(test_add PRIVATE calc Catch2::Catch2WithMain)
list(APPEND CMAKE_MODULE_PATH ${catch2_SOURCE_DIR}/extras)
include(Catch)
catch_discover_tests(test_add)
```

`Catch2::Catch2WithMain` 提供 `main`。Catch2 的发现模块不在 CMake 自带的那套里，`catch_discover_tests` 要等 `include(Catch)` 之后才有定义。这里有一处咱们容易记混：Catch2 作为子工程被拉下来时，会把源码树里的 extras 目录加进 `CMAKE_MODULE_PATH` 再传给父作用域，所以示例里 `list(APPEND ...)` 那行删掉，configure 也能过。`catch_discover_tests` 删掉，只是用例发现不到。真会当场报错的是删掉 `include(Catch)`，configure 会说 `Unknown CMake command "catch_discover_tests"`。示例里保留 `list(APPEND ...)` 这一行，按官方写法来，不靠这个副作用。

```cmake
include(FetchContent)
FetchContent_Declare(
    doctest
    GIT_REPOSITORY https://github.com/doctest/doctest.git
    GIT_TAG v2.5.3
    GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(doctest)
target_link_libraries(test_add PRIVATE calc doctest::doctest)
list(APPEND CMAKE_MODULE_PATH ${doctest_SOURCE_DIR}/scripts/cmake)
include(doctest)
doctest_discover_tests(test_add)
```

doctest 这边不一样。`doctest::doctest` 是头文件库目标，`main` 由测试文件里的宏提供。发现模块在源码树的 scripts/cmake 目录，`include(doctest)` 之后才有 `doctest_discover_tests`。它也在构建后跑一遍测试程序，把用例名报给 CTest，咱们不用手写 `add_test`。

咱们把三组都跑一遍 ctest，每组三条测试，全都过。下面是 GoogleTest 那组的原样输出，Catch2 和 doctest 的格式一样，用例名和工程路径跟着各自的项目走：

```text
Test project /tmp/excheck/gtest/build
    Start 1: AddTest.Positive
1/3 Test #1: AddTest.Positive .................   Passed    0.00 sec
    Start 2: AddTest.Negative
2/3 Test #2: AddTest.Negative .................   Passed    0.00 sec
    Start 3: JoinTest.TwoWords
3/3 Test #3: JoinTest.TwoWords ................   Passed    0.00 sec

100% tests passed out of 3

Total Test time (real) =   0.01 sec
```

`100% tests passed out of 3` 是 CTest 的汇总行，三组都是这一句。路径 `/tmp/excheck/...` 是当时构建树的位置，到了您那边会是您自己的路径。GoogleTest 注册的名字就是上面的三条，由套件名和用例名拼起来。Catch2 和 doctest 的用例名是 `TEST_CASE` 后面的字符串：

| 框架 | CTest 里的用例名 |
| --- | --- |
| Catch2 v3.16.1 | `add positive`、`add negative`、`join two words` |
| doctest v2.5.3 | `add positive`、`add negative`、`join two words` |

结果是一样的：三个框架都能被 CTest 按用例名发现，一个用例一条结果。CTest 对同一个可执行文件跑三次，每次传的过滤器不同，逐个用例的结果由发现机制报回来。咱们在 CTest 的列表里看到的，就是测试文件里写的名字。

`add_test` 和发现函数的区别在这里。`add_test(NAME calc_tests COMMAND test_add)` 把整个可执行文件注册成一条测试，跑一次给一个结果。发现函数跑一遍可执行文件，问出有哪些用例，再给每个用例写一条 `add_test`，CTest 才有逐个用例的结果。两种写法都能跑，粒度不一样，咱们按想要的报告粒度挑。

构建目录里还能用 `ctest -N` 只列用例，不跑。列出来的就是注册时写下的名字，三个工程各三条，一共九个测试条目。名字对不上，多半是发现函数没接上，或者测试可执行文件没编出来，咱们从发现函数和可执行文件两头查。

## 构建时间与二进制大小

几组数摆进一张表，咱们读之前把口径认清楚。configure 是第一次配置，含 FetchContent 克隆，build（墙钟）是从零编完的 `real`，build（CPU）是同一次构建的 `user`，二进制是 build 目录里 `test_add` 的大小。三组数都在同一台电脑上量，Release 构建，`cmake --build build -j`，环境是 WSL2、GCC 16.2.1、CMake 4.4.4。

| 框架 | configure（墙钟） | build（墙钟） | build（CPU） | `test_add` 字节数 |
| --- | --- | --- | --- | --- |
| GoogleTest v1.18.0 | 3.942 s | 16.387 s | 16.107 s | 601160 |
| Catch2 v3.16.1 | 3.516 s | 17.266 s | 2m22.646s | 1287160 |
| doctest v2.5.3 | 4.194 s | 5.768 s | 8.905 s | 280616 |

configure 那一列里，三份工程第一次配置都要克隆框架源码，网络快慢、机器忙不忙都算在里面。doctest 的 4.194 秒还比另外两家高，单看这个数说不了它配置起来更重。咱们只在同一台电脑、同一轮测量里比相对量。

build（墙钟）那一列里，doctest 的 5.768 秒明显短。Catch2 的 17.266 秒是墙钟，build（CPU）那一列里是 2m22.646s，那是多个编译进程合起来花的 CPU 时间，并行编译把墙钟压短了。咱们不能拿 CPU 时间去比墙钟，两个口径不一样。

二进制那一列，Catch2 的 1287160 字节，约是 GoogleTest 601160 字节的两倍多。doctest 的 280616 字节，不到 GoogleTest 的一半。差别在链接进去的代码里，咱们下一段看。

这一列量的是测试可执行文件的大小，也就是这一组测试为框架付的代价，数字是咱们自己量出来的。Catch2 的二进制里链接了 Catch2 的库和 `Catch2WithMain`，GoogleTest 的二进制里链接了 gtest 和 gtest_main，没有链 gmock，doctest 是单头文件，用到的部分随测试文件展开。三家带进二进制的代码范围不同，大小跟着变。

doctest 的 5.768 秒和 280616 字节，和它自称的“编译最快、轻量”方向一致。样本只有三个测试，咱们不能从这里外推“数量级”，那句话是它自己的说法，本篇只把表里这几列摆出来。

::: tip 第一次配置要联网
咱们第一次配置三份工程时，FetchContent 都要从 GitHub 克隆框架源码，所以那一趟得联网。拉下来以后 `_deps` 里留着源码，第二次 configure 不再下载。表里的 configure 秒数含这一趟克隆，网络慢的时候还会更高。
:::

构建开销算选型里的一项。一个团队每天编几十遍，5 秒和 17 秒的差别会累积起来。一个工程一个月才编一回，这一项的分量就轻，咱们按自己的编译频率掂量。

## 失败信息长什么样

想看清失败信息，得让测试真失败一次。咱们把 `add(2, 3)` 的期望值临时从 5 改成 6，三个工程各重编一遍，再直接跑测试程序。三家的输出都截了第一处失败，后面的用例和汇总行省掉了，省略的位置在各段后面说明。

GoogleTest 的输出，开头报 `main` 是从哪来的，再列用例，失败那一段长这样，省掉了后面的用例列表和末尾的 PASSED/FAILED 汇总。咱们逐行读一遍：

```text
Running main() from /tmp/testcmp/gtest/build/_deps/googletest-src/googletest/src/gtest_main.cc
[==========] Running 3 tests from 2 test suites.
[----------] Global test environment set-up.
[----------] 2 tests from AddTest
[ RUN      ] AddTest.Positive
/tmp/testcmp/gtest/test_add.cpp:6: Failure
Expected equality of these values:
  add(2, 3)
    Which is: 5
  6

[  FAILED  ] AddTest.Positive (0 ms)
```

这几行里，文件名和行号指到 `test_add.cpp` 第 6 行，`Which is` 后面是 `add(2, 3)` 算出来的 5，再下一行是期望的 6。第一行的 main 路径来自 gtest_main，里面带着构建目录，换一台电脑或换一个构建目录就会变，咱们那边看到的是自己的路径。

Catch2 的输出带一个随机种子，失败那一段是这样（省掉了版本横幅、用例标题和分隔线、末尾的汇总），咱们读的时候别把它当成失败的原因：

```text
Randomness seeded to: 1162214112

/tmp/testcmp/catch2/test_add.cpp:5
...............................................................................

/tmp/testcmp/catch2/test_add.cpp:6: FAILED:
  REQUIRE( add(2, 3) == 6 )
with expansion:
  5 == 6
```

差别在排版。Catch2 把文件名和行号各打一遍，再打 `REQUIRE` 的原文，`with expansion` 后面是代入实参以后的两边：`5 == 6`。随机种子每次运行都可能变，它用来复现随机顺序，跟这次失败无关，咱们不用管它。

doctest 的输出最紧凑，失败那一段是这样（末尾的汇总省掉了），咱们对照前两份看：

```text
[doctest] doctest version is "2.5.3"
[doctest] run with "--help" for options
===============================================================================
/tmp/testcmp/doctest/test_add.cpp:6:
TEST CASE:  add positive

/tmp/testcmp/doctest/test_add.cpp:7: ERROR: CHECK( add(2, 3) == 6 ) is NOT correct!
  values: CHECK( 5 == 6 )
```

这几行里，文件名和行号在报错行前面，用例名单独一行，`ERROR` 后面是 `CHECK` 的原文，`values` 后面是两边代入实参的值。这段输出在三家里行数最少，咱们看：开头两行是 doctest 的版本与帮助提示，接着就是失败段，路径和用例名都在。

三家的形式对一遍，表达式和实参值都打印出来了，只是摆法不同。GoogleTest 把实际值放在 `Which is` 后面，期望值另起一行。Catch2 用 `with expansion` 把两边写成 `5 == 6`。doctest 用 `values` 把 `CHECK` 的两边并在一行。失败信息里哪些是框架的固定格式，哪些是环境带出来的，咱们分开看：文件名和行号、表达式原文、实际值和期望值由框架的输出格式和源码行号决定，路径、随机种子跟机器和这一次运行走。

直接跑测试程序，看到的是框架的原始输出。带 `--output-on-failure` 跑 ctest 时，ctest 打一行带 `***Failed` 的结果，接着把测试程序的原样输出贴出来，最后才是它自己的汇总。读失败信息时，咱们从框架那一段看起，再看 ctest 的汇总，顺序反了容易只看到一句“test failed”。

行号也对得上源码。GoogleTest 指到断言所在的那一行，Catch2 把用例起始行和失败行各打一遍，doctest 的 `ERROR` 行指到 `CHECK` 那一行。行号由源码决定，改一次测试文件，三个框架报的行号都会跟着挪，咱们不必背数字。

失败信息里的用例名，跟测试文件里写的对得上。GoogleTest 打的是 `AddTest.Positive`，Catch2 打的是 `add positive`，doctest 也打 `add positive`。GoogleTest 的名字由套件名和用例名拼出来，Catch2 和 doctest 直接用 `TEST_CASE` 的字符串，CTest 注册时用的也是这些名字，咱们能在两处对上号。

挑的时候，咱们看上面那三段输出，三家都够用。失败信息读得快不快，决定改错要花多久。团队里平时读谁家的输出更顺眼，就挑谁家，别为这一项换掉已经用顺手的框架。

## 怎么挑

咱们按场景给判断，三种情况各偏向一家：

| 手上的情况 | 选哪家 | 为什么 |
| --- | --- | --- |
| 已经有 Google 生态，或者要用 gmock | GoogleTest | 测试和 mock 在同一套框架里，已有的工具和习惯不用换 |
| 在意编译时间，要单头文件，工程小或者跑在嵌入式环境 | doctest | 构建开销和二进制在三家里最小，单头文件放进来就能用 |
| 要自然断言，用 section 共享 setup，还想顺手做 micro-benchmark | Catch2 | 断言像普通布尔表达式，分段写法和 benchmark 都在同一套里 |

咱们按表把理由说开。GoogleTest 的生态成熟，gmock 跟它一套，团队里已经在用 Google 的测试工具，接进来不用换习惯。doctest 的编译开销和二进制在三家里最小，单头文件往工程里一放就能用，小工程和资源紧的环境省事。Catch2 的断言写起来像普通 C++ 表达式，section 把准备和收尾就近放，micro-benchmark 也在同一个框架里。

三家也有共同点。都能用 FetchContent 拉，都能被 CTest 按用例名发现。C++ 标准的门槛不一样：GoogleTest 1.18 要 C++17，Catch2 v3 支持 C++14、C++17 及以后的版本，doctest 这一篇没有实测它在哪个标准以下编不过，咱们不替它下判断。

许可这块，三家都宽松，义务写在各自的 LICENSE 里，具体是这几项。BSD 3-Clause 和 MIT 要求在分发时保留版权和许可声明，源码和二进制都算。BSL-1.0 也这么要求，不过分发物只是机器可执行目标码时可以不随附声明。三家都带免责声明，条文看各自的 `LICENSE` 文件，商用项目接进去之前，咱们最好请法务看一眼。

本卷后面的篇目用 Catch2，《Catch2 入门》是本章第 2 篇（按规划，篇目从[章首页][ch04-index]看）。这是本卷的选择。咱们选它，是因为它的断言写法、section 和 micro-benchmark 放在同一套东西里，后面的示例讲起来顺。换一个团队、换一个工程，按上面的场景表挑，挑到别家也正常。

真要一个默认判断，咱们按三种情况给。没有特别偏好、只是给新工程配测试，Catch2 的写法顺手，门槛也不高。团队已经有 Google 测试栈，或者马上要用 gmock，直接选 GoogleTest。编译预算紧、工程要跑在资源少的环境里，doctest 更合适。

别只看功能表。编译时间、二进制大小、失败信息、团队熟悉度，这几项都在前面的数里或输出里。功能表最容易抄，也最容易漏掉代价，咱们按手里的工程掂量哪几项算数。本章第 2 篇《Catch2 入门》（按规划）接着把测试写细。

## 关于输出可复现

构建时间和二进制大小随机器、编译器和网络浮动。咱们贴的是同一台电脑上某一轮的实测：Release 构建，`cmake --build build -j`，WSL2 内核 6.18.33.2、GCC 16.2.1、CMake 4.4.4，2026-11-29。换一台电脑，configure 的秒数会跟着网络变，build 的秒数会跟着核数和编译器变，二进制大小也会跟着编译器版本变，`-j` 的数字不同，墙钟也跟着变。

失败输出里的 `/tmp/testcmp/...` 和 ctest 输出里的 `/tmp/excheck/...` 是当时两套实验目录，您那里是您自己的。GoogleTest 第一行的 main 路径带着构建目录，Catch2 的随机种子每次可能不同，路径也会变。文件名和行号、表达式原文、实际值和期望值不变，源码不动，它们就一直是那几行。

## 配套示例

配套示例在 `code/examples/vol7/testing/framework-comparison/` 下，您进三个子目录各跑一遍。gtest、catch2、doctest 各是一个独立 CMake 工程，每个工程里有一份 `add.h`、一份 `add.cpp`、一份 `test_add.cpp` 和一份 `CMakeLists.txt`。示例根目录的 `README.md` 里有构建命令：`cmake -S . -B build -DCMAKE_BUILD_TYPE=Release`，`cmake --build build -j`，`ctest --test-dir build --output-on-failure`。三份工程都用 FetchContent 拉，各自把版本固定在 `GIT_TAG` 里，跑的是同一组三个测试。

您想自己重做失败那一组，把 `test_add.cpp` 里的期望值 5 改成 6，重编，再直接跑 `build/test_add`，别经过 ctest，就能看到上面那几段输出。走 ctest 的话，它打一行结果，接着贴程序的输出，最后给汇总，框架的原话在中间。

## 参考资料

- [GoogleTest 用户指南][gtest-guide]，GoogleTest 的定位原句出自这里。
- [GoogleTest 仓库][gtest-repo]，v1.18.0 的标签、C++17 要求与 BSD 3-Clause 许可出自这里。
- [Catch2 仓库][catch2-repo]，定位、写法、C++ 标准与 BSL-1.0 许可的原句出自这里。
- [doctest 仓库][doctest-repo]，官方自称、单头文件形态与 MIT 许可出自这里。
- [CTest 手册][ctest-manual]，CTest 作为 CMake 测试驱动程序的定位原句出自这里。

[fetch-cpm]: ../chapter02-dependencies/02-fetchcontent-and-cpm.md
[profiling]: ../chapter03-debugging/03-profiling-basics.md
[intro-two]: ../chapter00-engineering-intro/03-from-code-to-delivery.md
[intro-one]: ../chapter00-engineering-intro/02-from-another-machine-to-delivery.md
[ch04-index]: index.md
[gtest-guide]: https://google.github.io/googletest/
[gtest-repo]: https://github.com/google/googletest
[catch2-repo]: https://github.com/catchorg/Catch2
[doctest-repo]: https://github.com/doctest/doctest
[ctest-manual]: https://cmake.org/cmake/help/latest/manual/ctest.1.html
