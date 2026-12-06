---
title: "一个 C++ 项目从写完到交付"
description: "卷七的地图：构建、依赖、调试与剖析、测试、代码质量、持续集成、发布七个环节各管什么问题，版本控制横在底下，以及这一卷该怎么读"
chapter: 7
order: 3
tags:
  - host
  - cpp-modern
  - beginner
  - 入门
  - 工程实践
difficulty: beginner
platform: host
cpp_standard: [20]
reading_time_minutes: 22
prerequisites:
  - "从换一台电脑到交给用的人"
related:
  - "从一个文件到用上一个库"
  - "从换一台电脑到交给用的人"
  - "CMake 是什么——构建系统生成器的两段式流水线"
---

# 一个 C++ 项目从写完到交付

前两篇咱们跟着问候程序 `greet` 走了五步，每一步都有新的麻烦冒出来，归哪一章管，笔者多数只交代了一句。前两篇叫《从一个文件到用上一个库》和《从换一台电脑到交给用的人》，下面分别叫篇一、篇二。这一篇把那些“归第几章”摊开。它是一张地图，不教任何一个工具的用法，从代码写完到交到用的人手里，中间的环节咱们一个一个过。

## 从构建到发布的一条线

咱们把整条线画出来。代码写完以后，要经过构建、调试与剖析、测试、代码质量这几道，持续集成把它们串起来自动跑，最后发布出去。库的依赖是构建的输入。版本控制用虚线挂在每一环下面，托着它们。

```mermaid
flowchart LR
    D["依赖"] --> B["构建"]
    B --> C["调试与剖析"]
    C --> T["测试"]
    T --> Q["代码质量"]
    Q --> I["持续集成"]
    I --> R["发布"]
    V["版本控制"] -.-> B
    V -.-> C
    V -.-> T
    V -.-> Q
    V -.-> I
    V -.-> R
    V -.-> D
```

咱们看图怎么读。库从左边的“依赖”进来，经过中间几环，从右边的“发布”出去。打着虚线的版本控制连着每一环。

顺序是有讲究的，咱们看两个例子。构建不过，后面几环都没有东西可查。测试不过，发布出去的就是一个带着已知问题的版本。所以前一环的结果，是后一环要用的东西。

整条线不是走一遍就完的。笔者改一行 `greet.cpp`，构建这一环发现它变了，把两个源文件重新构建了一遍。编出来的程序要是行为变了，测试这一环会告诉咱们。改动确认没问题，提交，持续集成再把它跑一遍。真实的项目里，线上每天要转很多圈，每一环都得快，也都得能一条命令跑完。

持续集成在这个循环里的位置，咱们在这篇里按 Martin Fowler 的定义说。他在文章《Continuous Integration》里给过定义，这篇文章最早发布于 2000 年，2006 年全文重写，现在的修订版发布于 2024 年 1 月 18 日。定义的原句是：

> Continuous Integration is a software development practice where each member of a team merges their changes into a codebase together with their colleagues changes at least daily. Each of these integrations is verified by an automated build (including test) to detect integration errors as quickly as possible.

翻成中文，大意是这样：持续集成是一种软件开发实践，团队里每个人每天至少一次，把自己的改动连同同事的改动合进同一份代码库。每一次这样的合并，都由一次自动化的构建来验证，构建里包括测试，为的是尽早发现集成错误。咱们注意定义里的两处。一处是“每天至少一次”，它说的是频率，一圈要是太慢，一天一次就做不到。另一处是“自动化的构建，包括测试”，它说的是谁来验，是机器，不是人。下面咱们从构建这一环说起。

## 构建：从源码到能运行的文件

三个文件的时候，编译命令已经不短了，这是构建这一环要管的问题。咱们把命令写进一份 `Makefile`，交给 Make 这个构建工具去读，编哪些文件、谁过期了，让它替咱们记着。配套示例的 `04-another-machine/` 目录里放着一份，内容是：

```make
CXX      := g++
CXXFLAGS := -std=c++20 -Wall -Wextra -Iinclude

hello: main.cpp greet.cpp include/greet.h
	$(CXX) $(CXXFLAGS) main.cpp greet.cpp -o $@

.PHONY: clean
clean:
	rm -f hello
```

咱们在 `04-another-machine/` 里敲 `make`，敲完再敲一次：

