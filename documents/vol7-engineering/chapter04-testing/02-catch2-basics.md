---
title: "Catch2 入门"
description: "同一个 add/join 小库，从 TEST_CASE 和 REQUIRE 走到 SECTION、标签和浮点比较：-s 的输出、--list-tests、ctest -N 与浮点失败的展开都来自实测，讲清 REQUIRE 与 CHECK 的分工、SECTION 为什么让用例跑两遍"
chapter: 7
order: 2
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
  - "vol7 ch04 01: 测试框架选型"
  - "vol7 ch02 02: FetchContent 与 CPM.cmake"
  - "vol7 ch00 04: CMakePresets.json——从 cmake -D 老式到 --preset 可复现"
related:
  - "测试框架选型"
  - "FetchContent 与 CPM.cmake"
  - "Modern CMake 项目结构：目录怎么摆，CMakeLists 怎么分"
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# Catch2 入门

上一篇[《测试框架选型》][prev]把三家框架摆在一起，比构建开销，比失败信息，给出按场景挑的判断。这一篇不再比，咱们把测试真正写出来。本卷后面的示例都用 Catch2，从这里往下走。

载体还是那个 `add`/`join` 小库。`add` 把两个整数相加，`join` 把两个字符串接起来，头文件和实现加起来十几行。示例放在 `code/examples/vol7/testing/catch2-basics/`，这一篇贴的代码大多从那里逐字摘出来，您对照目录就能核。浮点比较另写一份临时测试文件，不在示例目录，正文里单独给。

示例里 `tests.cpp` 和 `calc.cpp` 编进同一个可执行文件，`calc.h` 就放在同一个目录，`#include "calc.h"` 用相对路径找得到。测试和被测代码同目录，咱们改哪一头都不用换地方。

CMake 接入和 `catch_discover_tests` 上一篇讲完了，这一篇不重复贴 CMakeLists。可执行文件叫 `tests`，咱们要提的只有链接那一行：

```cmake
target_link_libraries(tests PRIVATE Catch2::Catch2WithMain)
```

`Catch2WithMain` 把 `main` 一起带进来，咱们写测试文件时不用自己写。FetchContent 的声明、`GIT_TAG` 固定版本这些，见[《FetchContent 与 CPM.cmake》][fetch-cpm]，这里也不再贴。

咱们这一篇把写测试的几件事走一遍：一个用例怎么起，断言怎么写，section 怎么让用例跑两遍，标签怎么筛，浮点比较为什么得换个写法。每一件事配一段实测，命令和输出照录，路径和种子这类会变的东西在末尾统一说。

## 第一个用例：TEST_CASE 和 REQUIRE

咱们从第一个用例看起。测试文件的头几行加第一个用例，连 `#include` 一起贴，逐字照录：

```cpp
#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <vector>

#include "calc.h"

TEST_CASE("add handles positive numbers", "[add]") {
    REQUIRE(add(2, 3) == 5);
    CHECK(add(0, 0) == 0);
}
```

咱们写 `tests.cpp`，四个头文件按用到的部分留。`catch_test_macros.hpp` 带 `TEST_CASE`、`REQUIRE`、`CHECK` 三个宏，每个用例都要它。`catch_approx.hpp` 给浮点比较，`<vector>` 给后面 `vector sizing` 里的 `std::vector` 用，`calc.h` 是咱们自己的库。多 include 一个用不上的头，就多一处编译依赖，咱们用到哪个加哪个。

咱们读用例名：整段字符串 `"add handles positive numbers"`，里面有空格，不必是合法的 C++ 标识符。Catch2 文档里 `test name` 和 `section name` 都是自由的引号字符串，名字写成一句人话，失败的时候好读。

第二个字符串 `"[add]"` 是标签，分组用的，咱们讲到标签的时候再展开。

`TEST_CASE` 自己注册，文件里写几个，运行时认几个，不用在别处登记，也不用写 `main`。`REQUIRE` 失败的时候，Catch2 把表达式两边打印出来，然后中止当前用例，这个用例后面的断言不跑，下一个用例照跑。咱们在下一节把这个行为测一遍。

