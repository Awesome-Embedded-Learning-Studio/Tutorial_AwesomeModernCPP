---
title: "静态分析：编译器不报的地方，clang-tidy 接着往下查"
description: "string_view 绑到临时对象上，g++ 编译照过、运行碰巧打出正确结果，clang-tidy 不运行程序就报出悬空：警告怎么读、检查集怎么挑、compile_commands.json 怎么接进 CMake 工程，命令与输出全部来自实测"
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
reading_time_minutes: 24
prerequisites:
  - "vol7 ch00 05: Modern CMake 项目结构：目录怎么摆，CMakeLists 怎么分"
  - "vol7 ch04 05: 覆盖率与嵌入式测试"
  - "vol7 ch04 02: Catch2 入门"
related:
  - "覆盖率与嵌入式测试"
  - "Modern CMake 项目结构：目录怎么摆，CMakeLists 怎么分"
  - "Catch2 入门"
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 静态分析：编译器不报的地方，clang-tidy 接着往下查

上一篇[《覆盖率与嵌入式测试》][prev]收尾时给咱们留了一个动手方向：工程里已经在跑测试的话，把 `--coverage` 加上量一遍，百分比落在哪、`#####` 指到哪，就从哪里补起。

那套办法有个前提，手里得有测试。代码刚写完、测试还没影子的时候，毛病谁来抓？咱们这一篇请的是另一路工具：静态分析。它不运行代码，直接读代码的语义，编译器不吭声的地方，它接着往下查。

示例在 `code/examples/vol7/tidy/` 下，三个小文件埋了静态分析能报出来的几类毛病，咱们挨个看头两类的现场。头一个是 `std::string_view` 绑到临时对象上：g++ 编译一声不吭，运行这一次还碰巧打出了正确结果，clang-tidy 不运行程序就报出悬空。另一个是派生类漏写 `override`，基类哪天改了签名，多态悄悄失联，编译器不给任何提示。窄化转换藏在 `bugs.cpp` 里，留作您自己练手的题目。

正文贴的片段跟示例逐字一致，命令和输出照录，会变的路径和条数收在末尾交代。读完这一篇，您能跑 clang-tidy、读懂警告行、按项目挑检查集，也能把它接进 CMake 工程。

## 编译器不报，不代表没事

咱们拿头一个例子开现场。文件叫 `dangle.cpp`，里面一个函数加一个 `main`，代码在悬空那一段整份贴出来，眼下只看它跑起来什么样：

```terminal
$ g++ -std=c++20 dangle.cpp -o dangle && ./dangle
hello
[exit 0]
```

编译没有警告，运行打出 `hello`，退出码 0，三样加在一起，咱们看到的这个文件看上去很健康。毛病在哪儿？

`main` 里把一个临时 `std::string` 绑给了 `std::string_view`，咱们把绑完之后的事捋一遍：那一行结束，临时对象就销毁了，`view` 手里指着的内存已经还回去了。这一次打印出来是 `hello`，纯属那块内存还没被别的东西复用，运气好。换个编译选项、换个调用次序，同一个程序打出来的可能就是一段垃圾。

运气里头还有一层可看。临时对象销毁，它管的字符内存交还给分配器，交回去的内存下一次分配就可能被别人拿走。这一次没人来拿，`view` 指到的还是原来那些字节，`hello` 完好。换个场景，复用的机会随时可能冒出来，打出来的内容就不由咱们管了。

咱们还不放心，把 `-Wall -Wextra` 全开又编了一遍，GCC 16.2.1 照旧零输出，一个字都没提醒。

大警告档尚且如此，平时默认档编过去的代码里还藏着什么，咱们就更不敢打包票了。

警告档全开也看不见，原因咱们从编译器加工代码的方式上找：它逐句处理。`view` 绑临时对象那句，单看合法，`string` 转 `string_view` 是标准定好的转换。`printf` 那句单看也合法，`data()` 返回指针，`%s` 照着指针打印。毛病出在两句的关系上，绑的时候埋下，用到的时候出事，中间还隔着临时对象的生命周期规则。单句的视角照不见跨句的事，编译器不算失职，分工本来就不到这里。

同样的代码，clang-tidy 不运行程序，一眼报出 `bugprone-dangling-handle`。咱们把三个事实摆在一起，编译不报的安全感就立不住了：编译器抓的是单条语句里的语法和类型问题，跨语句、跨函数的模式它不看。