```terminal
$ make
g++ -std=c++20 -Wall -Wextra -Iinclude main.cpp greet.cpp -o hello
$ make
make: 'hello' is up to date.
```

这几行输出背后，有三种角色在干活，它们各在一层。咱们从最底下往上说。

咱们最熟悉的是最底下的编译器，`g++`、`clang++`，Windows 上还有微软的 MSVC。真正读源码、生成目标文件、调用链接器的是它。咱们用 `-c` 让它编完就停，能看到它的产物：

```terminal
$ g++ -Iinclude -c main.cpp
$ g++ -Iinclude -c greet.cpp
$ ls -l main.o greet.o | awk '{print $5, $9}'
30352 greet.o
22160 main.o
```

中间一层是构建工具，Make 和 Ninja 是常见的两个。它们读一份写好的构建文件，按里面记的依赖关系，判断哪些文件要重新编，哪些可以不动，然后去调编译器。上面 `make` 说 `hello` 已经是最新的，咱们刚见过，这就是构建工具在判断。`Makefile` 里 `hello` 后面列着三个依赖，三个都不比 `hello` 新，它就什么都不做。

最上面一层是构建系统生成器，CMake 是这一卷要学的那个。编译器碰的是源码，CMake 碰的是构建描述，读您写的 `CMakeLists.txt`，产出给构建工具用的文件，CMake 手册把它叫作跨平台构建系统生成器的命令行入口。上面那个 `Makefile` 第一行写死了 `g++`，换一个编译器就得改文件，生成器解决的正是这类事。它是什么、为什么出现，第 1 章构建与 CMake 的第一篇，[CMake 是什么][what-is-cmake]，讲得很细，导论不重复它。第 1 章在站点的目录里现在叫 CMake 基础，是同一个章。章号是本篇第一次出现，笔者在这里交代一下：这一卷的章从 0 编起，第 0 章就是您正在读的三篇导论。CMake 是 2000 年由 Kitware 为美国国家医学图书馆的 ITK 项目做的，起因是需要一种跨平台的构建环境。

::: details Make 和 Ninja 有什么不同
Make 靠文件的最后修改时间决定哪些文件要更新，GNU Make 手册里就是这么写的。咱们做过一个实测。上一次构建编进去的是“您好”，咱们把 `greet.cpp` 改回“你好”，再把它的修改时间拨到 2000 年：

```terminal
$ sed -i 's/您好，/你好，/' greet.cpp && grep -n '你好' greet.cpp && touch -d '2000-01-01 00:00:00' greet.cpp
4:    const std::string hello = "你好，";

$ ls -l --time-style=long-iso greet.cpp hello | awk '{print $6, $7, $8}'
2000-01-01 00:00 greet.cpp
2026-11-27 22:24 hello

$ make
make: 'hello' is up to date.

$ ./hello
您好，世界！
您好，Dr.
```

内容已经是“你好”，`make` 只看时间，认为不用重编，跑出来的还是上一次编进去的“您好”。Ninja 不一样，它的手册开头说它接收文件之间的依赖关系，很快地调度构建，突出的目标是快。它的文件不打算让人手写，是给 CMake 这类工具生成的，本教程 CMake 那篇里说过。CMake 两者都能生成，选哪个是第 1 章的内容。
:::

为什么 C++ 的构建比别的语言多出这几层？笔者能指给您看的，是篇一里已经出现过的东西。

一处是编译和链接是两步。`main.cpp` 和 `greet.cpp` 各编各的，再由链接器拼起来。咱们漏掉一个源文件，开口的是链接器：

```terminal
$ g++ -Iinclude main.cpp -o hello
/usr/bin/ld: /tmp/ccCMhnAh.o: in function `main':
main.cpp:(.text+0x4b): undefined reference to `greet(std::__cxx11::basic_string<char, std::char_traits<char>, std::allocator<char> > const&)'
collect2: error: ld returned 1 exit status
```

篇一里头文件和库不配套，报错的还是它。目标文件过期，构建工具得替咱们看着，两半不配套归依赖那一环管。

另一处还是上面那个写死了 `g++` 的 `Makefile`。C++ 的国际标准规定的是语言和标准库，构建文件的格式标准没有规定。生成器为什么会有、怎么用，是第 1 章构建与 CMake 的内容，您可以从[那一章的首页][ch00-index]进去。

