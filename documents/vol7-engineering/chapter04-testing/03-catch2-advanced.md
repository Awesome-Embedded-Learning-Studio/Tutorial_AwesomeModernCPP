---
title: "高级技巧"
description: "同一个 add/join 小库，把四种进阶写法各走一遍：matcher 断言复杂性质、生成器让一组断言跑多组输入、fixture 给每个用例一份状态、BDD 宏写成给人读的场景。6 个用例、10 条断言的实测，ctest 的 6 条，-s 里重复的生成器段落都在里面"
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
  - "vol7 ch04 02: Catch2 入门"
  - "vol7 ch04 01: 测试框架选型"
  - "vol7 ch02 02: FetchContent 与 CPM.cmake"
related:
  - "Catch2 入门"
  - "测试框架选型"
  - "Modern CMake 项目结构：目录怎么摆，CMakeLists 怎么分"
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 高级技巧

上一篇[《Catch2 入门》][prev]把 `TEST_CASE`、`REQUIRE`、`CHECK`、`SECTION` 和标签各走了一遍，浮点比较拿 `Approx` 顶着。用例写得出来，读起来也顺，咱们日常的检查够用了。

载体还是那个 `add`/`join` 小库，`add` 把两个整数相加，`join` 把两个字符串接起来。示例在 `code/examples/vol7/testing/catch2-advanced/`，6 个用例，咱们跑完拿到的是 `All tests passed (10 assertions in 6 test cases)`。这一篇贴的代码从示例里逐字摘出来，命令和输出照录，路径和种子这类会变的东西在末尾统一说。

## 基础写法够用，碰到四类场合就得换写法

麻烦出在断言的对象变复杂的时候。`join` 拼出来的 `"helloworld"`，咱们要断言的是“它以 `hello` 开头”。写成 `s.substr(0, 5) == "hello"` 也能过，可这句断言里没有“开头”两个字，咱们得读懂 `substr(0, 5)` 切的是哪一段，才知道它在查什么。断言想说的性质藏在表达式里，没有直接写出来。

输入一多，同一组断言就要重复。`1`、`2`、`3` 三个值各跑一遍，把用例复制三份、改三个常量，断言体也重复三份。咱们想给这组断言补一条，三处都得动。

准备代码变长、几个用例还要共用一份，`SECTION` 也开始不顺手。它共享的是用例开头那段准备代码，状态变量是局部变量，换一个 `TEST_CASE` 就够不着。咱们想把准备代码和几个辅助函数放到一处，`SECTION` 里没有地方放它。

还有一种场合是用例的读者变了。读它的人不写 C++，要的是“给两个词，拼起来，结果连在一起”这样的场景。咱们从 `TEST_CASE` 里也能读出来，只是得自己在脑子里把步骤拼回去。

四种场合各有一样对应的写法：matcher 管复杂性质，生成器管输入表，fixture（测试夹具）管带状态的 setup，BDD 宏（行为驱动开发）管给人读的场景。四样都装在同一个 `add`/`join` 上，咱们一样一样走。

## matcher：把“哪里不满足”写出来

回到开头那个麻烦。咱们要断言 `"helloworld"` 以 `hello` 开头，不想再靠 `substr` 切一段来比。换一条路，让性质写进断言的输出。示例里没有现成的失败用例，咱们另写一个只放一条断言的小程序 `fail_matcher`，`s` 是 `"hello"`，要求它 `StartsWith("world")`，跑出来是这样（省掉了横幅上面那行波浪线）：

```terminal
$ ./build/fail_matcher
Randomness seeded to: 2610880304

fail_matcher is a Catch2 v3.16.1 host application.
Run with -? for options

-------------------------------------------------------------------------------
matcher failure shows values
-------------------------------------------------------------------------------
/tmp/catchadv/fail_matcher.cpp:6
...............................................................................

/tmp/catchadv/fail_matcher.cpp:8: FAILED:
  REQUIRE_THAT( s, Catch::Matchers::StartsWith("world") )
with expansion:
  "hello" starts with: "world"

===============================================================================
test cases: 1 | 1 failed
assertions: 1 | 1 failed
```

咱们读 `with expansion` 那行：左边 `"hello"` 是实际值，右边 `"world"` 是要求它开头的串，中间 `starts with` 是 matcher 自己的描述。一行把性质、实际值和要求都写在同一句里。

