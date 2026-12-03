---
title: "Modern CMake 项目结构：目录怎么摆，CMakeLists 怎么分"
description: "把平目录工程重摆成一个多目录骨架：根 CMakeLists 只管全局，src、app、tests、include 各管一摊，include 靠 PUBLIC 递给使用者，源文件显式列出不用 GLOB"
chapter: 7
order: 5
tags:
  - host
  - cpp-modern
  - intermediate
  - CMake
difficulty: intermediate
platform: host
cpp_standard: [20]
reading_time_minutes: 17
prerequisites:
  - "vol7 ch00 01: CMake 是什么——构建系统生成器的两段式流水线"
  - "vol7 ch00 02: Target 心智模型——把 target 当对象，PUBLIC/PRIVATE/INTERFACE 是使用需求"
  - "vol7 ch00 03: 依赖与 C++ 标准——find_package 和 cxx_std_NN 的现代写法"
  - "vol7 ch00 04: CMakePresets.json——从 cmake -D 老式到 --preset 可复现"
related:
  - "交叉编译与 CMake"
  - "库的安装与分发"
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# Modern CMake 项目结构：目录怎么摆，CMakeLists 怎么分

前四篇咱们摆工程，全摆在同一个目录里。01 的最小工程是根上一份 CMakeLists.txt 加一个 main.cpp，03、04 的示例也是平的。02 进了半步，头文件进了 include/，实现进了 src/，但 fmt、mylib、app 三个 target 的配置，还是挤在根上的 CMakeLists.txt 里，谁都能读到谁。

这一篇咱们把 greet 摆成一个多目录的骨架。目录怎么分、每个目录放什么、CMakeLists 拆成几份、每份管到哪，摆完跑一遍构建和测试，最后处理一个每个工程都会遇到的选择：源文件是一个个列出来，还是让 `file(GLOB)` 去目录里采。您读完手里就有一个能照着搭的骨架，自己的小项目可以直接摆进去。

## 平铺的单目录，到头了

平目录工程在两三个文件的时候没什么问题，01 的 CMakeLists.txt 和 main.cpp 两个文件摆在一个目录里反而清爽。麻烦从文件变多开始。导论里咱们把 greet 从一个 main.cpp 拆成 main.cpp、greet.cpp、include/greet.h 的时候，要记的事就涨成了一堆：编哪几个文件、头文件在哪个目录、哪个 .o 过期了（[文件变多了，要记的事跟着变][intro-files]）。那会儿靠命令行手敲，目录平着，这些事没有各自的家，全凭脑子记。

CMake 接手之后，要记的事写进了 CMakeLists.txt，可目录还是平的。02 的工程走了半步，include/、src/、fmt/ 分了目录，配置却全在根上一份文件里。一百行的时候还读得下去，三百行的时候您想给测试加一个可执行，得在三个不相干的 target 配置中间找位置，插进去以后还要回头查有没有顺带改坏别人。改的是一处，要担心的却是整份文件。

所以分家要分两层。目录一层，让文件按角色归堆，库的、可执行的、测试的、对外的头文件，各回各的目录。CMakeLists 一层，让配置跟着目录走，每个目录里的 target 由那个目录自己的 CMakeLists.txt 管。CMake 给的机制是一条命令：`add_subdirectory()`。下面咱们把 greet 实际摆一遍。

## 把 greet 摆进四个目录

骨架工程放在仓库示例的 code/examples/vol7/cmake-fundamentals/05-project-structure/ 目录下，咱们用 find 把它的文件全部列出来，一共八份：

```terminal
$ find . -type f | sort
./app/CMakeLists.txt
./app/main.cpp
./CMakeLists.txt
./include/greet/greet.h
./src/CMakeLists.txt
./src/greet.cpp
./tests/CMakeLists.txt
./tests/test_greet.cpp
```

按角色归堆：根上一份 CMakeLists.txt 管全局。src/ 放库的实现，tests/ 放测试，app/ 放可执行，include/ 放对外的头文件，greet.h 住在 include/greet/ 里，按库名多分了一层。三个子目录各自带一份 CMakeLists.txt，管自己目录里的 target。咱们从根上的 CMakeLists.txt 看起，全部内容八行：

