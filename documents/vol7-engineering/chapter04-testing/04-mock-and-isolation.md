---
title: "Mock 与测试隔离"
description: "Report 的构造函数收一个 Clock 接口，同一份被测代码配两套测试：gMock 的 mock 预编程期望，Catch2 里手写 fake。MOCK_METHOD 与 EXPECT_CALL 怎么写，期望不满足时 gMock 报什么，mock 与 fake 怎么挑，输出全部来自实测"
chapter: 7
order: 4
tags:
  - host
  - cpp-modern
  - advanced
  - 实战
difficulty: advanced
platform: host
cpp_standard: [20]
reading_time_minutes: 20
prerequisites:
  - "vol7 ch04 03: 高级技巧"
  - "vol7 ch04 02: Catch2 入门"
  - "vol7 ch02 02: FetchContent 与 CPM.cmake"
related:
  - "高级技巧"
  - "Catch2 入门"
  - "Modern CMake 项目结构：目录怎么摆，CMakeLists 怎么分"
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# Mock 与测试隔离

上一篇[《高级技巧》][prev]把 matcher、生成器、fixture、BDD 各走了一遍，`add` 和 `join` 也还是纯函数：输入定了，输出就定，测试想怎么写都稳。真实的类不总这么配合。这一篇咱们立的对象叫 `Report`，它有一个 `stamp()`，把当前时间拼进一个字符串。时间从哪来，成了测试绕不开的问题。

直接调系统时钟，测试每跑一次结果就变一次，断言里写死的期望值跟着作废。咱们想让 `stamp()` 停在指定的那一刻被测，系统时钟也不接受指挥。

给 `stamp()` 写断言，咱们总不能把所有时刻都写进去。写死一个时刻，测试就只能在那一刻是对的，放宽成只查前缀 `"at "`，检查又松得查不出问题。两头都不舒服，原因在被测代码自己管着“现在几点”，测试插不上手。

出路是把时间来源抽成一个接口，测试往里塞一个自己说了算的对象。这件事叫测试隔离，咱们把它说开：把被测代码和它依赖的外界分开，测试只管被测代码自己的行为。顶替依赖的对象有个统称，叫测试替身。替身的做法有两大类，各有名字，定义都写在 gMock 的文档里。预编程了期望，由框架检查调用的，叫 mock。带着能干活的实现，只是走了捷径的，叫 fake。这一篇两套测试各走一家，同一份被测代码，mock 和 fake 各测一遍。

示例在 `code/examples/vol7/testing/mock-isolation/` 下，一共七个文件。`clock.h` 是接口，`report.h` 和 `report.cpp` 是被测代码，`gmock_tests.cpp` 和 `catch2_tests.cpp` 是两套测试，剩下的 CMakeLists.txt 负责编和注册，README.md 里是构建命令和看点。这一篇贴的代码从示例里逐字摘出来，您对照目录就能核，命令和输出照录，路径和种子这类会变的东西在末尾统一说。

读完这一篇，您能把一个具体的依赖抽成接口，分得清 mock 和 fake 各是什么、各自适合什么场合，会写 `MOCK_METHOD` 和 `EXPECT_CALL`，也见过期望不满足时 gMock 给出的失败输出。

## Report 要知道现在几点

咱们把问题摆开。`add` 和 `join` 不看外面的世界，参数进来，结果出去，中间没有一步要问别人。`stamp()` 不一样，它得知道现在几点，而“现在几点”的答案每时每刻都在变。同一个被测函数，一个的输入只有参数，另一个的输入里还藏着外面的世界，测试的办法就得跟着变。

这也是纯函数好测的原因。`add` 和 `join` 的世界里没有别人，直接调、直接比，替身和接口统统用不上。依赖一出现，测试的方式就得升级，咱们这一篇做的就是这次升级。

假设 `stamp()` 直接去问系统时钟，测试管不着它问回来的是什么。十点整跑，断言对着十点整的值写。下午三点再跑，同一个断言就错了。想让 `stamp()` 停在咱们指定的那一刻被测，路也没有：系统时钟不接受指令，咱们让它停它也不停。