## 依赖：库从哪来，版本怎么认

依赖这一环管的是别人写好的库。真实的工程里，打日志、读写配置文件这些常用的库多半是别人写的，它们从哪来、是什么版本，是这一环要回答的。常见的来路有这么几类，咱们一类一类看。

一类是系统里已经装好的。fmt 在笔者写这篇的时候就是这样，头文件在 `/usr/include/fmt`，库在 `/usr/lib`：

```terminal
$ ls -l /usr/lib/libfmt.so*
lrwxrwxrwx 1 nobody nobody     12 Jun 18 23:51 /usr/lib/libfmt.so -> libfmt.so.12
lrwxrwxrwx 1 nobody nobody     16 Jun 18 23:51 /usr/lib/libfmt.so.12 -> libfmt.so.12.2.0
-rwxr-xr-x 1 nobody nobody 170024 Jun 18 23:51 /usr/lib/libfmt.so.12.2.0
```

这类来路的好处是省事，库不归您的项目管，您不用管它怎么装上去，是系统管的。

一类是把库的源码放进项目，跟着项目一起编。篇一里咱们直接把 `greet.cpp` 和 `main.cpp` 一起交给 `g++`，就是这样的做法最小的样子。

一类是用专门的包管理器，Conan 和 vcpkg 是常见的两个，都是开源的 C++ 包管理器，vcpkg 由微软维护。您在项目里写下要哪个库、哪个版本，它通常会替您把库准备好。

不管从哪来，库都是两半，头文件给编译器看，二进制给链接器用。篇一里咱们造过一次两半不配套的事，头文件里多了一个两参数的 `greet`，库还是旧的，编译过了，链接报 `undefined reference`。用 `nm` 看 `greet-new/` 里那个没重做的旧库，里面只有一参数的 `greet`：

```terminal
$ nm -C greet-new/libgreet.a | grep greet
greet.o:
0000000000000000 T greet(std::__cxx11::basic_string<char, std::char_traits<char>, std::allocator<char> > const&)
```

所以依赖这一环要管的一件事，是让每一个库的两半来自同一个版本。咱们回头看上面 `nm` 的输出，里面只有 `greet` 一个名字。您用的库背后还靠着谁，用到的时候得查一查。

::: details 两半为什么要配套，深一层的原因
咱们看深一层的原因。头文件里的声明和二进制里的代码，得对函数的名字、参数怎么传、类型有多大这些事有一致的约定，这样的约定叫 ABI。您在上面看到的是 `nm -C` 还原以后的名字，二进制里的名字把参数类型编了进去，`-C` 把它翻回来了。不加 `-C` 的时候，`main.o` 里的 `greet` 和库里的是这样：

```text
                 U _Z5greetRKNSt7__cxx1112basic_stringIcSt11char_traitsIcESaIcEEE
0000000000000000 T _Z5greetRKNSt7__cxx1112basic_stringIcSt11char_traitsIcESaIcEEE
```

咱们再回头看头文件，多了一个重载，二进制里没有对应的名字，链接器就对不上。
:::

两半还分别走两套路径，补 `-I`、`-L`、`-l` 的时候咱们碰到过。编译器找头文件看的是一套目录，链接器找库看的是另一套，库名 `-lgreet` 又是单独一样。篇一里咱们给了 `-lgreet`，没给 `-L`，链接器知道要找谁，不知道去哪找：

```terminal
$ g++ -I../greet/include main.cpp -lgreet -o app
/usr/bin/ld: cannot find -lgreet: No such file or directory
collect2: error: ld returned 1 exit status

$ g++ -I../greet/include main.cpp -L../greet -lgreet -o app
$ ./app
你好，世界！
```

二进制这一半还有两种形态。静态库是一组普通的目标文件，这是 Program Library HOWTO 的说法。共享库是程序启动时才加载的库，`app_dyn` 的清单第一项就是 `libgreet.so`，篇二里只拷主程序不带库，它就起不来。形态不同，交付的时候要带的东西也不同，这一点咱们到发布那一环再说。

版本怎么认，笔者从一个常见的写法说起，语义化版本(Semantic Versioning)。规范最初由 Tom Preston-Werner 起草，现在的版本号是 2.0.0。它把版本号写成三段，主版本号、次版本号、修订号。本机 fmt 的 12.2.0 就是三段的样子，头文件里 `FMT_VERSION` 是 120200，库文件叫 `libfmt.so.12.2.0`，链接它的程序在清单上记的是 `libfmt.so.12`，带的是主版本号。