```cmake
cmake_minimum_required(VERSION 3.20)
project(greet_proj LANGUAGES CXX)

add_subdirectory(src)
add_subdirectory(app)

include(CTest)
add_subdirectory(tests)
```

cmake_minimum_required 和 project 两行，您在 [CMake 是什么][what-is-cmake] 里逐行读过：声明工程需要的最低 CMake 版本，给工程起名 greet_proj，声明用 C++。真正新的是 `add_subdirectory`。拿 `add_subdirectory(src)` 来说，CMake 跑去读 src/ 里的 CMakeLists.txt，那个目录里定义的 target 就进了整个工程，app 和 tests 同理。`include(CTest)` 引入 CTest 模块，它排在 `add_subdirectory(tests)` 前面，tests 里登记的测试才能进 ctest 的清单。数下来，根文件里没有一行 `add_library`、`add_executable`，库和可执行的定义全部下沉到子目录，根上只留全局的事：版本声明、工程命名、把哪些目录挂进来。

接着看 src/ 的两份文件。咱们把 src/CMakeLists.txt 的全部内容贴出来：

```cmake
add_library(greet greet.cpp)

target_include_directories(greet PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/../include")
```

`add_library(greet greet.cpp)` 造库 target，源文件显式列在括号里，眼下只有一个 greet.cpp。它没写 STATIC 还是 SHARED，默认编成哪一种，构建输出会直接告诉您，往下贴构建输出时能看到。第二行把 include 目录挂到 greet 的 PUBLIC 上。`CMAKE_CURRENT_SOURCE_DIR` 是个内建变量，展开成当前 CMakeLists.txt 所在目录的绝对路径，也就是 src/。`../include` 就是从 src/ 出发往上一层，指到工程根的 include/。02 里咱们写 `target_include_directories(mylib PUBLIC include)` 时，库的定义和 include/ 都在工程根，直接写目录名就行。现在定义库的文件搬进了 src/，路径就得从 src/ 的位置出发去写。

咱们接着贴 src 的实现 greet.cpp：

```cpp
#include "greet/greet.h"

std::string greet(const std::string& name) {
    return "你好，" + name + "！";
}
```

头文件 include/greet/greet.h，咱们也一起贴出来：

```cpp
#pragma once

#include <string>

std::string greet(const std::string& name);
```

实现和头文件的内容您都见过，导论里就长这样，新东西只有位置：greet.h 住进了 include/greet/，按库名多分了一层。多了这层，代码里写的 `#include "greet/greet.h"` 从工程根的视角读，路径自带库的名字。哪天工程里有了第二个库，头文件放它自己名字的子目录里，include/ 根上不会出现两个库抢同一个文件名的事。

咱们再看 app/CMakeLists.txt：

```cmake
add_executable(greet_app main.cpp)

target_link_libraries(greet_app PRIVATE greet)
```

内容就两行，您在 02 里见过同款：定义可执行 target greet_app，链接 greet。

app 的 main.cpp，咱们也贴出来：

```cpp
#include <iostream>

#include "greet/greet.h"

int main() {
    std::cout << greet("世界") << '\n';
    return 0;
}
```

咱们贴完看一眼 include 那行，跟导论那时候比，它变了：main.cpp 包含的头文件从 `greet.h` 换成了 `greet/greet.h`，多出来的 `greet/`，正是头文件新住的那层子目录。

咱们把 tests/CMakeLists.txt 也贴出来：

```cmake
add_executable(test_greet test_greet.cpp)

target_link_libraries(test_greet PRIVATE greet)

add_test(NAME smoke COMMAND test_greet)
```

tests 的前两行您一看就眼熟，跟 app 一样：定义可执行 target，链接 greet。第三行 `add_test` 是新面孔，`add_test(NAME smoke COMMAND test_greet)` 把 test_greet 登记成一个名叫 smoke 的测试，交给 ctest 管理。

咱们最后贴 tests/test_greet.cpp：