测试隔离就是给这类场面准备的，咱们分两步走：把依赖抽成接口，被测代码只认接口。测试的时候再塞一个能控制的对象进去，接口后面站谁，由测试说了算，站进去的那个对象就是测试替身。替身里 mock 和 fake 的分工，等各自的段落再展开，眼下有一件事是定的：不管哪种替身，被测代码自己一行都不用改，它照旧只认接口。

载体的四个类，咱们在这里认个脸。`Clock` 是接口，只有纯虚的 `now()`。`Report` 是被测代码，构造函数收一个 `const Clock&`，`stamp()` 用它拼字符串。后两个替身类往下看。

两套测试各造一个替身类，一个 `MockClock`，一个 `FixedClock`，都在各自的测试文件里。被测代码占 `report.h` 和 `report.cpp` 两份文件，咱们一份一份看。

## 把依赖抽成接口

`clock.h` 一共七行，咱们整份贴出来：

```cpp
#pragma once

class Clock {
  public:
    virtual ~Clock() = default;
    virtual int now() const = 0;
};
```

接口里只有一个函数，咱们挨个看。`now()` 末尾的 `= 0` 把它声明成纯虚函数，意思是接口本身不给实现，每个继承 `Clock` 的类都得自己回答“现在几点”。函数标了 `const`，回答这个问题不需要改自己的状态。析构写成虚函数，`= default` 让编译器生成默认版本，这是接口类的常规写法，将来通过接口的指针删对象时，析构才能落到真正的类型上。

`Clock` 是抽象类型，纯虚函数没有实现，它本身就造不出对象来，接口后面站的永远是某个实现类。`Report` 存引用而不存值，也和这件事对得上：抽象类型没法按值拿，咱们要接的是“某个实现”，引用正好办到，不拷贝，也不拥有。

接口只有 `now()` 一个方法，不是咱们偷懒。替身的成本跟接口大小成正比，接口越小，替身越好写。到后面挑 mock 还是 fake 的时候，咱们还会回到这个尺度。

接口也不是一成不变的。明天 `stamp()` 要连日期一起拼，咱们就在 `Clock` 里加一个方法，两个替身各补一行实现，`Report` 的构造函数不用动。改动的代价集中在替身那边，被测代码一行不动，这是抽接口换来的自由。

`report.h` 和 `report.cpp` 是被测代码，咱们也整份贴：

```cpp
#pragma once

#include <string>

#include "clock.h"

class Report {
  public:
    explicit Report(const Clock& clock) : clock_(clock) {}
    std::string stamp() const;

  private:
    const Clock& clock_;
};
```

```cpp
#include "report.h"

std::string Report::stamp() const {
    return "at " + std::to_string(clock_.now());
}
```

两个头文件的 include 链咱们也顺一眼。`clock.h` 开头的 `#pragma once` 防止同一份头文件被重复展开。`report.h` include 了 `clock.h`，因为成员 `clock_` 和构造函数的参数都要用 `Clock` 这个类型，定义要到位。`report.cpp` include `report.h`，`stamp()` 的实现就一行。

咱们读构造函数那一行。参数是 `const Clock&`，一个常量引用，`Report` 把它存进成员 `clock_`。存的是引用不是拷贝，`Report` 手里没有 `Clock`，只是指着一个 `Clock` 看。`explicit` 挡住隐式转换，写 `Report report(clock)` 才建得出来。

`stamp()` 干的事一行就说完：`clock_.now()` 问时间，`std::to_string` 把它变成字符串，拼到 `"at "` 后面返回。咱们要注意它问的方式：`clock_` 的静态类型是 `Clock`，`Report` 只认识接口上那个 `now()`，至于此刻接口后面站着的是系统时钟还是别的什么，`stamp()` 不知道，也不需要知道。测试塞什么实现进来，它就用什么。

这就是后面两套测试共同的前提。把依赖从外面递进来的写法有个名字，叫依赖注入，听起来像个框架功能，其实一个引用参数就办完了：构造函数收接口，成员存引用，完事。咱们不引基类指针，不建注册机制，也不写配置文件，C++ 的引用把这个活干完了。