同一个断言写成代码是这样：`REQUIRE_THAT(s, Catch::Matchers::StartsWith("world"))`。`REQUIRE_THAT` 的两个参数，手册在这一段写得很直接，咱们核对原话：

> Matchers are most commonly used in tandem with the `REQUIRE_THAT` or `CHECK_THAT` macros. The `REQUIRE_THAT` macro takes two arguments, the first one is the input (object/value) to test, the second argument is the matcher itself.

第一个参数是被测的值，第二个参数是 matcher 本身。matcher 是一个能回答“这个值满不满足某条性质”的对象，相等也能写成 matcher，复杂的性质才显出它的用处。咱们再往上翻一句，手册给 matcher 定了位：

> Matchers, as popularized by the Hamcrest framework are an alternative way to write assertions, useful for tests where you work with complex types or need to assert more complex properties.

咱们把两句连起来看：matcher 是断言的另一种写法，用在被测的是复杂类型、或者要断言的性质比较复杂的地方。`==` 直接比两个值，matcher 把要查的性质写成对象，性质一复杂，读起来就清楚。

```cpp
TEST_CASE("string matchers", "[matchers]") {
    const std::string s = join("hello", "world");
    REQUIRE_THAT(s, Catch::Matchers::StartsWith("hello"));
    REQUIRE_THAT(s, Catch::Matchers::EndsWith("world"));
}

TEST_CASE("float matchers", "[matchers]") {
    REQUIRE_THAT(0.1 + 0.2, Catch::Matchers::WithinAbs(0.3, 1e-9));
}
```

咱们读代码里的两个用例。`join("hello", "world")` 拼出 `"helloworld"`，`StartsWith("hello")` 查开头，`EndsWith("world")` 查结尾，两条 `REQUIRE_THAT` 各算一条断言。浮点那个用例里，`WithinAbs(0.3, 1e-9)` 允许实际值和 `0.3` 的差不超过 `1e-9`，也是 `REQUIRE_THAT` 一条。

咱们加 `-s` 跑，浮点这一段的输出是：

```text
-------------------------------------------------------------------------------
float matchers
-------------------------------------------------------------------------------
/tmp/catchadv/tests.cpp:16
...............................................................................

/tmp/catchadv/tests.cpp:17: PASSED:
  REQUIRE_THAT( 0.1 + 0.2, Catch::Matchers::WithinAbs(0.3, 1e-9) )
with expansion:
  0.30000000000000004 is within 0.000000001 of 0.29999999999999999
```

展开里把两个值都写出来了。左值是 `0.1 + 0.2` 算出来的 `0.30000000000000004`，右值是 `0.3` 存进去的 `0.29999999999999999`，容差写成 `0.000000001`，也就是 `1e-9`。咱们算一下差，在 `1e-17` 量级，远小于容差。上一篇用 `==` 比过两边的值，差在最低位，过不去。换成距离，同一个加法就过了。

上一篇讲浮点比较的那一段，拿 `Approx` 把相等的口子放宽，按文档提醒了一句新代码换成浮点 matcher。这里的 `WithinAbs` 就是那个写法，示例的 `tests.cpp` 也就不带 `catch_approx.hpp`。咱们读旧代码时还会见到 `Approx`，认得出它就行。

咱们翻示例的 `tests.cpp`，文件开头的 `#include` 各有分工：`catch_test_macros.hpp` 带 `TEST_CASE`、`REQUIRE`、`CHECK` 这些宏，`catch_generators.hpp` 给 `GENERATE`，`catch_matchers_string.hpp` 带 `StartsWith` 和 `EndsWith`，`catch_matchers_floating_point.hpp` 带 `WithinAbs`。matcher 的工厂函数都在 `Catch::Matchers` 下，示例写的是全名。

## 生成器：一段断言对多组输入

开头咱们摆过的麻烦还在：用例复制三份、改三个常量，断言体跟着重复。换个写法，把输入值写进用例，用例体只写一遍：

```cpp
TEST_CASE("generator over values", "[generators]") {
    const int value = GENERATE(1, 2, 3);
    CHECK(add(value, 0) == value);
}
```