```cpp
#include <iostream>

#include "greet/greet.h"

int main() {
    const std::string want = "你好，世界！";
    const std::string got = greet("世界");
    if (got != want) {
        std::cerr << "greet(\"世界\") 得到 \"" << got << "\"，期望 \"" << want << "\"\n";
        return 1;
    }
    std::cout << "greet: ok\n";
    return 0;
}
```

test_greet.cpp 跟导论里的检查程序只差一行 include：导论版写的是 `greet.h`，这里跟着头文件的新住处写成了 `greet/greet.h`，和上面 main.cpp 的变化是同一回事。其余您在导论里都读过：调一次 `greet("世界")`，结果跟期望值比，一样就打一行 `greet: ok` 返回 0，不一样就把两个值都打出来返回 1。返回码就是后面 ctest 判断测试过没过的凭据。

八份文件过完了，咱们把它跑起来。下面的输出是笔者在一台 Linux x86_64（WSL2）上跑的，GCC 16.2.1，CMake 4.4.4，Ninja 1.13.2，跟导论那篇用的同一台电脑。configure：

```terminal
$ cmake -B build -G Ninja
-- The CXX compiler identification is GNU 16.2.1
-- Detecting CXX compiler ABI info
-- Detecting CXX compiler ABI info - done
-- Check for working CXX compiler: /usr/sbin/c++ - skipped
-- Detecting CXX compile features
-- Detecting CXX compile features - done
-- Configuring done (0.3s)
-- Generating done (0.0s)
-- Build files have been written to: /tmp/cmake-struct.Veamoe/greet_proj/build
```

这段您在 01 里逐行读过：摸编译器的底、写缓存、生成构建文件。差异都在小处：编译器从 GCC 16.1.1 升到了 16.2.1，构建树那次落在 /tmp/cmake-demo，这次在 /tmp/cmake-struct.Veamoe 下的 greet_proj，耗时也从 0.2 秒变成 0.3 秒。构建：

```terminal
$ cmake --build build
[1/6] Building CXX object src/CMakeFiles/greet.dir/greet.cpp.o
[2/6] Building CXX object app/CMakeFiles/greet_app.dir/main.cpp.o
[3/6] Building CXX object tests/CMakeFiles/test_greet.dir/test_greet.cpp.o
[4/6] Linking CXX static library src/libgreet.a
[5/6] Linking CXX executable tests/test_greet
[6/6] Linking CXX executable app/greet_app
```

六步：三次编译，三次链接。前面 add_library 留下的问题在这行有了答案，`Linking CXX static library src/libgreet.a`，没写类型的 add_library 默认产出静态库。步骤里的路径前缀也值得咱们读一读：greet.cpp.o 编进了构建树的 src/ 下，main.cpp.o 在 app/ 下，构建产物跟着 CMakeLists 的分目录走，源码树里一个新文件都不多出来，还是 01 讲过的 out-of-source 构建的路数。

构建完了，咱们把可执行跑起来：

```terminal
$ ./build/app/greet_app
你好，世界！
```

可执行去 build/app/ 下找，跟源码树的 app/ 对应。输出跟导论第一个程序一模一样：你好，世界！。同一句问候，从单文件、手敲 g++、平目录，一路走到库加可执行加测试的多目录，行为没变过。咱们再跑测试：

```terminal
$ ctest --test-dir build --output-on-failure
Test project /tmp/cmake-struct.Veamoe/greet_proj/build
    Start 1: smoke
1/1 Test #1: smoke ............................   Passed    0.00 sec

100% tests passed out of 1

Total Test time (real) =   0.00 sec
```

smoke 测试跑的是 test_greet，它以 0 退出，ctest 给它记 Passed。咱们什么都没改，再构建一次：

```terminal
$ cmake --build build
ninja: no work to do.
```

Ninja 说没有活要干。增量构建的判断粒度是单个文件，没动的源文件不重编。这套思路您在 01 讲 configure 缓存时见过，build 端是同一个逻辑。