::: warning 引用的寿命要管住
`Report` 的成员是 `const Clock&`，它不延长任何人的寿命，替身得活得比它长。咱们两套测试的排法都一样：替身对象建在 `Report` 前面，出用例时按声明的逆序销毁，`report` 走在前头，`clock` 还在，顺序天然安全。

要是替身在别的函数里建，函数一返回它就没了，`Report` 手里的引用指向一个不在的对象，再调 `stamp()` 就是未定义行为。咱们把替身和被测对象写在同一个作用域里，是最省心的排法。
:::

## mock：gMock 怎么用

两套测试里，mock 那套用 GoogleTest。咱们翻 gMock 的入门文档，它给 mock 对象下的定义是这样的：

> A **mock object** implements the same interface as a real object (so it can be used as one), but lets you specify at run time how it will be used and what it should do (which methods will be called? in which order? how many times? with what arguments? what will they return? etc).

翻过来：mock 对象和真实对象实现同一个接口，所以能当真实对象用，但咱们可以在运行时规定它会怎么被用、该做什么：哪些方法会被调，按什么顺序，调几次，带什么参数，返回什么。这段定义把 mock 的本事列全了，咱们这一篇取其中两样：规定一次调用的返回，规定调用要来几次。

咱们把 gMock 和 GoogleTest 的关系也交代一句。同一份文档说，gMock 是一个造 mock 类、用 mock 类的库，写文档的人还补了一句，管它叫框架是为了听着气派。它和 GoogleTest 在同一个仓库里，示例拉的 v1.18.0 一份就把两样都带下来，链接目标 `GTest::gmock_main` 也在其中。FetchContent 的声明和版本固定，[《FetchContent 与 CPM.cmake》][fetch-cpm] 讲过。GoogleTest 的接入，[《测试框架选型》][ch04-01]走过一遍，这一篇不再重贴。

`gmock_tests.cpp` 就是 mock 那套测试，咱们整份贴出来：

```cpp
#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include "report.h"

class MockClock : public Clock {
  public:
    MOCK_METHOD(int, now, (), (const, override));
};

TEST(ReportTest, UsesClock) {
    MockClock clock;
    EXPECT_CALL(clock, now()).WillOnce(testing::Return(42));
    Report report(clock);
    EXPECT_EQ(report.stamp(), "at 42");
}
```

咱们从 `MockClock` 读起。它继承 `Clock`，类体里只有一行宏。`MOCK_METHOD` 替咱们把 `now()` 的实现生成出来：调用会被记下来，返回值按期望给，咱们不用写一行实现。宏收三或四个参数，示例用的是四个：返回类型 `int`，方法名 `now`，参数表 `()`，末尾一组括号里收限定符 `const, override`。接口里的 `now()` 是 `const`，mock 出来的实现也标 `const`，`override` 标明它覆盖基类的虚函数。没有限定符可写的时候，末尾那组括号整个省掉，宏就是三个参数。

42 这个数没有特别的意思，它是测试自己挑的。接口说 `now()` 返回 `int`，那替身返回哪个 `int` 都合法，咱们挑了好认的 42，断言里就有 `"at 42"`，一眼对上号。换一个数也行，期望和断言一起改就是。

两个头文件和链接目标的关系咱们也摆一下。`#include <gmock/gmock.h>` 给 `MOCK_METHOD` 和 `EXPECT_CALL`，`#include <gtest/gtest.h>` 给 `TEST` 和 `EXPECT_EQ`，两个都少不了。链接用的是 `GTest::gmock_main`，它带的 `main` 会把 gMock 一起初始化，用例文件里照样不写 `main`。

`EXPECT_CALL` 那一行立期望。宏收两个参数这件事，文档写得很直接，咱们看原句：

> The macro has two arguments: first the mock object, and then the method and its arguments.

头一个参数是 mock 对象，然后是方法和它的参数，示例里就是 `clock` 和 `now()`。后面接的 `.WillOnce(testing::Return(42))` 规定这一次调用返回 42，`testing::Return` 是 gMock 的动作，42 就是它带回去的值。文档还给了一般形式：`EXPECT_CALL(mock_object, method(matchers))` 后面可以接 `.Times(cardinality)` 定次数，接 `.WillOnce(action)` 定一次调用，接 `.WillRepeatedly(action)` 定其余调用。咱们这一篇用到 `WillOnce`，`Times` 到下一节出场。参数表的位置还能写更细的匹配条件，本篇的 `now()` 没有参数，括号里空着，细的写法不展开。