悬空是绑和用隔了两行的事，漏 `override` 是两个类之间的事，按值拷贝是循环变量和循环体之间的事，这类毛病编译器管不着，静态分析接手。接手之后报出来的是什么，咱们也交代一句：静态分析给的是警告，构建照常往下走，拦不拦、改不改由人判断。也正因为不拦构建，看没看、怎么裁，就得有人负责，办法在《警告怎么裁决》里细说。

咱们这一篇用的工具是 clang-tidy，LLVM 家的分析器，跟您编辑器里的 clangd 是近亲，第 1 章讲 CMakePresets 的那一篇提过它，拉同一份 compile_commands.json 做补全和跳转。clang-tidy 干的是另一段活：读语义，报警告，警告末尾带着检查名，能自动改的会带 fix-it 提示。

同类工具里另有 cppcheck 等独立分析器，咱们本机没装，这一篇只走 clang-tidy。

## 悬空 string_view：第一个实战

咱们把 `dangle.cpp` 整份贴出来，连空行一共 13 行，跟示例目录里的文件逐字一致：

```cpp
#include <cstdio>
#include <string>
#include <string_view>

std::string make_greeting() {
    return "hello";
}

int main() {
    std::string_view view = make_greeting(); // 悬空：临时 string 语句末销毁
    std::printf("%s\n", view.data());
    return 0;
}
```

咱们逐句念下来。`make_greeting()` 按值返回一个 `std::string`，函数一返回，这个值就是个临时对象。

`view` 拿它来初始化，`std::string` 转成 `std::string_view` 没有障碍。转换为什么便宜，咱们看 `string_view` 的构造：它本身不存字符，只存指向字符的指针加一个长度，转换把指针和长度照搬过去，编译器懒得提醒。

麻烦出在生命周期上，咱们把时间线捋一遍：临时对象活到语句末尾就销毁，`view` 存下来的指针指向一块已经归还的内存。下一行打印走的是 `view.data()`，取的就是那块内存。

程序没跑，clang-tidy 怎么知道会悬？咱们把它的推演路走一遍：绑定那句造出一个临时对象，`view` 拿它初始化，生命周期规则又说临时对象活到语句末就销毁。三步连起来，`view` 存着的指针在对象销毁之后还被使用，悬空就摆在了纸面上。规则替程序跑了一遍。

开头那次运行咱们已经看过结果了，现在把 clang-tidy 请出来。

`--checks` 后面写 `-*`，咱们把全部检查关掉，再打开 `bugprone-*` 和 `clang-analyzer-*` 两组。`clang-analyzer-*` 是包着 clang 静态分析器的那一组，跟 clang-tidy 自家的检查不是一个来源。选组的道理检查集那一段细说：

```terminal
$ clang-tidy dangle.cpp --checks='-*,bugprone-*,clang-analyzer-*' -- -std=c++20
/tmp/tidydemo/dangle.cpp:10:29: warning: std::basic_string_view outlives its value [bugprone-dangling-handle]
/tmp/tidydemo/dangle.cpp:11:30: warning: result of a `data()` call may not be null terminated, provide size information to the callee to prevent potential issues [bugprone-suspicious-stringview-data-usage]
Suppressed 28 warnings (27 in non-user code, 1 with check filters).
```

读警告行的办法咱们分成三段。开头是位置，格式是文件、行、列，`/tmp/tidydemo/dangle.cpp:10:29` 指到第 10 行第 29 列，正是 `make_greeting()` 这个调用。

中间是人话描述，咱们也念一遍：`std::basic_string_view outlives its value`，string_view 比它的值活得久。

位置栏的格式在工具之间通行，咱们也提一句：clangd 的报告、CI 的日志都按文件、行、列写，从警告跳回代码现场，多数编辑器认的就是这个格式。

检查名咱们单独看一眼，方括号里是 `bugprone-dangling-handle`，往后翻文档、跟人讨论，都靠这个名字定位。第二条警告说的是第 11 行的 `view.data()`：`string_view` 不保证 `data()` 末尾挂着 `\0`，`printf` 的 `%s` 却要靠 `\0` 才知道在哪里停。