包怎么管，咱们眼下还没有标准可依。C++ 标准委员会（WG21）有一份提案，叫 C++ Ecosystem IS，打算把依赖和包管理写进国际标准。

库从哪来、版本怎么定，是第 2 章依赖与包管理的内容，咱们到那里再展开。库来了以后怎么用，归实践话题里讲配置文件和日志的篇目，它们排在持续集成之后，不占章号。

## 调试与剖析：程序跑得不对，或者跑得慢

调试这一环管的是程序的行为和您想的不一样。篇二里咱们把“你好，”改成“你好 ”，检查程序告诉了咱们结果不对：

```terminal
$ ./test_greet
greet("世界") 得到 "你好 世界！"，期望 "你好，世界！"
```

它说的是不对，没说为什么。要知道为什么，得让程序停在出事的地方，看一看当时每个变量是什么值。做这件事的工具是调试器，`gdb`、`lldb`，很多 IDE 的调试按钮底下调的也是它们。断点让程序停在某一行，单步让它一次走一行，看变量是停在半路的时候把值显示出来。放在 `greet` 这个例子上，咱们会把断点下在 `greet` 函数里拼字符串的那一行，程序停下来，看 `name` 的值，再看拼出来的结果，哪一步不对就出来了。调试器怎么用，是第 3 章调试的内容。

::: details 调试要用编出来带调试信息的程序
调试器能把机器码对回源码的行号和变量名，靠的是编译时写进可执行文件的调试信息，GCC 手册里说，调试信息由编译器按级别写进可执行文件。咱们调试的时候一般用不优化、带调试信息的构建，发布用另一个，两种构建怎么切换归第 1 章构建与 CMake。
:::

调试器要程序停下来才能看。有的时候程序不能停，或者问题只在跑了几分钟以后才出现，这时候咱们靠的是日志，程序一边跑一边把它做过的事写下来，出了事回过头去看。用 `std::cout` 也能往屏幕上打，日志库多出来的是级别、时间戳和写到哪去，出错的那几行可以从一大堆输出里挑出来。日志库的用法归实践话题里讲日志的篇目。

还有一类错误，咱们靠眼睛读代码是看不出来的。编译能过，跑也像是能跑，越界读数组，释放了还在用的内存，没初始化的变量。它们属于内存错误和未定义行为，未定义行为说的是标准没有规定结果该怎么样的写法。sanitizer 是编译器自带的一类检查，编的时候打开它，很多这类错误会在发生时被报出来。它的用法归第 5 章代码质量。

剖析管的是慢。程序能跑，只是慢。profiler 把程序跑的时间花在哪些函数上量出来，咱们才知道该改哪里，猜是猜不准的。剖析的入门在第 3 章调试里讲，深入在卷六，入口是 [性能思维与正确性前置][vol6-mindset]。

## 测试：把检查程序写成一套

篇二里那个 `test_greet.cpp` 已经是一个测试了，它调一次 `greet`，拿结果和期望比，不对就以 1 退出，查的是行为对不对。它是最朴素的一类，咱们把它中间那几行再看一眼：

```cpp
    if (got != want) {
        std::cerr << "greet(\"世界\") 得到 \"" << got << "\"，期望 \"" << want << "\"\n";
        return 1;
    }
```

咱们看这四行，它就是一个断言，断言的是 `got` 等于 `want`，不成立就打印、以 1 退出。

真实项目里的测试不止一个，咱们得把它们管起来。一个函数有几种输入，一个类有几种状态，加起来是几十上百个检查。手写的话，每个检查一个 `main`，或者一个 `main` 里排几十个 `if`，哪一个对应哪一个是看不出来的。测试框架做的事是把它们管起来：把检查组织成一个个有名字的用例，给每个检查一句断言，跑完出一份报告，哪一个过了，哪一个没过。框架里上面那四行写成一行，失败的信息由框架统一打印，不用每个检查自己写一遍。GoogleTest、Catch2、doctest，都是 C++ 的测试框架。