顺序上还有一条硬规定，同一份文档专门提醒过，两句原句咱们并排放这里：

> **Important note:** gMock requires expectations to be set **before** the mock functions are called, otherwise the behavior is **undefined**.
>
> This means `EXPECT_CALL()` should be read as expecting that a call will occur *in the future*, not that a call has occurred.

期望必须设在 mock 函数被调用之前，否则行为未定义，这是咱们立期望时要守的顺序。`EXPECT_CALL()` 要读成“预期将来会发生一次调用”，而不是“刚才发生过一次调用”。示例的用例体顺着这个顺序走，咱们从上往下念：立期望，造 `Report`，调 `stamp()`，查结果。真正要紧的是期望立在 `stamp()` 执行之前，示例把它放在构造前面。

咱们再认一遍用例末尾的断言。`EXPECT_EQ(report.stamp(), "at 42")` 是普通的 GoogleTest 断言，跟[《测试框架选型》][ch04-01]里的 `EXPECT_EQ(add(2, 3), 5)` 一个用法。mock 按期望返回 42，`stamp()` 拼出 `"at 42"`，两边相等，用例就过。`TEST(ReportTest, UsesClock)` 的两个参数拼成用例名，也是那一篇讲过的。

`testing::Return(42)` 里那个 `testing` 是 gMock 的命名空间，动作类的东西都住在里面。示例写的是全名，没有用 `using` 打开命名空间，读起来多几个字，全局的名字空间保持干净，咱们照这个写法来。

咱们编好以后跑一遍，用例段和末尾的汇总是这样：

```text
[----------] 1 test from ReportTest
[ RUN      ] ReportTest.UsesClock
[       OK ] ReportTest.UsesClock (0 ms)
[----------] 1 test from ReportTest (0 ms total)

[----------] Global test environment tear-down
[==========] 1 test from 1 test suite ran. (0 ms total)
[  PASSED  ] 1 test.
```

一条用例，一条断言，`PASSED`。mock 在这里只干了一件事，`stamp()` 问时间的时候，它按约定答了 42。咱们跟着调用把期望走一遍：`stamp()` 里的 `clock_.now()` 发出调用，gMock 拿它去配用例开头立的期望，配上就执行 `WillOnce` 的动作，42 这样返回。用例收尾，gMock 核对次数，要求一次，实际一次，对上了，上面那段输出就是核对的结果。

输出的骨架咱们也认一下。`[----------]` 开头的行报分组和耗时，`[ RUN      ]` 开始一个用例，`[       OK ]` 说它过了，末尾的 `[  PASSED  ]` 是汇总。《测试框架选型》的失败段里见过这套格式的前半，这里是成功的样子。

`MockClock` 造在用例体里面，用例结束它就销毁，核对跟着完成。下一个用例造自己的替身，各管各的期望，互不沾染。替身写进用例体而不是放在外面，咱们看重的就是这一点：期望跟着用例生，跟着用例死，不会漏到别的用例里去。

## 期望不满足时

mock 查的除了返回值，还有调用次数。次数怎么进期望，咱们做个实验：把期望改成要求两次，`EXPECT_CALL` 后面接 `.Times(2)`，规定 `now()` 要来两次，用例里 `stamp()` 还是只调一次。实验写在一份临时文件 `gmock_fail.cpp` 里，用例另起名叫 `ExpectsTwoCalls`，没有进示例目录，编出来直接跑，gMock 报了一长串，咱们整段贴出来：

```text
Running main() from gmock_main.cc
[==========] Running 1 test from 1 test suite.
[----------] Global test environment set-up.
[----------] 1 test from ReportTest
[ RUN      ] ReportTest.ExpectsTwoCalls
/tmp/mockdemo/gmock_fail.cpp:13: Failure
Actual function call count doesn't match EXPECT_CALL(clock, now())...
         Expected: to be called twice
           Actual: called once - unsatisfied and active

[  FAILED  ] ReportTest.ExpectsTwoCalls (0 ms)
[----------] 1 test from ReportTest (0 ms total)

[----------] Global test environment tear-down
[==========] 1 test from 1 test suite ran. (0 ms total)
[  PASSED  ] 0 tests.
[  FAILED  ] 1 test, listed below:
[  FAILED  ] ReportTest.ExpectsTwoCalls

 1 FAILED TEST
```