`\0` 的保证为什么带不走，咱们回到 `string_view` 的构造上看：它只存指针和长度，末尾挂没挂 `\0`，既不存也不管。`std::string` 保证末尾有 `\0`，转成 `string_view` 之后，保证留在 `string` 身上，`view` 自己带不走。`%s` 偏偏要靠 `\0` 定停的位置，两边的期望对不上，clang-tidy 给这类用法单独立了一条检查。

把两条放在一起读：一条说 `view` 绑的是活不过本语句的临时对象，一条说 `view.data()` 后面没有 `\0` 给 `printf` 兜底，clang-tidy 都替咱们报了出来。一条管绑，一条管用，两条正好对上悬空的来龙去脉。

末尾那行 `Suppressed 28 warnings` 咱们也读一下：clang-tidy 把 28 条警告压着没显示，其中 27 条在非用户代码里，是 `<string>`、`<string_view>` 这些标准库头文件带进来的，剩一条被检查过滤器挡下。

咱们自己的文件里真正站出来的是上面两处。您自己跑，这个数字多半不一样，它跟着头文件走，不用对着它核。路径 `/tmp/tidydemo` 是笔者当时放实验的目录，您那边是您自己的路径。

现在运行和静态分析两边的事实都齐了，咱们把要紧的那句说出来：运行看运气，静态分析看语义。打印出 `hello` 是这一次那块内存刚好没被复用，换个跑法结果就悬了。clang-tidy 不碰运气，它从语义上知道临时对象在语句末销毁、`view` 比值活得久，这个模式在哪个工程里出现都成立。

毛病怎么修？把临时对象变成有名有姓的局部变量就行。咱们把返回值接进一个 `std::string`，再让 `view` 看着它，局部变量活到 `main` 结束，`view` 就悬不着了。

警告指到行，修的方向咱们自己定。改完拿同一条 clang-tidy 命令重跑一遍，看看悬空的警告还在不在，这一步留给您动手。

## 让编译器看不见的失联现形：override

第二个例子换到类这一层。咱们从 `shapes.cpp` 里把 `Base` 和 `Circle` 两个类贴出来，`Circle::name` 和基类的函数同名同签名，却没有 `override`，跟示例逐字一致：

```cpp
class Base {
  public:
    virtual ~Base() = default;
    virtual std::string name() const { return "base"; }
};

class Circle : public Base {
  public:
    std::string name() const { return "circle"; } // 缺 override
};
```

咱们把眼前的行为核对一遍：代码能跑，`Circle::name` 确实覆盖了 `Base::name`，通过 `Base*` 调 `name()`，走的是 `Circle` 的函数体。

问题埋在往后，咱们把日子往后推一推：哪天基类把 `name()` 改名成 `title()`，改的人把调用点也跟着换过去，一切照常编译，`Circle::name` 却没有跟着改，它就从覆盖降级成一个凑巧同名的新函数。多态悄悄失联，`Base*` 调出来的是基类的实现，程序不报错，只是答案不对。

改名之后的局面咱们摊在纸面上：`Base` 里是 `title()`，`Circle` 里还是 `name()`，签名一个字没动，函数体也没动。可基类里已经没有 `name()` 这个虚函数给它覆盖，`Circle::name` 就成了一个独立的新虚函数，跟 `title()` 互不相认。直接拿 `Circle` 对象调 `name()`，照样返回 `circle`，看起来一切正常。断掉的只有中间的连接：经 `Base*` 走虚函数分派，能找到的只有 `title()`，`Circle::name` 从此轮不到。

编译器为什么不吭声？咱们从语言规则上找：C++ 没有规定派生类必须覆盖基类的哪个虚函数，漏了不算错误，语言把它当合法写法放行。clang-tidy 换了立场，它按好写法的清单查，漏标 `override` 在清单上，`modernize-use-override` 报的就是它。

示例的 `main` 里有一句 `Base* shape = new Circle()`，咱们拿它把机制走一遍：派生类对象装进基类指针，调 `name()` 走到哪一份，由对象的实际类型说了算，虚函数的用处就在这里。失联之后机制照旧运转，只是 `Circle` 写下的实现永远轮不到，读代码的人看不出任何异样。