骨架到此跑通了。咱们回头数一数它换来的东西：想删掉测试，把根 CMakeLists.txt 里 `include(CTest)` 和 `add_subdirectory(tests)` 两行注释掉，src 和 app 一点不受影响。想加一个 demo 可执行，新建个目录放进去，根上添一行 add_subdirectory，demo 的 CMakeLists 自己管自己。每个目录一个职责，每份 CMakeLists 一个范围，改动停在局部。

## include/ 为什么单独存在

app/main.cpp 写 `#include "greet/greet.h"`，可您在 app/ 目录下找不到叫 greet 的文件夹，greet.h 住在工程根的 include/greet/ 里。编译这一步凭什么过得去？靠的是 include 搜索路径。编译器拿到 `#include "greet/greet.h"` 这样的指令，会到自己被告知的搜索路径里去找。app 这个 target 的搜索路径，来自 src/CMakeLists.txt 里那行：

```cmake
target_include_directories(greet PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/../include")
```

[Target 心智模型][target-model] 讲使用需求的时候，咱们实测过 PUBLIC 的传播：mylib 把 include 标成 PUBLIC，下游 app 的编译命令里就多出一条 `-I.../include`，PRIVATE 的 fmt 就没有。骨架里是同一件事：greet 把自己的 include/ 挂在 PUBLIC 上，等于声明“我编译要用它，链接我的人也要用”。app 用 `target_link_libraries(greet_app PRIVATE greet)` 链接 greet，greet 的 PUBLIC 部分顺着链接流过来，greet_app 的编译命令里，就有了指向骨架根 include/ 的搜索路径。tests 同理，test_greet 链接 greet，同一条 PUBLIC 路径流过来，test_greet.cpp 里那句 `#include "greet/greet.h"` 也是这么找到头文件的。

咱们把整条链从头到尾过一遍。include/ 目录收对外的头文件。src/CMakeLists.txt 里 PUBLIC 把这个目录挂到 greet 上。app 和 tests 链接 greet，路径作为使用需求传给它们。它们源文件里写 `#include "greet/greet.h"`，编译器在传过来的路径里找到 include/greet/greet.h。链条上没有一环靠文件碰巧在旁边。

想亲手验证它，办法 02 里都示范过：换个 Generator 配一遍 Unix Makefiles，读 app 的 flags.make，`CXX_INCLUDES` 里能看到指向 include/ 的 `-I`。想把这件事反过来验证，把 src/CMakeLists.txt 里那行 PUBLIC 改成 PRIVATE，app 的 main.cpp 立刻编不过。报错您在导论里见过两次，就是那个 fatal error: No such file or directory，文件名这回从 greet.h 变成了 greet/greet.h，跟着 #include 里写的路径走。您拿现在的骨架，两个实验都能亲手做一遍，本篇不重跑，机制在 02 的传播实测里已经摆明白了。

include/ 单独一个目录，服务的就是上面的链条：它把对外的头文件从实现里分出来，给 PUBLIC 一个明确的挂点。往后库里要是有实现用的内部头文件，咱们把它放在 src/ 里跟着实现走，不进 include/。对外一套、对内一套，边界就是目录本身。

## 测试怎么挂进 ctest

ctest 的输出上面已经贴过，咱们把背后三样东西的配合分别看一下：根 CMakeLists.txt 里的 `include(CTest)`，tests/CMakeLists.txt 里的 `add_test`，终端里的 ctest 命令。

`include(CTest)` 引入 CTest 模块，它在根文件里的位置咱们得多说一句：CMake 顺着根文件往下执行，轮到 `add_subdirectory(tests)` 去读 tests 目录的时候，CTest 已经开着了，tests 里那句 add_test 是在开好的机制里登记的。tests/CMakeLists.txt 里的登记就是最后那行：

```cmake
add_test(NAME smoke COMMAND test_greet)
```

CMake 手册给 add_test 的语法行是 `add_test( NAME <name> COMMAND <command> [ <arg>... ] ... )`，说明只有一句 `Adds a test called <name>`，登记一个叫 <name> 的测试。咱们这行里，名字是 smoke，命令是 test_greet。