咱们逐行读。第一行说 `main` 来自 gmock_main，链接 `GTest::gmock_main` 的效果在这一行看得见。`[ RUN      ]` 下面跟着的就是失败本体：文件和行号指到临时文件的第 13 行，接着一行 `Actual function call count doesn't match EXPECT_CALL(clock, now())...` 把对不上的期望点了出来。

再下面两行把数目摆开。`Expected: to be called twice` 是期望，要求两次。`Actual: called once` 是实际，来了一次。末尾的 `unsatisfied and active` 说的是期望的状态，没满足，还在生效。用例收尾时，gMock 把没满足的期望翻出来核对，失败报在这一段里。咱们再看末尾的汇总，`[  PASSED  ] 0 tests.` 和 `[  FAILED  ] 1 test`，最后列出的失败用例名 `ReportTest.ExpectsTwoCalls`，跟临时文件里 `TEST` 宏的两个参数对得上。

失败信息里没有返回值。`stamp()` 拼出来的串是什么，输出一个字没提，报的全是调用：期望的次数和实际的次数对不上。[《测试框架选型》][ch04-01]里 GoogleTest 的失败打印的是表达式两边，值对不对一眼可见。mock 的失败打印的是次数，调用有没有按约定发生，一眼可见。gMock 的文档里有一句正对着这件事，咱们看原句：

> a mock allows you to check the *interaction* between itself and code that uses it.

mock 让咱们检查的，是它和使用它的代码之间的交互。调用次数是交互的一部分，次数也是期望的一部分：`WillOnce` 不写次数，它自己就带着一次的意思，`.Times(2)` 把次数明说出来，少一次就不算满足。往后读到 mock 的失败信息，方向就有了：查的是调用有没有按约定发生，返回值排在后面。

实验做完，咱们把临时文件删掉就行，示例没有动。真要修这个失败，路有两条：把期望改回一次，或者让用例真的调两次。哪条对，看 `Report` 该有的行为。`stamp()` 本来就只该问一次时间，错的是期望。它要是该问两次，错的就是被测代码。期望把“该几次”写成了明话，咱们修的时候对着明话修。

这样的失败哪天真发生在您自己的工程里，跑 ctest 时带上 `--output-on-failure`，[《测试框架选型》][ch04-01]讲过，ctest 会把失败用例的原样输出贴在自己的结果行后面，gMock 那段期望报告就在中间，不用回到测试程序单独跑一遍。

两份输出并排一看，形状也立得住。通过时 `[  PASSED  ] 1 test.`，失败时 `[  PASSED  ] 0 tests.` 加 `[  FAILED  ] 1 test`，末尾再多一段失败用例清单。咱们以后扫 gMock 的输出，从 `PASSED` 和 `FAILED` 两个字定调，细节再往中间读。

## fake：手写一个也行

另一套测试不请框架帮忙，替身咱们自己写。这类替身叫 fake，gMock 的文档给它的定义是：

> **Fake** objects have working implementations, but usually take some shortcut (perhaps to make the operations less expensive), which makes them not suitable for production. An in-memory file system would be an example of a fake.

翻过来：fake 带着能干活的实现，只是通常走了些捷径，比如把操作做得便宜些，所以不适合放进生产代码，内存文件系统就是一个例子。那个例子咱们展开一下：文件系统的读写都是真的，只是文件放在内存里，不碰磁盘，快得多也简单得多，代价是断电就没，生产环境用不得。拿这个定义套咱们的场景：系统时钟是真的实现，可测试要的只是一个自己说了算的数，那就写一个走捷径的时钟。`catch2_tests.cpp` 整份贴出来：

```cpp
#include <catch2/catch_test_macros.hpp>

#include "report.h"

class FixedClock : public Clock {
  public:
    explicit FixedClock(int value) : value_(value) {}
    int now() const override { return value_; }

  private:
    int value_;
};

TEST_CASE("report uses the injected clock", "[report]") {
    FixedClock clock(42);
    Report report(clock);
    REQUIRE(report.stamp() == "at 42");
}
```