这出戏笔者在 `/tmp` 里真演过一遍：基类从 `name` 改名成 `title`，调用点跟着换，`-Wall -Wextra` 全开，编译零警告，程序不炸，只是打出来的是 `base`，不是 `circle`。而给 `Circle::name` 加上 `override` 之后再做同样的改名，编译器直接拒绝：

```text
c.cpp:4:17: error: 'std::string Circle::name() const' marked 'override', but does not override
```

报错那一行咱们也读一下：位置在第 4 行第 17 列，人话是标了 `override` 却没有覆盖任何函数。报错跟警告的分量咱们也认一下：error 打头的拦住构建，warning 打头的只提醒，`override` 的价值就在这里，把运行时才露头的失联挪到编译期当场拦住。

`override` 这个关键字本身没有代价。咱们把加它之后的核对清单念一遍：标了 `override` 的函数必须在基类里找得到可覆盖的同名虚函数，找不到就编译失败。失联从运行时的悬案变成编译期的报错，改基类的人当场就知道该动哪些派生类。

修法也是现成的，把声明写成 `std::string name() const override`，一眼看完，往后基类怎么改都有编译器守着。写过 mock 的话您已经见过它，[《Mock 与测试隔离》][ch04-04]里 `FixedClock` 的 `now()` 就标着 `override`，gMock 的 `MOCK_METHOD` 末尾那组括号里也带着它。那篇是进阶，没读过也不影响这一段。

静态分析管的是反方向：您没写 `override`，它提醒您补上。

clang-tidy 的原话咱们贴出来。这一轮开的组多一点，modernize、performance、bugprone 都在，输出也就不止一处，咱们挑主角读，剩下的留到检查集那一段说：

```terminal
$ clang-tidy shapes.cpp --checks='-*,modernize-*,performance-*,bugprone-*' -- -std=c++20
/tmp/tidydemo/shapes.cpp:9:5: warning: function 'name' should be marked [[nodiscard]] [modernize-use-nodiscard]
/tmp/tidydemo/shapes.cpp:9:25: warning: use a trailing return type for this function [modernize-use-trailing-return-type]
/tmp/tidydemo/shapes.cpp:14:5: warning: function 'name' should be marked [[nodiscard]] [modernize-use-nodiscard]
/tmp/tidydemo/shapes.cpp:14:17: warning: annotate this function with 'override' or (rarely) 'final' [modernize-use-override]
/tmp/tidydemo/shapes.cpp:14:17: warning: use a trailing return type for this function [modernize-use-trailing-return-type]
/tmp/tidydemo/shapes.cpp:20:19: warning: loop variable is copied but only used as const reference; consider making it a const reference [performance-for-range-copy]
/tmp/tidydemo/shapes.cpp:29:5: warning: use a trailing return type for this function [modernize-use-trailing-return-type]
```

行号按完整文件的行算，咱们这里贴的是节选。`14:17` 正是 `Circle::name` 那一行，`annotate this function with 'override' or (rarely) 'final'`，给这个函数标上 `override`，极少情况下标 `final`。`final` 用得少，它标下去之后，往下的类不能再覆盖同名虚函数，教程场景里碰得不多，警告带出来认个脸就够。读法跟悬空的警告一样，位置加人话加检查名。

同一轮里其余几处，`[[nodiscard]]`、尾置返回类型，属于风格口味的建议，跟失联不是一个分量。咱们读的时候得学会分轻重，分法在检查集的段落里细谈。

## 看不见的拷贝：range-for 按值

还是 `shapes.cpp`，咱们再从里面请出 `Collection` 类，`load` 循环那一行的注释把问题标在了行尾：

```cpp
class Collection {
  public:
    void load(const std::vector<std::string>& rows) {
        for (auto row : rows) { // 按值拷贝每个 string
            items_.push_back(row);
        }
    }

  private:
    std::vector<std::string> items_;
};
```

咱们把 `auto row` 这个声明念一遍：每转一圈，容器里的一个 `std::string` 被完整拷贝一遍。短字符串有标准库实现的小缓冲兜着，长一点的字符串就是一次实打实的堆分配加一次内存复制。

小缓冲和堆分配的差别咱们再展开一点。短字符串的字符就住在 `string` 对象自己身上，拷贝搬的是对象本身，走得快。字符串一长，字符住进堆内存，拷贝要申请一块新内存，再把字节一个个搬过去。两档的代价差着量级，循环转一圈就是一次拷贝，圈数一多，加在一起就不是小数字了。