`GENERATE(1, 2, 3)` 给出三个值，用例体咱们只写一遍。Catch2 跑这个用例的时候，每跑一遍取一个值，三遍各跑一次 `CHECK`。手册管这类写法叫数据生成器，也叫数据驱动或者参数化的用例：

> Data generators (also known as _data driven/parametrized test cases_) let you reuse the same set of assertions across different input values.

咱们按这句理解：同一组断言能在不同的输入值上重复使用，生成值直接写在用例里。加 `-s` 看，这个用例在输出里出现三段：

```text
-------------------------------------------------------------------------------
generator over values
-------------------------------------------------------------------------------
/tmp/catchadv/tests.cpp:20
...............................................................................

/tmp/catchadv/tests.cpp:22: PASSED:
  CHECK( add(value, 0) == value )
with expansion:
  1 == 1

-------------------------------------------------------------------------------
generator over values
-------------------------------------------------------------------------------
/tmp/catchadv/tests.cpp:20
...............................................................................

/tmp/catchadv/tests.cpp:22: PASSED:
  CHECK( add(value, 0) == value )
with expansion:
  2 == 2

-------------------------------------------------------------------------------
generator over values
-------------------------------------------------------------------------------
/tmp/catchadv/tests.cpp:20
...............................................................................

/tmp/catchadv/tests.cpp:22: PASSED:
  CHECK( add(value, 0) == value )
with expansion:
  3 == 3
```

三段的名字、行号都一样，`tests.cpp:20` 是 `TEST_CASE` 那一行，`tests.cpp:22` 是 `CHECK` 那一行。展开值从 `1 == 1` 换到 `2 == 2`、`3 == 3`。咱们数一下，一个用例跑三遍，三遍各算一条断言，这个用例在总数里占 3 条。

生成器还能和 `SECTION` 叠，咱们读示例里第二个生成器用例：

```cpp
TEST_CASE("generator with section", "[generators]") {
    const std::string left = GENERATE("a", "b");
    SECTION("joined length") {
        CHECK(join(left, "x").size() == left.size() + 1);
    }
}
```

这里有两个生成值 `"a"`、`"b"`，咱们拿它们各跑一遍 `SECTION`，一共两次 partial run。partial run 是用例的一次执行，只走一条 `SECTION` 路径。手册里有一句专门说生成器和 `SECTION` 的嵌套：

> In Catch2, this means that they respect the ordering and nesting of the `TEST_CASE` and `SECTION` macros, and their nested sections are run once per each value in a generator.

咱们照着读：生成器尊重 `TEST_CASE` 和 `SECTION` 的顺序与嵌套，嵌套的 section 对每个生成值跑一遍。`-s` 里 `joined length` 这一段出现两次：

```text
-------------------------------------------------------------------------------
generator with section
  joined length
-------------------------------------------------------------------------------
/tmp/catchadv/tests.cpp:27
...............................................................................

/tmp/catchadv/tests.cpp:28: PASSED:
  CHECK( join(left, "x").size() == left.size() + 1 )
with expansion:
  2 == 2

-------------------------------------------------------------------------------
generator with section
  joined length
-------------------------------------------------------------------------------
/tmp/catchadv/tests.cpp:27
...............................................................................

/tmp/catchadv/tests.cpp:28: PASSED:
  CHECK( join(left, "x").size() == left.size() + 1 )
with expansion:
  2 == 2
```

两段的标题、行号、展开值一模一样，都是 `2 == 2`。咱们数长度，`"a"` 和 `"b"` 都是 1，拼上 `x` 之后都是 2，算出来的数一样，输出也就一样。哪一段用的是哪个值，从这两段里看不出来。

所以生成器有个代价：输入表收进了用例，当前用的是哪个值，输出不一定带着。生成值进了断言的时候还好办，`1 == 1`、`2 == 2` 这样的展开能对回输入。断言里没带值的，像 `joined length` 这样的，出了问题咱们得另想办法让人看见当前值。

CTest 那边不受影响。生成器把一个用例跑三遍，注册的还是同一条测试，`ctest -N` 里 `generator over values` 只出现一次。咱们数一下，断言数跟着 partial run 涨，CTest 的条目数不跟着涨，这一点和 `SECTION` 一样。

## fixture：每个用例一份自己的状态