咱们再回头看篇二里的两次运行。改坏了，它以 1 退出，改回去，它打一行 `greet: ok`。测试做的另一件事是看着已经对的东西别再变坏，这样的检查一般叫回归测试。笔者改了 `greet` 的实现，哪怕只是换一种拼字符串的办法，也要跑一遍它，确认原来对的那次调用还对。测试怎么写成一套，是第 4 章测试的内容。

用例怎么分层，有一个流传很广的说法叫测试金字塔。多数人是通过 Mike Cohn 2009 年的书《Succeeding with Agile》知道它的，Martin Fowler 在 2012 年的文章里就是这么介绍的，他的概括是单元测试多做，界面的端到端测试少做。笔者把它理解成三层。底层是数量最多的单元测试，一个函数一个函数地查。往上是把几个单元合起来查的测试。再往上是整个程序从头到尾跑一遍的测试。越往上数量越少，跑得越慢。`test_greet.cpp` 属于最底层。

底层的测试跑得快，每一次提交都跑得起。上层的测试慢，不适合每一次提交都跑。哪一层放在哪一圈里跑，咱们学测试和持续集成两章的时候会碰到。

## 代码质量：机器能查的交给机器

代码质量查的是好不好维护，人读起来费不费劲，改起来安不安全。程序能不能跑归前面几环。头一样是格式化。咱们用 clang-format 把 `test_greet.cpp` 分别按三种格式排过，排出来的三份存成 `f_file.cpp`（按本仓库的 `.clang-format`）、`f_google.cpp` 和 `f_gnu.cpp`，拿第一份去比另外两份，也和原文件比一次：

```terminal
$ diff f_file.cpp test_greet.cpp | grep -c '^[<>]'
0
$ diff f_file.cpp f_google.cpp | grep -c '^[<>]'
17
$ diff f_file.cpp f_gnu.cpp | grep -c '^[<>]'
20
```

和本仓库的格式比是 0 行，说明这个文件本来就是按仓库的 `.clang-format` 排的。和 Google 的格式比，17 行，和 GNU 的格式比，20 行。看改动前后两个版本的差别，用的工具是 Git。咱们换成 Google 的格式再改同一行逻辑，用 Git 比，统计变成：

```text
 1 file changed, 9 insertions(+), 8 deletions(-)
```

咱们看数字，9 行增，8 行删，改动的还是那一行，真正的改动淹没在格式里。格式的好处是它完全可以由机器决定，工具认一份配置文件，人就不必再争大括号放哪、缩进几个空格，评审的人也不必在格式里找逻辑。

另一样是编译器的警告，咱们也见过它一声不吭的样子。篇二里那个没用的参数 `factor`，不加选项编译器什么都不说，加了 `-Wall -Wextra` 它才说出来：

```text
warn.cpp:1:26: warning: unused parameter ‘factor’ [-Wunused-parameter]
```

编译器的警告是最便宜的一层检查。再往上一层叫静态分析，clang-tidy 是常见的一个，它的文档说它是一个基于 clang 的 C++ 检查工具，用来诊断和修复典型的编程错误，比如风格问题、误用接口、能靠静态分析推出来的缺陷。咱们数过的 fmt 仓库，根目录就放着一个 `.clang-tidy`。格式化、静态分析、sanitizer 是第 5 章代码质量的内容。

机器查不了的那部分，靠人看，叫评审。笔者把它理解成另一种检查：一个人的改动，另一个人读过再合进去，读的人看的是机器看不出来的东西，名字取得对不对，做法有没有更简单的。

## 持续集成与发布：让整条线自己转

前面几个环节，咱们说的都是一个人在自己电脑上做的事。持续集成把它们搬到了一个所有改动都会经过的地方。回到开头 Fowler 的定义，每一次合并都要由一次自动化的构建来验证，构建里包括测试。做这件事的服务器或者服务，就是持续集成系统。

一次运行通常是这样的，咱们跟着一次提交走一遍。有人提交了代码，系统把代码拿下来，在一个干净的环境里构建，跑测试，结果通知给提交的人。哪一步没过，提交的人就得回头处理。以极限编程和 JUnit 闻名的 Kent Beck 有一句话，Fowler 在同一篇文章里引了，意思是没有人有比修好构建更优先的任务。构建坏了，所有人手上最要紧的活就是修它。持续集成怎么搭，是第 6 章持续集成与发布的内容。

发布也在第 6 章。篇二最后一步咱们看到，交出去的是一组文件，`hello` 加上它清单上的库。`hello` 自己记着一份清单：