拷贝的价钱咱们也让元素的类型定：容器装的是 `int`，拷一圈是几个字节的搬运。装的是 `std::string` 这类自己管内存的类型，拷一次就可能牵动堆分配，元素一重，差距就出来了。

可循环体对 `row` 干的只有一件事，咱们念一下就见底：`push_back` 把它收进 `items_`，纯只读。只读的活，引用就够了，把 `auto` 换成 `const auto&`，拷贝整个免掉。

您哪天写的循环真要改每个元素，按值声明才是对的，工具报的正是“只读却拷贝”的情况。

工具凭什么断定只读？咱们把依据摆出来：循环体里对 `row` 只有读，没有赋值，也没有把它的非常量引用递给别人，够得上 const。够得上 const 却按值拿，拷贝就是白花的，`performance-for-range-copy` 报的就是这类情况。判断跟着循环体的语义走，循环体一改，判断跟着改。

clang-tidy 报的就是上面输出里 `20:19` 处的警告，咱们把原句念一遍：`loop variable is copied but only used as const reference; consider making it a const reference`，循环变量被拷贝了，但只被当作 const 引用使用，改成 const 引用吧。

咱们替人眼把这行多看一眼，`auto` 写起来省事，谁会停下来想它拷没拷贝。静态分析按语义判断，只读却不必要地拷贝，就报。两个元素的小容器，这点开销咱们没有感觉。换成几千行的日志、逐行读文件的循环，每转一圈白花的都是内存带宽。

性能问题经常不藏在算法里，藏在 `auto` 和 `const auto&` 的选择里。咱们读代码时容易放过这类写法，跑测试也测不出来：测试查的是行为，拷两遍和引用一遍，行为一样。

静态分析看的是写法本身，咱们跟测试的分工就在这里分开，收尾还会回到这里。

## 检查集要挑：全开有噪声

前面的每个例子，咱们都是 `-*` 关掉一切再挑组打开。为什么要这么写？

新版 clang-tidy 有个脾气，咱们本机实测过：不带 `--checks` 它直接拒绝干活：

```terminal
$ clang-tidy dangle.cpp -- -std=c++20
Error: no checks enabled.
USAGE: clang-tidy [options] <source0> [... <sourceN>]
```

所以咱们每一回跑都得用 `--checks` 明说开什么，`-*` 成了每次的起手式。为什么要挑？咱们把全部检查一口气打开看看就知道了：

```terminal
$ clang-tidy dangle.cpp --checks='*' -- -std=c++20
/tmp/tidydemo/dangle.cpp:1:1: warning: system include cstdio not allowed [llvmlibc-restrict-system-libc-headers]
/tmp/tidydemo/dangle.cpp:2:1: warning: system include string not allowed [llvmlibc-restrict-system-libc-headers]
/tmp/tidydemo/dangle.cpp:3:1: warning: system include string_view not allowed [llvmlibc-restrict-system-libc-headers]
/tmp/tidydemo/dangle.cpp:5:1: warning: consider using 'std::string_view' to avoid unnecessary copying and allocations [modernize-use-string-view]
/tmp/tidydemo/dangle.cpp:5:13: warning: declaration must be enclosed within the 'LIBC_NAMESPACE_DECL' namespace [llvmlibc-implementation-in-namespace]
/tmp/tidydemo/dangle.cpp:5:13: warning: function 'make_greeting' can be made static or moved into an anonymous namespace to enforce internal linkage [misc-use-internal-linkage]
```

一共 16 条，咱们挑 6 条贴在这里，已经够尝出味道。`llvmlibc` 开头的是 LLVM 自己 libc 项目的规范，连 `#include <cstdio>` 都拦，函数还得包进它专用的命名空间。misc 开头的一条建议把函数挪进匿名命名空间，modernize 开头的一条建议返回类型换成 `string_view`。

咱们把味道品完：这些规则在 LLVM 的代码库里是硬要求，搬到一般工程里就是纯噪声。16 条里要紧的还是悬空，其余全在凑数。

组的名字咱们也能读出门道：`bugprone` 报容易出事的写法，`modernize` 追着老写法建议换新，`performance` 管性能，`misc` 收的是不好归到别处去的，`llvmlibc`、`fuchsia` 这类前缀干脆就是项目名，分别是 LLVM libc 和 Fuchsia 系统的专用规范。挑组的时候看前缀，就知道规则是为谁定的。