咱们看 `assert` 和 `REQUIRE` 的差别：`assert` 只会说某一行没成立，`REQUIRE` 能把 `add(2, 3) == 5` 的左右两份分别记下来，打印时两边都给人看。Catch2 把这叫表达式分解，它靠重载比较运算符办到，不靠编译器给的诊断。

咱们编好以后跑一遍，末尾是这样一行：

```text
All tests passed (10 assertions in 5 test cases)
```

10 条断言，5 个用例。咱们拿 10 和 5 对一下：两个数对不上，原因有两层。一个用例里可以放好几条断言，`add handles positive numbers` 就带了两条。`vector sizing` 还带着 `SECTION`，一个用例要跑两遍。10 条断言怎么分到 5 个用例上，等 section 那部分讲完，这个数就清楚了。

咱们看到的默认输出只报失败，通过的断言不打印。平时跑测试见到的最多是一行汇总，想把每条通过的断言都看一遍，得加 `-s`。讲 SECTION 的时候，那些 `PASSED:` 段就是 `-s` 打出来的。

## REQUIRE 失败就停，CHECK 接着跑

两个宏的差别，得让断言真失败一次才看得见。咱们把 `add(2, 3)` 的期望值写成 6，两个用例各放一条，一个用 `CHECK`，一个用 `REQUIRE`，每个用例后面再放一条会通过的 `CHECK`。这回的测试文件没有放进示例目录，编出来是可执行文件 `fail_tests`。跑起来是这样，除种子行和横幅之间那行波浪线外，命令和输出照录：

```terminal
$ ./build/fail_tests
Randomness seeded to: 3610317970

fail_tests is a Catch2 v3.16.1 host application.
Run with -? for options

-------------------------------------------------------------------------------
check keeps the case running
-------------------------------------------------------------------------------
/tmp/catchbasic/fail.cpp:5
...............................................................................

/tmp/catchbasic/fail.cpp:6: FAILED:
  CHECK( add(2, 3) == 6 )
with expansion:
  5 == 6

-------------------------------------------------------------------------------
require stops the case
-------------------------------------------------------------------------------
/tmp/catchbasic/fail.cpp:10
...............................................................................

/tmp/catchbasic/fail.cpp:11: FAILED:
  REQUIRE( add(2, 3) == 6 )
with expansion:
  5 == 6

===============================================================================
test cases: 2 | 2 failed
assertions: 3 | 1 passed | 2 failed
```

通过的断言默认不打印，咱们在输出里只看得到两段 `FAILED:`。`CHECK` 那个用例没有停，后面那个 `CHECK` 跑完才收尾，所以它记了一条失败、一条通过。`REQUIRE` 那个用例停在失败处，后面那个 `CHECK` 没有跑到。这一次运行里 REQUIRE 用例排在最后，它后面没有别的用例，下一个用例照跑这件事在这段输出里看不到。重跑一次，顺序可能换过来。

Catch2 的断言文档写得很干脆：`REQUIRE` 那一组宏测试表达式，失败就中止这个用例。`CHECK` 那一组等价，但断言失败以后同一个用例继续执行，适合一连串互相独立的检查，看全部结果比停在第一处失败更有用。咱们翻过来，就是刚才说的差别。

咱们对一下汇总行：3 条断言 = `CHECK` 用例的 2 条 + `REQUIRE` 用例的 1 条，`REQUIRE` 后面那个 `CHECK` 没有进入统计。`assertions: 3 | 1 passed | 2 failed` 记的就是这个。

两个宏失败的样子一样，都是一行 `FAILED:` 加一行 `with expansion:`。`5` 是 `add` 算出来的，`6` 是咱们写的期望值。

怎么挑：互相独立的检查用 `CHECK`，一次跑完能看到所有结果。后面的检查依赖前面成立时用 `REQUIRE`，前面不成立，后面在错的前提上再报几条也没有意义。您不要一律 `REQUIRE`，一个用例写到第十条断言，头一条坏了后面九条全不跑，改起来得来回九回。

## SECTION：一个用例跑两遍