`SECTION` 的共享范围到用例开头那段代码为止，状态变量还是局部的。咱们要在几个用例之间共用一份带状态的准备，还要把辅助函数也放进去，`SECTION` 接不住。Catch2 给这类场合准备的是 fixture。

咱们看示例里的 fixture：

```cpp
struct Fixture {
    std::string text = "hello";
    void append(const std::string& extra) { text += extra; }
};

TEST_CASE_METHOD(Fixture, "fixture keeps state", "[fixture]") {
    append(" world");
    REQUIRE(text == "hello world");
}
```

`Fixture` 里有一个成员 `text`，初值 `"hello"`，还有一个成员函数 `append`，把传进来的串接到 `text` 后面。`TEST_CASE_METHOD` 的头一个参数是基类，后面跟用例名和标签，写法跟 `TEST_CASE` 一样。区别在用例函数成了派生类的成员，咱们在用例里直接就能用 `text` 和 `append`，不用当参数传进来。

咱们看手册对 `TEST_CASE_METHOD` 的说明：

> Creates a uniquely named class which inherits from the class specified by `className`. The test function will be a member of this derived class. An instance of the derived class will be created for every partial run of the test case.

咱们按这句看：它建一个名字唯一的类，从指定的 `className` 继承下来，用例函数是这个派生类的成员函数。用例每跑一个 partial run，就建一个派生类的实例，状态跟着实例走。

::: warning 写成 class 时记得把成员放到 public
示例里 `Fixture` 用的是 `struct`，成员默认是 public。咱们改成 `class` 的话，`text` 和 `append` 默认变成 private，`TEST_CASE_METHOD` 生成的派生类访问不到，编译会停在 `append(" world")` 那一行，报 `is private within this context`。真要用 `class`，把它们写到 `public:` 下面。
:::

咱们跟着跑一遍：`append(" world")` 之后，`text` 是 `"hello world"`，`REQUIRE` 查的就是它。`-s` 里这一段是 `tests.cpp:39: PASSED:`，展开 `"hello world" == "hello world"`，一条断言。

和 `SECTION` 的区别在组织方式。`SECTION` 把准备代码留在用例开头，各分支从开头重跑，状态是局部变量。fixture 把状态和方法装进一个类，用例函数变成成员函数，每个 partial run 拿一个新实例。咱们两边一比，隔离效果一样，准备代码放在哪、能不能带上方法，差别就在这里。

准备简单、只有一个用例用，`SECTION` 就够。准备复杂、要成员函数、几个用例共用同一套，咱们用 fixture 更合适。

## BDD：把用例写成给人读的场景

用例有时候不只是给写代码的人看。产品、测试、写文档的同事也要读，他们不读 C++，要的是一个场景：给什么条件，做什么，结果是什么。Catch2 的 BDD 宏给这类场合准备了一个写法。手册里有两句，咱们并排放在这里：

> In addition to Catch's take on the classic style of test cases, Catch supports an alternative syntax that allow tests to be written as "executable specifications" (one of the early goals of Behaviour Driven Development).
>
> This macro maps onto `TEST_CASE` and works in the same way, except that the test case name will be prefixed by "Scenario: "

咱们把两句放在一起读。前一句说的是，除了经典的用例写法，Catch 还支持把测试写成可执行的规格说明，这也是 BDD 早期的目标之一。后一句里的 `This macro` 指 `SCENARIO`：`SCENARIO` 映射到 `TEST_CASE`，用法一样，只是用例名前面加上 `Scenario:` 前缀。

```cpp
SCENARIO("join builds a sentence") {
    GIVEN("two words") {
        std::string a = "hello";
        std::string b = "world";
        WHEN("they are joined") {
            std::string s = join(a, b);
            THEN("the result is concatenated") {
                REQUIRE(s == "helloworld");
            }
        }
    }
}
```

咱们看这几行：`SCENARIO` 给场景起名，`GIVEN` 说条件，`WHEN` 说动作，`THEN` 说结果。`GIVEN`、`WHEN`、`THEN` 在 Catch2 里都映射到 `SECTION`，跑的时候按 section 的嵌套走。示例里 `GIVEN` 装两个词，`WHEN` 调一次 `join`，`THEN` 查拼出来的结果。