全开和窄集各有一个用处，咱们分开摆：全开适合见识规则的种类，看看 clang-tidy 一共管多少事。窄集适合天天跑，报出来的每一条都值得过目。拿见识的开法去要求日常，噪声把人磨疲了，拿日常的开法去见识，又错过大半规则。

新版为什么干脆全关，咱们不在动机上多猜，手上有数的是：全开一跑，LLVM 自家的规范整批涌进来，挑检查集的事就交到工程自己手里。

咱们看 `--checks` 的值怎么读：它是一串通配符规则（工具管这叫 glob），逗号隔开，从左往右生效，带 `-` 的关掉匹配的，不带的打开匹配的，`*` 匹配所有检查。所以 `-*` 是全关，后面跟上 `bugprone-*`，就只把这一组打开。

窄下来是什么效果，咱们跑给您看：

```terminal
$ clang-tidy dangle.cpp --checks='-*,bugprone-*' -- -std=c++20
/tmp/tidydemo/dangle.cpp:10:29: warning: std::basic_string_view outlives its value [bugprone-dangling-handle]
/tmp/tidydemo/dangle.cpp:11:30: warning: result of a `data()` call may not be null terminated, provide size information to the callee to prevent potential issues [bugprone-suspicious-stringview-data-usage]
```

输出回到悬空的警告上，咱们一眼就认得出来。挑组的原则跟着项目走：起步就开 `bugprone-*` 和 `clang-analyzer-*`，两个组报的都是容易出事的写法。`modernize-*`、`performance-*` 按团队口味加。`llvmlibc-*`、`fuchsia-*` 这类专门服务特定代码库的，咱们一般不开。

具体到挑和留，咱们手里有两个尺子。一个是出身，前缀指到哪个项目、哪类规范，跟自己的平台和风格对得上才开。另一个是比例，一组打开之后跑上几天，警告里值得过目的比例掉下来，就关回去，宁窄勿宽。每加一组，两个尺子都量一遍，检查集才立得住。

选定的组合咱们把它固定进项目的配置里，谁跑都同一套，检查集就不跟着人的记性漂。跑悬空用的窄集就是配好的样子：`-*` 起头，`bugprone-*` 和 `clang-analyzer-*` 两组跟在后面，您照着写，想加的组往后添。

::: warning 星号位置写错，全开
glob 串里混进一个裸 `*`，意思就全变了。笔者把 `-,*,bugprone-*` 原样跑过一遍：`-*` 关完，中间那个 `*` 又把所有检查放回来，llvmlibc、fuchsia 整批涌回来，和全开一样热闹。写的时候从 `-*` 起头，逗号后面只放想开的组名，别让孤零零的 `*` 混进来。

还有一个写法笔者也试过：把 `-*` 写成光秃秃的 `-`，后面照旧接组名。输出里会多出一条编译器原生的悬空提示，检查名以 `clang-diagnostic` 打头，跟 clang-tidy 自己的警告混在一起。要干净，就写全 `-*`。
:::

## 接进 CMake 工程：compile_commands.json

前面的命令都是单文件加 `--` 手工递参数，`-std=c++20` 就是咱们手动递的。工程里文件一多，每个文件的 include 路径、宏定义各不相同，手动递就不现实了。

CMake 给的正路是把编译参数导出成一份 JSON，咱们在 CMakeLists 里加一行：

```cmake
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
```

这一行咱们加在工程根的 CMakeLists 里就行，《Modern CMake 项目结构》那个[骨架][structure]的根文件，加它正合适。

configure 完，构建树里就多出一份 `build/compile_commands.json`，咱们打开看，工程里每个源文件的完整编译参数都记在里面，时机上它跟着 configure 生成，不等编译跑完。构建目录换了位置，记得重新 configure，让数据库跟着新目录走。clangd 补全跳转拉的是同一份文件，这一行装上之后，编辑器里的体验跟着受益。

文件长什么样，咱们也交代一句：一个 JSON 数组，工程里每个源文件占一项，严格说是每个翻译单元占一项。翻译单元指一个 `.cpp` 连同它展开的全部头文件，是编译器一次加工的完整单位。