咱们跑测试用的命令是 `ctest --test-dir build --output-on-failure`。`--test-dir build` 告诉 ctest 去哪个构建目录找登记过的测试，不用 cd 进 build 再敲。输出咱们再读一遍：`Start 1: smoke` 里 1 是编号，smoke 是名字。`1/1 Test #1: smoke ... Passed`，一个测试，通过。最后两行是汇总，`100% tests passed out of 1`，一个测试里通过一个，总耗时 0.00 秒。

ctest 看的是测试命令的退出码，咱们这个 test_greet 正常时以 0 退出，上面输出里的 Passed 就是它换来的。测试本身没干重活，快到量不出耗时。

这里咱们停一下，看 add_test 和 target 的关系。test_greet 本身是个平平无奇的可执行 target，add_executable 造的，跟 greet_app 一个待遇：链接 greet、有自己的源文件。add_test 没有造任何东西，它只是在 ctest 的登记表里添了一行“名字叫 smoke，跑 test_greet”。测试和普通可执行在 CMake 眼里是同一类 target，要不要进 ctest 的表，是 add_test 一行说了算。

include(CTest) 也能做成开关，咱们把它和 `add_subdirectory(tests)` 一起包进 option 的条件里，configure 时用 -D 选择编不编测试，不需要测试的机器可以整个跳过。这个写法本篇不展开。

## 源文件要显式列出来

骨架里 src/CMakeLists.txt 的 `add_library(greet greet.cpp)`，把源文件一个个列在括号里。文件只有一个的时候没人觉得这写法怎么样，等 src/ 里有十个八个 .cpp，诱惑就来了：用 `file(GLOB)` 把目录里的源文件全采进来，加文件连 CMakeLists 都不用动。这个诱惑值不值，咱们实测一遍。

咱们把骨架复制一份做实验，下面输出里的 glob_proj 就是它。src/CMakeLists.txt 换成 GLOB 写法：

```cmake
file(GLOB GREET_SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/*.cpp")
add_library(greet ${GREET_SOURCES})

target_include_directories(greet PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/../include")
```

`file(GLOB ...)` 把匹配到的文件列表收进变量，这里收的是 src/ 下所有 .cpp，add_library 拿这个变量当源文件清单。咱们清掉 build 重新构建：

```terminal
$ rm -rf build && cmake -B build -G Ninja > /dev/null && cmake --build build
[1/6] Building CXX object src/CMakeFiles/greet.dir/greet.cpp.o
[2/6] Linking CXX static library src/libgreet.a
[3/6] Building CXX object tests/CMakeFiles/test_greet.dir/test_greet.cpp.o
[4/6] Building CXX object app/CMakeFiles/greet_app.dir/main.cpp.o
[5/6] Linking CXX executable app/greet_app
[6/6] Linking CXX executable tests/test_greet
```

咱们把步骤数一数，六步，产物跟骨架那次一样，顺序有差别：greet.cpp.o 编完，libgreet.a 就链上了，骨架那次是三个编译连着做完，才轮到链接。

省事的部分到这里就演示完了，下面看代价。咱们往 src/ 里加一个新文件 extra.cpp，里面定义一个新函数 shout，app/main.cpp 里也添一行调用它。CMakeLists 一个字不动，直接构建（输出里 main.cpp 的编译报错跟 GLOB 无关，节选掉了）：

```terminal
$ cmake --build build
[1/2] Building CXX object app/CMakeFiles/greet_app.dir/main.cpp.o
ninja: build stopped: subcommand failed.
```

节选掉的那段报错是 `'shout' was not declared in this scope`，这次实验顺手造成的：shout 的声明不在 main.cpp 包含的头文件里，main.cpp 编不过。它跟 GLOB 没关系，咱们不拿它当证据。证据是构建排的步骤：[1/2]，总共两步，编 main.cpp 一步，链接 greet_app 一步。编译 extra.cpp 的步骤不在清单里，构建系统根本不知道这个文件来了。

为什么不知道？咱们回到 configure 那一步看。GLOB 是在 configure 的时候展开的：CMake 读到 `file(GLOB ...)` 那行，把当时目录里有的 .cpp 列成清单，写进构建文件，清单从那一刻起固定下来。extra.cpp 是 configure 之后才出现的，CMakeLists.txt 又一个字没改，构建系统手里的清单还是旧的，它没有收到任何信号，不知道该回去重新问一遍 CMake。