咱们跑 `--list-tests`，这一项是 `Scenario: join builds a sentence`，名字带着前缀，下面没有标签行，示例没给 `SCENARIO` 挂标签。6 个用例里，别的都跟着一行标签，只有它没有：

```text
All available test cases:
  string matchers
      [matchers]
  Scenario: join builds a sentence
  fixture keeps state
      [fixture]
  generator with section
      [generators]
  generator over values
      [generators]
  float matchers
      [matchers]
6 test cases
```

CTest 那边注册的也是这个名字，前缀一起带过去。咱们跑 `ctest -N`，列出来是这样：

```text
Test project /tmp/catchadv/build
  Test #1: Scenario: join builds a sentence
  Test #2: fixture keeps state
  Test #3: float matchers
  Test #4: generator over values
  Test #5: generator with section
  Test #6: string matchers

Total Tests: 6
```

咱们数一下，6 条测试，`Scenario: join builds a sentence` 是其中一条，名字和 `--list-tests` 里对得上。CTest 的条目数没有变，前面讲生成器时已经说过。

咱们加 `-s`，这一段的段头把三层 section 一起印出来：

```text
-------------------------------------------------------------------------------
Scenario: join builds a sentence
      Given: two words
       When: they are joined
       Then: the result is concatenated
-------------------------------------------------------------------------------
/tmp/catchadv/tests.cpp:48
...............................................................................

/tmp/catchadv/tests.cpp:49: PASSED:
  REQUIRE( s == "helloworld" )
with expansion:
  "helloworld" == "helloworld"
```

`Scenario: join builds a sentence` 后面缩进着三层 section 的名字。三层嵌套只有一条路径，咱们数断言，这个用例只跑一遍，一条断言。跑法还是 `TEST_CASE` 加 `SECTION` 那套。

什么时候值得用？咱们按读者算，里头有不写代码的，场景名字能省掉一次翻译，就值得。纯粹给写代码的人看的用例，`TEST_CASE` 更省事，不必套三层 section，BDD 只是写法上的选择。

## 四样一起用，断言数怎么算

咱们跑完 6 个用例，末尾是这一行：

```terminal
$ ./build/tests
Randomness seeded to: 1991350815
===============================================================================
All tests passed (10 assertions in 6 test cases)
```

10 条断言，6 个用例。这个数咱们对一遍：

| 用例 | 断言数 | 怎么来的 |
| --- | --- | --- |
| `string matchers` | 2 | 两条 `REQUIRE_THAT` |
| `float matchers` | 1 | 一条 `REQUIRE_THAT` |
| `generator over values` | 3 | 三个生成值各跑一遍 |
| `generator with section` | 2 | 两个生成值各跑一遍 `SECTION` |
| `fixture keeps state` | 1 | 一条 `REQUIRE` |
| `Scenario: join builds a sentence` | 1 | 三层 section 一条路径 |
| 合计 | 10 | 6 个用例 |

2 加 1 加 3 加 2 加 1 加 1，咱们数下来正好 10。跑一遍的汇总是 `100% tests passed out of 6`，`Total Test time (real) = 0.02 sec`。

咱们把四样放在一起看。`ctest -N` 还是列 6 条，每条一个用例。生成器把用例跑三遍，fixture 每个 partial run 建一个实例，BDD 还是 `TEST_CASE`。咱们数下来，变的只有断言数。

咱们数 `-s` 里的重复段，一段对应一次 partial run：`generator over values` 三段，`generator with section` 两段，`Scenario` 的三层 section 合成一段。哪一段失败，标题和行号指到代码里的位置，展开值给出当时算出来的数。

咱们回头看上一篇的 `vector sizing`：一个用例跑两遍，贡献 5 条断言，数法一样。

## 什么时候用哪样

四种场合和四样写法，咱们按手上的活挑：

- 断言的对象是复杂类型，或者要查的是一条性质，用 matcher。`REQUIRE_THAT` 加一个现成的 matcher，失败时输出会写上哪条性质没满足。
- 同一组断言要对一张输入表跑，用生成器。输入值直接写进用例，用例体只写一遍，跑几遍由表里的值决定。
- setup 带状态、要成员函数、几个用例共用一套准备，用 fixture。
- 用例要给不写代码的人读，用 `SCENARIO` 那套。