setup 是 `SECTION` 外面的准备代码，几个 `SECTION` 共用。写测试的人把公共的准备放在外面，每个 `SECTION` 跑的时候都重做一遍，用例也就从开头跑一遍。示例里 `vector sizing` 是这么写的，咱们逐字照录：

```cpp
TEST_CASE("vector sizing", "[sections]") {
    std::vector<int> v = {10, 20, 30};
    REQUIRE(v.size() == 3);
    SECTION("resize bigger") {
        v.resize(5);
        CHECK(v.size() == 5);
    }
    SECTION("reserve bigger") {
        v.reserve(10);
        CHECK(v.size() == 3);
        CHECK(v.capacity() >= 10);
    }
}
```

`v` 的位置在这个用例里很要紧。它在 `SECTION` 外面建好，`REQUIRE(v.size() == 3)` 也在外面，咱们看两个 `SECTION` 都从这个前提往下做。

两个 `SECTION` 改的东西不一样，咱们分别看。`resize(5)` 改的是元素个数，改完是 5。`reserve(10)` 只预留容量，个数还是 3，再查容量够不够 10。两段里的 `CHECK` 量的正是这两件事。

两段写在一个 `TEST_CASE` 里，看着像按顺序执行。跑起来不是这样。咱们加 `-s`，让通过的断言也打出来，`vector sizing` 在输出里占的几段是这样（同一次运行里其余用例的段落省掉了）：

```text
-------------------------------------------------------------------------------
vector sizing
-------------------------------------------------------------------------------
/tmp/catchbasic/tests.cpp:21
...............................................................................

/tmp/catchbasic/tests.cpp:23: PASSED:
  REQUIRE( v.size() == 3 )
with expansion:
  3 == 3

-------------------------------------------------------------------------------
vector sizing
  resize bigger
-------------------------------------------------------------------------------
/tmp/catchbasic/tests.cpp:24
...............................................................................

/tmp/catchbasic/tests.cpp:26: PASSED:
  CHECK( v.size() == 5 )
with expansion:
  5 == 5

-------------------------------------------------------------------------------
vector sizing
-------------------------------------------------------------------------------
/tmp/catchbasic/tests.cpp:21
...............................................................................

/tmp/catchbasic/tests.cpp:23: PASSED:
  REQUIRE( v.size() == 3 )
with expansion:
  3 == 3

-------------------------------------------------------------------------------
vector sizing
  reserve bigger
-------------------------------------------------------------------------------
/tmp/catchbasic/tests.cpp:28
...............................................................................

/tmp/catchbasic/tests.cpp:30: PASSED:
  CHECK( v.size() == 3 )
```

咱们数标题：`vector sizing` 在输出里出现四次，两次是不带 section 名的用例头，两次是带 `resize bigger`、`reserve bigger` 的段头。`REQUIRE( v.size() == 3 )` 跟着出现两次，展开都是 `3 == 3`。每次只进一个 `SECTION`，两次合起来才是两个 `SECTION` 都跑过。

咱们看 Catch2 教程里的原句：

> For each `SECTION` the `TEST_CASE` is **executed from the start**.

咱们翻过来：每一个 `SECTION`，`TEST_CASE` 都从开头执行一遍。setup 写在 `SECTION` 外面，所以每跑一遍都重新建一次 `v`，每个 `SECTION` 拿到的是自己的新容器。上一个 `SECTION` 把元素个数改成 5 这件事，进不到下一个 `SECTION` 里。两个 `SECTION` 之间没有依赖关系，顺序换一下，结果一样。

上面那段摘录停在 `tests.cpp:30` 的 `CHECK( v.size() == 3 )`，`reserve bigger` 的第二条 `CHECK( v.capacity() >= 10 )` 没有贴出来，咱们看见的只是它第一条。截断的位置不影响前面几条，两次 `REQUIRE` 都在这一段里。

所以咱们不能把 section 当 if/else 用。if/else 走一个分支，`SECTION` 两个都跑，跑两遍。`vector sizing` 因此跑了两遍，断言数也跟着涨：两次 `REQUIRE` 加三条 `CHECK`，一共 5 条，10 条断言里它占了 5 条。另外四个用例合起来也是 5 条，加上这 5 条就是开头那行汇总的 10 条。