```terminal
$ readelf -d hello | grep NEEDED
 0x0000000000000001 (NEEDED)             Shared library: [libstdc++.so.6]
 0x0000000000000001 (NEEDED)             Shared library: [libm.so.6]
 0x0000000000000001 (NEEDED)             Shared library: [libgcc_s.so.1]
 0x0000000000000001 (NEEDED)             Shared library: [libc.so.6]
```

清单上的库它不随身带，指望的是对方的电脑上有，版本还要够。篇二里咱们只拷了主程序过去，它连启动都没启动起来：

```text
./app_dyn: error while loading shared libraries: libgreet.so: cannot open shared object file: No such file or directory
```

所以咱们说，发布这一环管的就是把这些文件打成包，放到用的人拿得到的地方，并且每一次发布都能说清楚里面是哪个版本的什么。静态库和共享库的取舍也在这里。篇二里试过把运行库塞进可执行文件，两个档位的体积是这样的：

```terminal
$ ls -l hello hello_semi hello_static | awk '{print $5, $9}'
30792 hello
1560272 hello_semi
2524984 hello_static
```

两个档位咱们分开说。只塞 C++ 运行库的 `hello_semi` 是 `hello` 的 50 倍多，全塞的 `hello_static` 是 82 倍左右。塞进去，对方的电脑上有没有这些库就不重要了。说完全不重要的是 `hello_static`，`hello_semi` 的清单上还剩 `libm`、`libc` 和加载器自己。

比“谁来构建都一样”更高的要求是可重复构建，篇二末尾提过它的定义，咱们把 reproducible-builds.org 的原句放在这里：

> A build is reproducible if given the same source code, build environment and build instructions, any party can recreate bit-by-bit identical copies of all specified artifacts.

翻成中文：给定同样的源代码、构建环境和构建指令，任何一方都能重新做出所有指定产物的逐位相同的副本。咱们前面写的 `Makefile`，做到的是谁来构建，跑的都是同一条命令。离在任何一台电脑上都做出逐位相同的文件，还差着构建环境这一层。同样的源码在不同的环境里会编出不同的字节，时间戳是最大的来源。做到以后，别人拿着同样的源码、构建环境和构建指令，也能做出逐位相同的文件。

## 横在底下的事

图里用虚线连着每一环的是版本控制。少了它，上面画的线就断了。没有同一份代码，持续集成没有东西可构建。没有每一次改动的记录，评审没有对象，篇二里只改一行时的那 1 增 1 删也就无从看起。篇一里笔者只说了一句，Git 管源码，构建出来的东西不进版本库。

还有几样和版本控制一样，每一环都靠它们。咱们一个个看。

- 可重复构建让发布出去的东西能被别人照样做出来。
- 自动化让测试、静态分析这些检查都能一条命令跑完，持续集成才有东西可调。
- 文档把依赖怎么装、构建怎么跑、测试在哪写在仓库里，换一个人来也能照着做。

咱们把开头画的线再过一遍。这三样不产出任何一个环节的结果，少一样，线上不会立刻报错，只是过一阵子，某个人会发现自己在替机器记事，那正是导论从第一步开始往外交的东西。

## 这一卷怎么读

这一卷从第 0 章数到第 6 章。第 0 章就是您正在读的三篇导论。第 1 章讲构建与 CMake，第 2 章讲依赖与包管理，第 3 章讲调试，第 4 章讲测试，第 5 章讲代码质量，格式化、静态分析、sanitizer 都在那一章，第 6 章讲持续集成与发布。方法讲完，实践话题里讲配置文件和日志的篇目拿真库用一遍，它们不占章号。开头画的线上的环节和章不是一对一的，持续集成和发布都在第 6 章，剖析的入门在第 3 章、深入在卷六，实践话题不在线上。

三条路径，看您从哪里来：

- 顺着读下来的读者，照侧栏的顺序走，每一章靠前的几篇读过就可以进下一章，标着进阶的等遇到问题再回来，具体的清单在[卷七首页][vol7-index]。
- 已经有工程经验的读者，按问题查漏，哪一环不顺就翻哪一章，不必从头读。
- 准备去卷八做嵌入式的读者，除了顺着读下来的，第 1 章标着进阶的交叉编译与工具链文件、链接器实践两篇要读，它们在卷八用得上。