四样能叠，示例里生成器和 `SECTION` 就叠了一处。叠之前，咱们问一句这样写省了什么：一个字符串相等，`REQUIRE(s == "expected")` 比 `REQUIRE_THAT(s, Catch::Matchers::Equals("expected"))` 短，也更好读。`Equals` 是现成的字符串 matcher。一个只用一次的 setup，写成 fixture 是多一层类。

自定义 matcher 的写法、生成器的接口、类型参数化的用例、模板 fixture，这些都在更深的文档里，咱们这一篇只走四样的基本用法。

## 关于输出可复现

用例的执行顺序每次会变，开头那行 `Randomness seeded to: 1991350815` 是这一次的种子，换一次运行就换一个数。`--list-tests` 的顺序、`-s` 的段落顺序都跟着种子浮动，您跑出来和这里排得不一样很正常。上一篇讲过，Catch2 从 3.9.0 起默认用随机顺序。

不变的是这些数：6 个用例、10 条断言，生成器三遍，`generator with section` 两遍，`ctest -N` 6 条，`100% tests passed out of 6`。它们跟着 `tests.cpp` 走，不跟着种子走，咱们换几次运行也是这个结果。

路径也是当时的。`/tmp/catchadv/tests.cpp` 是那一刻源码的位置，`/tmp/catchadv/build` 是构建树，您那边是自己的目录。行号由源码决定，`tests.cpp:20` 是 `generator over values` 的 `TEST_CASE` 行，`tests.cpp:22` 是 `CHECK` 行，源码不动，它们就不动。

`Total Test time (real) = 0.02 sec` 跟机器和负载走，咱们别拿它当性能数。前面失败那段输出只省掉了横幅上面那行波浪线，用例名、断言原文、展开值、汇总行都照录。生成器部分贴的三段 `-s` 摘录没有省行。

## 配套示例

示例在 `code/examples/vol7/testing/catch2-advanced/`，五个文件。`calc.h` 声明 `add` 和 `join`，`calc.cpp` 各一行 `return a + b`。咱们翻 `tests.cpp`，就是这一篇逐字摘出来的 6 个用例，matcher、生成器、fixture、BDD 各占一段或者几段。`CMakeLists.txt` 用 FetchContent 拉 Catch2 v3.16.1，编出 `tests`，链接 `Catch2::Catch2WithMain`，末尾接 `catch_discover_tests`。`README.md` 里有构建命令和五条看点，看点和这一篇的几个行为对得上。

咱们从 README 里取三条命令：

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
ctest --test-dir build --output-on-failure
```

想看 matcher 失败的样子，示例目录里没有那个失败用例。您另写一个小文件，`s` 是 `"hello"`，断言它 `StartsWith("world")`，编出来直接跑，别经过 ctest，屏幕上就是前面那段 `"hello" starts with: "world"`。

## 参考资料

咱们引到的原句都出自下面几页，链接指向 Catch2 仓库的 devel 分支文档。

- [Catch2 的 matcher 文档][catch2-matchers]，`REQUIRE_THAT` 的两个参数、复杂类型与复杂性质的原句出自这里。
- [Catch2 的生成器文档][catch2-generators]，同一组断言跑多组输入、嵌套 section 每个生成值跑一遍，这两句原文在这里。
- [Catch2 的 fixture 文档][catch2-fixtures]，`TEST_CASE_METHOD` 那一行说明出自这里。
- [Catch2 的测试用例与 SECTION 文档][catch2-test-cases]，BDD 一节里 `SCENARIO` 的前缀与映射出自这里。
- [Catch2 仓库][catch2-repo]，示例固定的 v3.16.1 在这里。

[prev]: 02-catch2-basics.md
[catch2-matchers]: https://github.com/catchorg/Catch2/blob/devel/docs/matchers.md
[catch2-generators]: https://github.com/catchorg/Catch2/blob/devel/docs/generators.md
[catch2-fixtures]: https://github.com/catchorg/Catch2/blob/devel/docs/test-fixtures.md
[catch2-test-cases]: https://github.com/catchorg/Catch2/blob/devel/docs/test-cases-and-sections.md#bdd-style-test-cases
[catch2-repo]: https://github.com/catchorg/Catch2