`FixedClock` 是一个普通的小类，咱们念一遍：构造函数收一个整数存进 `value_`，`now()` 把它返回，一行实现写在类体里。没有宏，没有期望，也不需要链接任何 mock 库。用例这边是 Catch2 的常规写法，[《Catch2 入门》][ch04-02]讲过：`TEST_CASE` 起用例，第二个字符串挂标签，`REQUIRE` 查断言。`FixedClock clock(42)` 把 42 递进去，`REQUIRE(report.stamp() == "at 42")` 查的就是那个 42 经 `stamp()` 拼出来的串。

咱们编出来跑一遍，输出是这样的：

```text
Randomness seeded to: 3526931393
===============================================================================
All tests passed (1 assertion in 1 test case)
```

一条断言，一条用例，过了。开头那行随机种子是 Catch2 每次运行都带的，咱们在[《Catch2 入门》][ch04-02]讲过它的来历，这一篇不用管它。

咱们把两套测试摆在一起，差别就清楚了。`MockClock` 的类体一行宏，`FixedClock` 要自己写构造函数、成员和实现，多几行，多出来的几行全是普通 C++，读它不需要懂任何宏。查的东西也不一样。mock 那套立了期望，调用次数不对它会报。fake 这套只有一条普通断言，`now()` 被调几次它不知道，想知道就得自己在类里加计数成员。这个例子要的只是一个固定的数，fake 几行就够。哪天要查 `now()` 被调的次数和顺序，mock 的期望才是顺手的工具。

想在 fake 上查次数，路也是通的：类里加一个计数成员，`now()` 里自增，用例末尾查它的值。这是把交互检查自己动手写一遍，期望一多，工作量就追上 gMock 白送的那部分了。咱们这个例子用不上计数，提一句是给您一个量级的参照。

fake 的住处咱们也交代一下：它住在测试文件里，不进生产代码。咱们看 `FixedClock` 的全部家当：一个构造函数加一个整数成员，出了测试就没人用它。内存文件系统那样的 fake 能干真活，也只在测试里干。fake 是替身里走捷径的那一类。

Catch2 这边还有一层现实要交代：它自己不带 mock 库，官方也没有给 gMock 出绑定。想在 Catch2 的用例里替依赖，手写一个类是最直接的路，本篇的 `FixedClock` 就是这么来的。两套测试各链各的 main，互不掺和，示例的 CMakeLists 咱们分两段看。

CMakeLists 的头部四行，咱们看一眼，工程和测试清单都立在这里：

```cmake
cmake_minimum_required(VERSION 3.20)
project(mock_isolation CXX)
enable_testing()
set(CMAKE_CXX_STANDARD 20)
```

`enable_testing()` 让构建树带上测试清单，缺了它 ctest 会说没有测试可跑，位置和作用的细节[《测试框架选型》][ch04-01]讲过。`CMAKE_CXX_STANDARD` 咱们定成 20，本篇用到的 `override`、`= default` 都是早有的特性，这个标准编起来没有障碍。注册段是下面这些：

```cmake
add_library(report report.cpp)
target_include_directories(report PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})

add_executable(gmock_tests gmock_tests.cpp)
target_link_libraries(gmock_tests PRIVATE report GTest::gmock_main)

add_executable(catch2_tests catch2_tests.cpp)
target_link_libraries(catch2_tests PRIVATE report Catch2::Catch2WithMain)
list(APPEND CMAKE_MODULE_PATH ${catch2_SOURCE_DIR}/extras)
include(Catch)
include(GoogleTest)
gtest_discover_tests(gmock_tests)
catch_discover_tests(catch2_tests)
```

`report` 库把被测代码编进去，include 目录设成 `PUBLIC`，两个测试可执行文件链它就能找到 `clock.h` 和 `report.h`，咱们把这几行的分工认一遍。`gmock_tests` 链 `GTest::gmock_main`，`catch2_tests` 链 `Catch2::Catch2WithMain`，两边各拿各的 `main`，用例文件里都不用写入口。两个发现函数把用例注册进 CTest，各自怎么发现，[《测试框架选型》][ch04-01]讲过，这里不重复。FetchContent 拉取的那一段按第 2 章的写法，版本固定在 `GIT_TAG` 里，GoogleTest 是 v1.18.0，Catch2 是 v3.16.1。咱们拿 `ctest -N` 只列不跑：