每一项里记着编译命令在哪个目录执行、完整的命令是什么、源文件在哪。clang-tidy 拿 `-p` 找到它，按项取参数，等于替咱们把每个文件的真实编译环境都带上了。

参数为什么非带不可，咱们从 clang-tidy 干活的方式上看：它也要把源文件从头解析一遍，解析得找得到头文件，得按编译时同样的宏定义走。include 路径缺了，头文件找不到，后面的分析全部落空。宏定义跟构建时不一致，`#ifdef` 里走的就是另一条分支，分析的已经是另一个程序。数据库把当年的参数原样记下来，分析工具照单全收，它看到的工程跟编译器看到的同一个，报告才对得上真实的构建。

数据库由 CMake 生成，咱们不手改它。重新 configure 它就刷新，手改进去的内容会被盖掉，要动参数回 CMakeLists 动。

`-p` 后面写什么，咱们也说明一句：写构建目录就行，不用带数据库文件的路径，clang-tidy 自己到目录里找 `compile_commands.json`，命令里写 `build`，它就去 `build/` 底下找。

clang-tidy 这边咱们拿 `-p` 指到构建目录，编译参数它自己去读，后面不用再跟 `--`：

```text
build/compile_commands.json
$ clang-tidy -p build --checks='-*,bugprone-dangling-handle' dangle.cpp
/tmp/tidydemo/dangle.cpp:10:29: warning: std::basic_string_view outlives its value [bugprone-dangling-handle]
```

悬空的警告原样报出来，这次跑在带全编译参数的形态下。咱们收个尾：单文件、`--` 加参数，临时查一个文件够用。工程化的正路就是 `-p`。

批量检查 `-p` 也接得住。clang-tidy 的用法提示里写着 `<source0> [... <sourceN>]`，命令行本来就能一次吃下多个源文件，参数照着数据库逐项取，一条命令把几个文件挨个过。咱们这一篇没有跑批量，跑法跟单文件一个形状，没跑过的输出就不贴了。

## 警告怎么裁决

工具报出来的每一条都值得改吗？咱们拿到警告，头一件事是承认它不必全改：静态分析有误报，也有“规则没错、本工程不适用”的情况，检查集那一段里 `llvmlibc` 那几处就是现成的例子。

裁决咱们逐条做：真有问题的改掉，判断为不修的，把理由留下来，写进提交说明或者评审描述，评审的人就不用再猜某条警告为什么放着。

裁决咱们分成两类看。工具看错的是一类，警告跟代码对不上，这类换了版本可能就没了。规则没错、本工程不认的是另一类，留着它们只会天天刷存在感，从检查集里关掉就好。

两类的去向不同，但都值得留一句为什么，半年后咱们回来看，谁也不用重新查一遍。

误报具体长什么样，咱们手里没有现成的一条，它跟着工具版本走。遇到了按同一套流程办：对着警告指到的行读上下文，拿语言规则核一遍语义，核不上就按不修留理由，核上了就改代码。

判“不修”的决定咱们不当一个人说了算。理由写进评审描述，评审的人看得见，有不同意见当场提。同样一条警告哪天再冒出来，翻记录就知道走没走过一遍，论证不用从头做。工具隔一阵升级一次，老误报有可能自己消失，把判过不修的警告重跑核对，该翻案的就翻案。

裁决跟检查集还是联动的。判成“规则没错、本工程不适用”的，咱们把它从 `--checks` 的串里摘掉，天天刷存在感的来源就断了。摘除的改动也写一句理由，跟评审走同一趟，别人复查时看得见动没动、为什么动。

跟第 4 章的关系咱们也摆一摆。[《Catch2 入门》][ch04-02]那一篇往后，测试查的是行为：输入进去，结果对不对。静态分析查的是写法：悬空、漏 `override`、按值拷贝，都是还没运行就看得出的毛病。

两套工具不互相替代，咱们两边都用上：补测试的同时把 clang-tidy 也跑一遍，两个方向都盖到。

悬空那个例子把互补摆得最实，咱们回头再看一眼：给 `dangle.cpp` 配一条测试，输出是 `hello` 就算过，运气不减，测试就跟着过。静态分析不碰运气，读到绑定语句就报。