## 标签把用例分组

咱们跑 `--list-tests`，它列出全部用例，名字后面跟着标签：

```text
All available test cases:
  join builds one string
      [join]
  add handles negative numbers
      [add]
  vector sizing
      [sections]
  floating point sums
      [float]
  add handles positive numbers
      [add]
5 test cases
```

5 个用例，四种标签：`[join]`、`[add]`、`[sections]`、`[float]`。两个 `add` 用例共用 `[add]`，其余各一个。咱们看列出来的顺序，它不是文件里的书写顺序，原因在末尾可复现那一段。

标签的位置在 `TEST_CASE` 的第二个参数，咱们对照 Catch2 文档看原句：

> The optional _tags_ argument is a quoted string containing one or more tags enclosed in square brackets

咱们把它翻过来：可选的 `tags` 参数是一个带引号的字符串，里面是一个或多个用方括号括起来的标签。一个用例挂几个标签，都写在同一对引号里，文档里 `TEST_CASE( "D", "[widget][gadget]" )` 就是挂两个。同一个可执行文件里，测试名加标签的组合要唯一。名字相同、标签不同可以共存，组合完全一样才会报重复。

标签名不区分大小写，标签里可以有空格，命令行上用引号包住就能传进去。咱们给用例起标签时不用纠结大小写。

咱们按标签跑，命令是 `./build/tests "[add]"`，输出：

```text
Filters: [add]
Randomness seeded to: 937334518
===============================================================================
All tests passed (3 assertions in 2 test cases)
```

咱们数下来，两个用例、三条断言。`[add]` 底下是 `add handles positive numbers` 和 `add handles negative numbers`，前者两条断言，后者一条，加起来 3 条。

::: warning 过滤参数要加引号
`[add]` 在 shell 里有通配符含义，方括号里是一个字符集。不加引号，shell 可能把它改写成匹配到的文件名，Catch2 收到的就不是 `[add]`。咱们把命令写成 `./build/tests "[add]"`，引号由 shell 吃掉，传进去的仍是方括号。
:::

咱们再看 CTest 那边，它看到的是另一层。接上一篇的 `catch_discover_tests`，构建时跑一遍测试程序，把每个 `TEST_CASE` 注册成一条 CTest 测试。`ctest -N` 只列不跑：

```text
Test project /tmp/catchbasic/build
  Test #1: add handles negative numbers
  Test #2: add handles positive numbers
  Test #3: floating point sums
  Test #4: join builds one string
  Test #5: vector sizing

Total Tests: 5
```

咱们数下来是 5 条，`vector sizing` 只注册了一条，虽然它一次运行要跑两遍。`SECTION` 不单独算测试，CTest 的粒度是 `TEST_CASE`。跑一遍：

```text
100% tests passed out of 5

Total Test time (real) =   0.01 sec
```

`100% tests passed out of 5`，五条全过。哪一条坏了，`ctest` 的编号和 `-N` 列出来的名字对得上，咱们不用回测试程序里翻。

咱们把分工说清楚：标签用来分组跑，CTest 的粒度是 `TEST_CASE`。标签是 Catch2 自己的命令行参数，CTest 那边按用例名逐条跑，两套东西各管一段。

## 浮点比较为什么换 Approx

浮点这个用例在示例里只有三行，咱们逐字看：

```cpp
TEST_CASE("floating point sums", "[float]") {
    CHECK(0.1 + 0.2 == Catch::Approx(0.3));
}
```

`Catch::Approx` 从 `catch_approx.hpp` 来，就是文件头那行 `#include <catch2/catch_approx.hpp>`。把 `Catch::Approx(0.3)` 换成裸的 `0.3`，同一次加法就过不去。Catch2 文档对 `Approx` 有一句提醒：新代码不建议用它，推荐浮点 matcher（框架提供的一类近似比较写法）。这一篇只借 `Approx` 认识近似比较，新代码按文档换成 matcher，具体写法归《高级技巧》按规划。咱们另写一份临时测试文件，编出 `float_tests`，下文叫它探针文件，两个用例各写一次 0.1 + 0.2，一个裸比，一个用 `Approx`。探针文件临时写，不进示例目录，内容是这样：