```terminal
$ ctest -N
Test project /tmp/mockdemo/build
  Test #1: ReportTest.UsesClock
  Test #2: report uses the injected clock

Total Tests: 2
```

咱们再实跑一遍，看汇总：

```terminal
$ ctest
100% tests passed out of 2

Total Test time (real) =   0.01 sec
```

两条测试列在一起：一条 mock 用例，一条 fake 用例，咱们看到它们各自独立，谁也不依赖谁。两段摘录来自 `ctest -N` 和 `ctest` 两次运行，实跑时两条测试的名字前面同样带 `Test #1`、`Test #2` 的进度行。

名字咱们再对一遍。CTest 里的 `ReportTest.UsesClock` 由 `TEST` 宏的两个参数拼出，`report uses the injected clock` 是 `TEST_CASE` 里那个字符串，注册进来的就是测试文件里写的名字，《测试框架选型》里也是这个对法。

## 怎么挑

mock 和 fake 都立住了，挑法咱们按手上的情况给：

| 手上的情况 | 用哪样 | 为什么 |
| --- | --- | --- |
| 要查交互：调没调、调几次、什么顺序 | mock | 期望写的就是调用本身，次数不对它会报 |
| 只要一个自己说了算的返回值 | fake | 几行实现就够，断言还是普通写法 |
| 接口小，实现几行写得完 | fake | 类短，用例也短，没有宏要学 |
| 接口大，期望复杂 | gMock | 次数、参数这些期望由框架接管，手写替身得自己拿成员记录 |

咱们把表里的理由说开。交互是 mock 的本行，定义里那串问句，哪些方法、什么顺序、几次、什么参数，全是交互的事，gMock 把它们做成期望，不满足就报。fake 的本行是给一个能干活的实现，咱们这个例子要的就是一个数，`FixedClock` 写完不过几行，断言读起来还是普通的 `REQUIRE`。接口的大小掂量的是维护成本：`Clock` 只有一个方法，手写实现不费事，接口要是十几个方法，每个替身都手写一遍，gMock 的宏就省力了。

也有共同的底。两套测试站在同一个前提上：依赖抽成了接口。`Clock` 不抽出来，`MockClock` 和 `FixedClock` 都没地方插，`Report` 的构造函数收的是 `const Clock&`，替身才递得进去。咱们把抽接口这一步做在前头，后面想换 mock、换 fake、换回真实现，被测代码一行不用动。

依赖也不止时间一种。网络请求、数据库连接、随机数发生器，都能照同一个路子抽接口，把“问外界”的那一步收进去。比如给随机数抽一个 `next()`，fake 给定值，mock 查调用，路子和 `Clock` 一致。咱们这里是拿时间做例子，路子本身不带场景限制。

拿假想的场面演一遍也行。假如 `Report` 明天多了详细模式，一次 `stamp()` 里要问两次时间，mock 那套把期望改成 `.Times(2)` 就接着用，正是前面实验里的写法。fake 这边 42 就不够了，得另想一个能区分两次调用的办法。场面一变，两边的成本就看得见，咱们按场面挑，不按名字挑。

挑的时候咱们不判 mock 和 fake 谁对谁错，两样都是正经写法，社区里都常见，按手上的活挑就行。这一篇只走了 `MOCK_METHOD` 加 `EXPECT_CALL` 的基本用法，gMock 还有更大一片进阶写法咱们没有展开，需要的时候翻文档。

本章还剩最后一篇《覆盖率与嵌入式测试》（按规划，篇目从[章首页][ch04-index]看）。到这一篇为止，咱们把写测试的路子立住了：框架怎么挑，用例怎么写，进阶写法怎么铺，依赖怎么隔开。

## 关于输出可复现