那咱们重新 configure 一次再看：

```terminal
$ cmake -B build -G Ninja
-- Configuring done (0.0s)
-- Generating done (0.0s)
-- Build files have been written to: /tmp/cmake-struct.Veamoe/glob_proj/build

$ cmake --build build
[1/5] Building CXX object src/CMakeFiles/greet.dir/extra.cpp.o
[2/5] Linking CXX static library src/libgreet.a
[3/5] Building CXX object app/CMakeFiles/greet_app.dir/main.cpp.o
[4/5] Linking CXX executable tests/test_greet
ninja: build stopped: subcommand failed.
```

（main.cpp 那个报错原样还在，同样节选掉了。）extra.cpp.o 这回出现在第一步，GLOB 在这次 configure 里重新展开，新文件进了清单。同一份 CMakeLists，同一个新文件，构建步骤里有没有它，差别只在中间有没有重新 configure。01 讲两段式流水线时跟咱们说过，configure 只在改了 CMakeLists.txt、加新文件、切换 Generator 时才需要重跑，GLOB 把加文件这件事从 CMakeLists.txt 上摘掉了，重跑的信号也就没了。

咱们不是头一个这么看的。CMake 手册在 file() 命令的文档里明说了不推荐，原文整段贴在这里：

> We do not recommend using GLOB to collect a list of source files from your source tree. If no CMakeLists.txt file changes when a source is added or removed then the generated build system cannot know when to ask CMake to regenerate. The CONFIGURE_DEPENDS flag may not work reliably on all generators, or if a new generator is added in the future that cannot support it, projects using it will be stuck. Even if CONFIGURE_DEPENDS works reliably, there is still a cost to perform the check on every rebuild.

手册这段话给了三层理由。第一层就是咱们刚才实测到的：源文件增删时 CMakeLists.txt 没变，生成的构建系统不知道该让 CMake 重新生成。第二层说 CONFIGURE_DEPENDS，这个标志不是在所有生成器上都可靠。第三层是开销：就算它工作可靠，每次重建还要付一遍检查。手册在同一页给了它的语法行，`file( GLOB <variable> [ LIST_DIRECTORIES true | false ] [ RELATIVE <path> ] [ CONFIGURE_DEPENDS ] <globbing-expressions> )`，CONFIGURE_DEPENDS 是个可选标志。它到底怎么工作，咱们这一回把实验完整跑一遍，每一步都摆在明处。

咱们再复制一份骨架做实验，下面输出里的 glob_full 就是它，跟骨架唯一的差别是 src/CMakeLists.txt：

```cmake
file(GLOB GREET_SOURCES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/*.cpp")
add_library(greet ${GREET_SOURCES})

target_include_directories(greet PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/../include")
```

咱们从干净状态开始。configure 的输出跟上面骨架那次一行行对应，摸底和 Generating 那几行您已经见过，节选在这儿。构建的输出有了变化，开头多出一行：

```terminal
$ cmake -B build -G Ninja
-- Configuring done (0.2s)
-- Build files have been written to: /tmp/cmake-globfull2.fnZ2bD/glob_full/build

$ cmake --build build
[0/2] Re-checking globbed directories...
[1/7] Building CXX object src/CMakeFiles/greet.dir/greet.cpp.o
[2/7] Linking CXX static library src/libgreet.a
[3/7] Building CXX object tests/CMakeFiles/test_greet.dir/test_greet.cpp.o
[4/7] Building CXX object app/CMakeFiles/greet_app.dir/main.cpp.o
[5/7] Linking CXX executable tests/test_greet
[6/7] Linking CXX executable app/greet_app

$ ./build/app/greet_app
你好，世界！
```

多出来的那行 `[0/2] Re-checking globbed directories...`，就是 CONFIGURE_DEPENDS 的直接代价：每次构建，Ninja 开工前都要回头检查一遍 GLOB 覆盖的目录，看清单有没有变。咱们这次清单没变，检查完它接着干原来的活。