```cpp
#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

TEST_CASE("direct float compare", "[floatfail]") {
    CHECK(0.1 + 0.2 == 0.3);
}

TEST_CASE("approx float compare", "[floatok]") {
    CHECK(0.1 + 0.2 == Catch::Approx(0.3));
}
```

失败那段咱们看（通过的用例不打印，省略了）：

```terminal
$ ./build/float_tests
Randomness seeded to: 2281737707

float_tests is a Catch2 v3.16.1 host application.
Run with -? for options

-------------------------------------------------------------------------------
direct float compare
-------------------------------------------------------------------------------
/tmp/catchbasic/floatfail.cpp:4
...............................................................................

/tmp/catchbasic/floatfail.cpp:5: FAILED:
  CHECK( 0.1 + 0.2 == 0.3 )
with expansion:
  0.30000000000000004 == 0.29999999999999999

===============================================================================
test cases: 2 | 1 passed | 1 failed
assertions: 2 | 1 passed | 1 failed
```

咱们读 `with expansion` 那行：`0.30000000000000004 == 0.29999999999999999`。左边是 0.1 + 0.2 算出来的双精度值，右边是字面量 0.3 存进去的值，两个都不是数学上的 0.3。

咱们在 `/tmp` 里用 `%.17g` 打过一遍，两个值正好是相邻的两个双精度数，差在最低位。换成十六进制看，0.3 存成 `0x1.3333333333333p-2`，加出来的那个存成 `0x1.3333333333334p-2`。差的是最低位，落到十进制就是那一长串。

问题不在框架身上。咱们看三个数：0.1、0.2、0.3 在二进制浮点里都存不成精确值，加法把误差带过来，结果和字面量不相等，这是浮点本身的性质。换成别的框架、别的语言，这个差值都在。

两个数在双精度里恰好是同一个值的时候，`==` 照样成立，`Approx` 不是每条浮点比较非用不可。咱们按值怎么来的挑写法，算出来的值和字面量比，就用 `Approx`。

`Catch::Approx(0.3)` 把相等放宽成近似，同一次加法就过了。框架没有替咱们判断容差合不合理，它做的是把两边的实际值都打出来，让咱们看见差在哪。

咱们这一篇只走一次比较，容差怎么调、相对和绝对怎么选，`Approx` 文档里有，往后遇到再翻。

## 把测试组织起来

用例名写成一句话。`add handles positive numbers` 这样的名字，失败时不用回源码就知道哪条行为坏了。`test1`、`test2` 这样的名字也合法，失败的时候却得回源码里对是哪条。名字是自由的引号字符串，空格和大小写都随您，团队里定一个写法就够。

按被测单元分文件，跟分测试可执行文件是同一件事的两头。示例里 `add` 和 `join` 放在一个 `tests.cpp`，库本来就这么小，一个 `tests` 可执行文件装得下。工程大起来，咱们一个模块一个测试文件，按一组源文件编一个可执行文件，每个可执行文件各调一次 `catch_discover_tests`，CTest 里就多一组用例。

咱们本地调试时三条路够用：整跑不加参数，按标签跑，只跑某一个 `SECTION` 用 `-c` 指定名字。`-c` 这一项本篇没有实测，不给输出，用法照命令行文档。

标签按功能分组，不按文件分。`[add]`、`[join]`、`[float]` 各自能筛出一组，改了加法就跑 `./build/tests "[add]"`，其余的不跑。粒度按您改代码时想跑的范围定，跟文件目录不必一一对应。

本章后面按规划还有高级技巧、Mock 与测试隔离、覆盖率与嵌入式测试三篇，篇目咱们从[章首页][ch04-index]看。

## 关于输出可复现

用例执行顺序每次会变。Catch2 从 3.9.0 起默认用随机顺序，输出开头那行 `Randomness seeded to: 3610317970` 是这一次的种子，换一次运行就换一个数。所以 `-s` 的段落顺序、`--list-tests` 列出来的顺序都会浮动，您跑出来和这里排得不一样很正常。