警告长期堆着才是麻烦，咱们见识过全开的场面就有数：今天 16 条里挑着看 2 条，等哪天攒到几十条，噪声就把信号淹了，人就开始无视警告。

咱们把检查集收窄一点，让每一条警告都值得过目，工具才立得住。把 clang-tidy 接进 CI 当门槛的做法归第 6 章，这里不展开。

## 和后面两篇的分工

这一篇管的都是“还没运行就能看出”的毛病。第 5 章往后还有两篇，篇目从[章首页][ch05-index]看，眼下按规划记着方向就行：《Sanitizer》是动态检查，程序真的跑起来，在运行时抓内存错误和未定义行为。另一篇讲格式化与自动化，把这一章的工具串成机器帮咱们把守的流程。

写法的事归静态分析，运行时的事归 Sanitizer，加上第 4 章管行为的测试，咱们把三边各管的一段合起来看。

您想把查漏的路数在工程里配齐，咱们给个可走的顺序：手头的代码拿检查集里定的起步组合跑一遍 clang-tidy，报出的警告按裁决的办法过一遍。测试还没影的模块，照第 4 章的路子补。两样都转起来了，往后按规划的 Sanitizer 再排进日常。顺序不绝对，两样都还没起的工程，从哪头动都可以。

## 关于输出可复现

贴过的命令和输出来自笔者本机的一次实测：WSL2，clang-tidy 23.1.3（LLVM），g++ 是 GCC 16.2.1。警告条数和具体报哪些检查名跟着 clang-tidy 版本走，也跟着 `--checks` 的写法走，您那边版本不同，数目可能对不上。

您拿正文对输出的时候，咱们给个对法：检查名跟着源码走，正文报过哪几个名字，您那边跑出同名的就算对上了。条数跟着版本、检查集、头文件一起动，对不上不算您跑错了。

不变的部分咱们数一下：悬空的警告在 `dangle.cpp` 的第 10 行第 29 列和第 11 行第 30 列，源码不动位置就不动。`shapes.cpp` 里 `override` 的警告在第 14 行第 17 列，range-for 拷贝的警告在第 20 行第 19 列。`Suppressed 28 warnings` 的 28 不用对，27 条来自头文件，头文件不同数就不同，剩的一条是被过滤器挡下的。

路径都是当时的。`/tmp/tidydemo` 是放实验文件的目录，`build` 是它下面的构建树，您跑起来是您自己的路径。

`override` 的编译期报错出自一份临时验证文件，咱们交代它的来历：几行而已，没进示例目录。

两种命令形态的差异咱们也说一声。`-p` 形态的编译参数由 compile_commands.json 供给。

## 配套示例

示例在 `code/examples/vol7/tidy/` 下，咱们把四份文件过一遍：

- `dangle.cpp`：悬空的 `string_view`，直接编译运行这一次碰巧打出 `hello`，静态分析不用运行就报。
- `shapes.cpp`：`Circle::name` 缺 `override`，`load` 的 range-for 按值拷贝，正文贴过两个节选。
- `bugs.cpp`：把 300 塞进 `char` 的窄化转换，`bugprone-narrowing-conversions` 会报，正文没有展开，留给您练手。
- `README.md`：三个文件各配一条 clang-tidy 命令，跑出来的检查名和正文一致。

您想亲手走一遍，进示例目录照 README 里的命令跑，报出来的检查名和正文贴过的一致。

想看窄集和全开的差别，您把 `--checks` 的值换成检查集那一段的两种写法，同一条命令重跑就行。

## 参考资料

- [clang-tidy 官方文档][clang-tidy-docs]，`--checks` 的 glob 语义、`-p` 与 compile_commands.json 的接法出自这里。
- [clang-tidy 检查器总表][clang-tidy-checks]，正文报过的每个检查名都能在这里翻到说明页。

[prev]: ../chapter04-testing/05-coverage-and-embedded-testing.md
[ch04-04]: ../chapter04-testing/04-mock-and-isolation.md
[ch04-02]: ../chapter04-testing/02-catch2-basics.md
[structure]: ../chapter01-cmake-fundamentals/05-modern-project-structure.md
[ch05-index]: index.md
[clang-tidy-docs]: https://clang.llvm.org/extra/clang-tidy/
[clang-tidy-checks]: https://clang.llvm.org/extra/clang-tidy/checks/list.html