现在咱们重做加文件实验。往 src/ 加一个新文件 extra.cpp，内容是这样：

```cpp
#include "greet/greet.h"

std::string shout(const std::string& name) {
    return greet(name) + "!!!";
}
```

咱们再改 app/main.cpp，把 shout 的声明加进来，main 里改调它：

```cpp
#include <iostream>

#include "greet/greet.h"

std::string shout(const std::string& name);

int main() {
    std::cout << shout("世界") << '\n';
    return 0;
}
```

shout 干的事您从代码里看得到：调 greet，把结果后面接三个感叹号。CMakeLists 照旧一个字不动，直接构建：

```terminal
$ cmake --build build
[0/2] Re-checking globbed directories...
-- GLOB mismatch!
The following files were added:
  +/tmp/cmake-globfull2.fnZ2bD/glob_full/src/extra.cpp
[1/2] Re-running CMake...
-- Configuring done (0.0s)
-- Generating done (0.0s)
-- Build files have been written to: /tmp/cmake-globfull2.fnZ2bD/glob_full/build
[0/4] Re-checking globbed directories...
[1/8] Building CXX object src/CMakeFiles/greet.dir/extra.cpp.o
[2/8] Linking CXX static library src/libgreet.a
[3/8] Linking CXX executable tests/test_greet
[4/8] Building CXX object app/CMakeFiles/greet_app.dir/main.cpp.o
[5/8] Linking CXX executable app/greet_app
```

咱们顺着输出往下读。开头照例 Re-checking，检查发现了清单变化，CMake 报出 GLOB mismatch，把新增的文件列出来。接着它自己重跑了一遍 CMake（`[1/2] Re-running CMake...`），重新生成构建文件。然后 extra.cpp.o 出现在编译步骤里，libgreet.a 重新链接，两个可执行也重新链接，编号到 [5/8] 收尾。咱们实际数到的是五条命令，跟分母的 8 对不上：Ninja 重跑过 CMake 之后，总数标注和实际执行的条数有出入。整个过程咱们没有碰过 configure，CONFIGURE_DEPENDS 让构建系统每回自己检查，发现变化自己重跑。运行结果：

```terminal
$ ./build/app/greet_app
你好，世界！!!!
```

问候后面多的三个感叹号，就是 shout 接上去的。从加文件、改调用，到新行为跑起来，咱们全程没有改 CMakeLists，也没有手动 configure。

代价呢？咱们什么都没改，再构建一次：

```terminal
$ cmake --build build
[0/2] Re-checking globbed directories...
ninja: no work to do.
```

没有活要干，Re-checking 却照旧跑了一遍，这就是手册三层理由里的第三层：就算 CONFIGURE_DEPENDS 工作可靠，每次重建开头都要付一遍检查的开销。咱们这个几步的小工程感觉不出，真实工程几百个构建步骤，一天构建几十回，每回开头都多一遍目录检查，再算上第二层它在生成器上的可靠性不保证，怎么选就清楚了。

所以咱们在本篇的骨架里把源文件显式列出来。`add_library(greet greet.cpp)` 的写法，加文件时要回 CMakeLists.txt 添一行，看上去比 GLOB 麻烦一步。麻烦的这行是给构建系统的信号：CMakeLists.txt 变了，01 说过 configure 因此重跑，新文件进清单，一次都不多。GLOB 把这行省掉，信号也一起省掉，只能靠 CONFIGURE_DEPENDS 每次构建时重新检查来补，补的时候还有开销和可靠性两处没底。显式列文件，构建系统从机制上就知道何时该重新生成，不用每回自己去看。

## 回头看这个骨架

摆完骨架、跑通构建、把源文件怎么列的问题处理完，咱们把前四篇的概念在这个骨架上对号入座。

第 1 篇的两段式流水线在这里也有座：configure 跑一回，把整个工程的构建文件生成好，之后咱们随时敲的都是 build。目录拆成了四份 CMakeLists，流水线还是同一条。