不变的部分是这些数，咱们数一遍。断言数 10、用例数 5、`[add]` 筛出来 2 个用例 3 条断言、`ctest -N` 列 5 条、`ctest` 报 `100% tests passed out of 5`，这些都跟着源码走，不跟着种子走。

路径是当时的构建目录。`/tmp/catchbasic/tests.cpp` 是那一刻源码的位置，`/tmp/catchbasic/build` 是构建树，您那边是自己的目录。文件名和行号由源码决定，源码不动，`tests.cpp:21`、`tests.cpp:23` 这些行号就不动。

`ctest` 末尾那行 `Total Test time (real) = 0.01 sec` 也跟着机器和负载走。这 0.01 秒里进程启动占多少，咱们没有单独量，别拿它当性能数。

咱们把省掉的部分说出来。fail_tests 和 float_tests 两段失败输出，只省掉了 Catch2 在种子行和横幅之间的那行波浪线，其余逐字照录，用例名、断言原文、展开值、汇总行一行没动。SECTION 那段的 `-s` 摘录只贴到 `tests.cpp:30` 的 `CHECK`，其余用例的段落没有贴。

## 配套示例

咱们把示例目录过一遍。`code/examples/vol7/testing/catch2-basics/` 下四个文件加一份 README。`calc.h` 声明 `add` 和 `join` 两个函数，`calc.cpp` 各一行 `return a + b`，`tests.cpp` 就是这一篇逐字摘出来的测试文件，5 个用例覆盖加法、拼接、section 和浮点比较。

`CMakeLists.txt` 用 FetchContent 拉 Catch2 v3.16.1，编出 `tests`，链接 `Catch2::Catch2WithMain`，末尾接 `catch_discover_tests`。咱们看 README，里面有构建命令和三条看点，看点和这一篇讲的几个行为对得上。命令在下面：

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
ctest --test-dir build --output-on-failure
```

您想自己看一眼失败输出，把 `add handles positive numbers` 里的期望值从 5 改成 6，重编，再直接跑 `build/tests`，别经过 `ctest`。屏幕上会打出 `REQUIRE( add(2, 3) == 6 )` 和展开出来的 `5 == 6`，行号跟着 `tests.cpp` 走。

## 参考资料

咱们引到的原句都出自下面几页，链接指向 Catch2 仓库的 devel 分支文档。

- [Catch2 的断言文档][catch2-assertions]，`REQUIRE` 与 `CHECK` 的分工、失败后各自的行为出自这里。
- [Catch2 的测试用例与 SECTION 文档][catch2-test-cases]，`TEST_CASE` 的名字和标签参数、`SECTION` 的写法出自这里。
- [Catch2 的教程][catch2-tutorial]，每个 `SECTION` 都让 `TEST_CASE` 从开头执行，这句原文和示例在这一页。
- [Catch2 的命令行文档][catch2-command-line]，`--list-tests`、`-s`、`-c`、标签过滤和 3.9.0 起默认随机顺序都出自这里。
- [Catch2 的浮点比较文档][catch2-float]，`Approx` 与新代码的建议、浮点 matcher 的说明出自这里。
- [Catch2 仓库][catch2-repo]，v3.16.1 的标签和 CMake 接入的文件在这里。

[prev]: 01-framework-selection.md
[ch04-index]: index.md
[fetch-cpm]: ../chapter02-dependencies/02-fetchcontent-and-cpm.md
[catch2-assertions]: https://github.com/catchorg/Catch2/blob/devel/docs/assertions.md
[catch2-test-cases]: https://github.com/catchorg/Catch2/blob/devel/docs/test-cases-and-sections.md
[catch2-tutorial]: https://github.com/catchorg/Catch2/blob/devel/docs/tutorial.md
[catch2-command-line]: https://github.com/catchorg/Catch2/blob/devel/docs/command-line.md
[catch2-float]: https://github.com/catchorg/Catch2/blob/devel/docs/comparing-floating-point-numbers.md
[catch2-repo]: https://github.com/catchorg/Catch2