会变的东西跟着运行走。Catch2 输出开头那行种子 `Randomness seeded to: 3526931393`，换一次运行换一个数，用例顺序也可能跟着变，[《Catch2 入门》][ch04-02]讲过缘由。路径都是当时的：`/tmp/mockdemo` 是当时放工程和临时实验的目录，构建树在它下面的 `build/` 里，前面 `Test project /tmp/mockdemo/build` 那行指的就是它，`/tmp/mockdemo/gmock_fail.cpp` 是失败实验的文件位置，您跑起来是您自己的路径。`(0 ms)` 和 `Total Test time (real) =   0.01 sec` 跟机器和负载走，别拿它当性能数。

不变的是这些：gmock 通过时的用例数 1，GoogleTest 不打印断言数。失败输出里 `Expected: to be called twice` 和 `Actual: called once - unsatisfied and active` 两行文字，源码不动它们就不动。Catch2 的 `1 assertion in 1 test case`。ctest 的 2 条和 `100% tests passed out of 2`。行号由源码决定，示例文件不动，行号就不动。失败实验的临时文件咱们没有留档，第 13 行跟着您自己写的文件走。

还有两处小字咱们点一下，省得误读。gmock 两段输出里的 `(0 ms)` 是用例耗时，四舍五入到毫秒，多数时候就是 0。ctest 的 `Total Test time` 把几次进程启动都算在内，机器一慢它就长。gMock 的输出没有随机种子，Catch2 的有，两家的输出格式各是各的。

## 配套示例

示例在 `code/examples/vol7/testing/mock-isolation/` 下，咱们按文件过一遍。`clock.h` 是 `Clock` 接口，纯虚的 `now()` 加虚析构。`report.h` 和 `report.cpp` 是被测代码，构造函数收 `const Clock&`，`stamp()` 拼字符串。`gmock_tests.cpp` 用 `MOCK_METHOD` 造 `MockClock`，`EXPECT_CALL` 立期望，查 `stamp()` 拼出 `"at 42"`。`catch2_tests.cpp` 手写 `FixedClock`，同样返回 42，`REQUIRE` 查结果。`CMakeLists.txt` 用 FetchContent 拉 GoogleTest v1.18.0 和 Catch2 v3.16.1，编一个 `report` 库、两个测试可执行文件。README.md 里有构建命令和四条看点，看点跟这一篇讲的几个行为对得上。文件和正文也对得上：接口与被测代码在前两节，mock 的测试文件跟着 mock 的两节讲，fake 的跟着 fake 的讲，CMake 的两段在 fake 一节里贴过。

构建命令咱们从 README 里取：

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
ctest --test-dir build --output-on-failure
```

第一次 configure 要联网克隆两个框架，[《测试框架选型》][ch04-01]讲过这一趟。您想直接看两个测试程序的输出，README 里也给了：`./build/gmock_tests` 和 `./build/catch2_tests`。想自己看一眼 mock 的失败，把 `gmock_tests.cpp` 里的期望改成 `.Times(2).WillRepeatedly(testing::Return(42))`，用例里 `stamp()` 还是只调一次，重编，直接跑 `build/gmock_tests`，别经过 ctest，屏幕上就是前面那段 `Expected: to be called twice`。

## 参考资料

- [gMock for Dummies][gmock-dummies]，mock 与 fake 的定义、期望设在调用之前的提醒、`EXPECT_CALL` 的两个参数出自这里。
- [gMock Cookbook][gmock-cookbook]，`MOCK_METHOD` 三或四个参数、第四个收限定符出自这里。
- [googletest 仓库][gtest-repo]，示例固定的 v1.18.0 标签在这里，gMock 与 GoogleTest 同仓库分发，`GTest::gmock_main` 目标由这一份提供。

[prev]: 03-catch2-advanced.md
[ch04-index]: index.md
[ch04-01]: 01-framework-selection.md
[ch04-02]: 02-catch2-basics.md
[fetch-cpm]: ../chapter02-dependencies/02-fetchcontent-and-cpm.md
[gmock-dummies]: https://github.com/google/googletest/blob/main/docs/gmock_for_dummies.md
[gmock-cookbook]: https://github.com/google/googletest/blob/main/docs/gmock_cook_book.md
[gtest-repo]: https://github.com/google/googletest