target 在子目录里定义。greet 在 src/CMakeLists.txt 里，greet_app 在 app/CMakeLists.txt 里，test_greet 在 tests/CMakeLists.txt 里。02 讲 target 私有、目录级命令是反模式，在平目录工程里，边界只落在命令选择上，用 `target_*` 不用 `include_directories()`。到了多目录结构，边界还落进了文件里：咱们想看 greet 的全部配置，打开 src/CMakeLists.txt 就行，三行，没有别人的事。

使用需求靠 PUBLIC 递。include/ 挂在 greet 的 PUBLIC 上，app 和 tests 链接它，头文件路径自动到位。include/ 单独存在，咱们是给对外的头文件一个固定的位置。安装和分发（install 规则、BUILD_INTERFACE、INSTALL_INTERFACE）归进阶篇“库的安装与分发”，本篇的 `target_include_directories` 只用 PUBLIC 加相对路径的写法，构建期够用。

preset 文件放根目录。第 4 篇的 [CMakePresets.json][presets] 也住在工程根，跟根 CMakeLists.txt 平级。这个骨架要是用 preset，咱们 configure 时就敲 `cmake --preset` 而不是 `cmake -B build -G Ninja`，命令照旧从工程根出发。preset 描述的是整个工程怎么 configure，这是全局层面的事，所以它放根上，跟根 CMakeLists 的层级正好对得上。

骨架里的 greet 是咱们自己写的库，头文件和实现都在自己手里。真实工程还要接别人的库，fmt、spdlog 这些从包管理器来的依赖怎么进工程、装在哪、版本怎么锁，是第 2 章依赖与包管理的事。第 2 章这个章号是本篇正文里头一回出现，交代一下：这一卷的章从 0 编起，第 0 章是两篇导论，第 1 章讲构建与 CMake，就是您正在读的这一组（站点目录里这组文章叫 CMake 基础，是同一个章），往后一章一章排下去。您带着这个骨架进第 2 章，接别人的库跟接 greet 是同一种动作，03 里写过的 `target_link_libraries(app PRIVATE fmt::fmt)`，在链接关系上换一个 target。[依赖与 C++ 标准][find-package] 讲过的 `find_package` 怎么把别人的库找进来，PUBLIC 链怎么继续传，就是那一章要展开的。

## 配套示例

本文的骨架工程在仓库示例目录 code/examples/vol7/cmake-fundamentals/05-project-structure/，八份文件咱们在正文里逐字贴过：根 CMakeLists.txt，include/greet/greet.h，src/ 的 CMakeLists.txt 和 greet.cpp，app/ 的 CMakeLists.txt 和 main.cpp，tests/ 的 CMakeLists.txt 和 test_greet.cpp。

您进入该目录，正文里贴过的命令照着敲就能复现全部输出：`cmake -B build -G Ninja`，`cmake --build build`，`./build/app/greet_app`，`ctest --test-dir build`。什么都没改再敲一次 `cmake --build build`，就能看到 `ninja: no work to do.`。

想再动手，两个方向都值得一试。把 src/CMakeLists.txt 里那行 PUBLIC 改成 PRIVATE，重新 configure 再构建，app 立刻找不到 greet/greet.h，报的就是导论里那个 fatal error。或者把 add_library 里的源文件换成 `file(GLOB)` 采，加一个新 .cpp 直接构建，亲眼看一看新文件进不了构建步骤，GLOB 实验里那组对比就落到您自己手上了。

## 参考资料

- [CMake 手册，file() 命令][cmake-file]。GLOB 采源文件不推荐的原话整段引自这一页，CONFIGURE_DEPENDS 的语法行也在。
- [CMake 手册，add_test][cmake-add-test]。add_test 的语法行和说明句引自这一页。

[intro-files]: ../chapter00-engineering-intro/01-from-one-file-to-a-project.md
[what-is-cmake]: 01-what-is-cmake.md
[target-model]: 02-target-and-usage-requirements.md
[find-package]: 03-find-package-and-cxx-standard.md
[presets]: 04-cmake-presets.md
[cmake-file]: https://cmake.org/cmake/help/latest/command/file.html
[cmake-add-test]: https://cmake.org/cmake/help/latest/command/add_test.html