这一卷回答的是工具是什么、怎么用、解决什么问题。您要是想拿这些工具从零做一个完整的项目，去姊妹仓库 engineering_cpp：<https://github.com/Awesome-Embedded-Learning-Studio/engineering_cpp>。

本卷的示例按 C++20 写。您在两篇里看到的输出，是笔者在下面这套环境里跑出来的：

| 工具         | 版本                                            |
| ------------ | ----------------------------------------------- |
| 操作系统     | Linux 6.18.33.2-microsoft-standard-WSL2，x86_64 |
| GCC          | 16.2.1                                          |
| Clang        | 23.1.3                                          |
| GNU Make     | 4.4.1                                           |
| clang-format | 23.1.3                                          |
| GNU ld       | 2.47                                            |
| CMake        | 4.4.4                                           |
| fmt          | 12.2.0                                          |

示例都在 `code/examples/vol7/` 下，您可以边读边跑。第 1 章构建与 CMake，入口是 [CMake 是什么][what-is-cmake]。

## 参考资料

- [Martin Fowler，Continuous Integration][fowler-ci]，持续集成的定义和 Kent Beck 那句话的出处。
- [Wikipedia，Kent Beck][kent-beck]，以极限编程和 JUnit 闻名。
- [CMake 手册，cmake(1)][cmake-manual]，CMake 是跨平台构建系统生成器的命令行入口。
- [CMake 官方历史页][cmake-history]，CMake 在 2000 年为 ITK 项目而做。
- [GNU Make 手册][make-manual]，Make 靠文件的最后修改时间决定哪些文件要更新。
- [Ninja 手册][ninja-manual]，Ninja 接收文件的依赖关系，突出的目标是快。
- [Program Library HOWTO][program-library-howto]，静态库和共享库各是什么。
- [vcpkg 的 README][vcpkg-readme]和 [Conan 的 README][conan-readme]，两个 C++ 包管理器的定位。
- [Catch2 的 README][catch2-readme]、[clang-tidy 文档][clang-tidy-doc]、[clang-format 文档][clang-format-doc]，测试框架和两种检查工具的定位。
- [semver.org，语义化版本 2.0.0][semver]。
- [Martin Fowler，Test Pyramid][fowler-pyramid]，2012 年 5 月 1 日。
- [reproducible-builds.org，可重复构建的定义][repro-def]，以及[讲时间戳的一页][repro-timestamps]。
- [GNU binutils 手册，nm][binutils-nm]，`nm` 列的是目标文件里的符号。
- [WG21 P2656，C++ Ecosystem IS][p2656]。
- [engineering_cpp][engineering-cpp]，姊妹仓库。

[what-is-cmake]: ../chapter01-cmake-fundamentals/01-what-is-cmake.md
[ch00-index]: ../chapter01-cmake-fundamentals/index.md
[vol6-mindset]: ../../vol6-performance/ch00-performance-mindset/index.md
[vol7-index]: ../index.md
[fowler-ci]: https://martinfowler.com/articles/continuousIntegration.html
[kent-beck]: https://en.wikipedia.org/wiki/Kent_Beck
[cmake-manual]: https://cmake.org/cmake/help/latest/manual/cmake.1.html
[cmake-history]: https://cmake.org/history/
[make-manual]: https://www.gnu.org/software/make/manual/make.html
[ninja-manual]: https://ninja-build.org/manual.html
[program-library-howto]: https://tldp.org/HOWTO/Program-Library-HOWTO/static-libraries.html
[vcpkg-readme]: https://github.com/microsoft/vcpkg
[conan-readme]: https://github.com/conan-io/conan
[catch2-readme]: https://github.com/catchorg/Catch2
[clang-tidy-doc]: https://clang.llvm.org/extra/clang-tidy/
[clang-format-doc]: https://clang.llvm.org/docs/ClangFormat.html
[semver]: https://semver.org/
[fowler-pyramid]: https://martinfowler.com/bliki/TestPyramid.html
[repro-def]: https://reproducible-builds.org/docs/definition/
[repro-timestamps]: https://reproducible-builds.org/docs/timestamps/
[binutils-nm]: https://sourceware.org/binutils/docs/binutils/nm.html
[p2656]: https://wg21.link/P2656
[engineering-cpp]: https://github.com/Awesome-Embedded-Learning-Studio/engineering_cpp
