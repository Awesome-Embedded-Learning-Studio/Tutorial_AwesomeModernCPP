---
title: "包管理全景"
description: "别人的库引进自己的工程有哪几条路：系统装好的、源码进树、构建时拉取、独立包管理器，每条路的定位、版本谁定、典型样子，以及选路要问的问题"
chapter: 7
order: 1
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
  - "vol7 engineering-intro 01: 从一个文件到用上一个库"
  - "vol7 ch00 03: 依赖与 C++ 标准——find_package 和 cxx_std_NN 的现代写法"
  - "vol7 ch00 05: Modern CMake 项目结构：目录怎么摆，CMakeLists 怎么分"
related:
  - "一个 C++ 项目从写完到交付"
  - "CMakePresets.json——从 cmake -D 老式到 --preset 可复现"
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 包管理全景

第 1 章走完，您手里有了一个多目录的骨架工程：greet 是库，greet_app 链接它，测试挂在 ctest 上，四份 CMakeLists.txt 各管各的目录。骨架里所有的代码都是咱们自己写的。真实的工程不是这样，打日志、读写配置、做字符串格式化，常用的库多半是别人写的。别人的库怎么进自己的工程，归第 2 章管。章号在这里交代一下：这一卷的章从 0 编起，第 0 章是三篇导论，第 1 章讲构建与 CMake（站点目录里那一组叫 CMake 基础），第 2 章就是本篇所在的章，站点目录里这一组叫依赖与包管理，往下一章一章排。

这一篇是地图。它回答一个问题：别人的库引进自己的工程，有哪几条路，每条路长什么样，选的时候要问什么。每条路咱们给定位和一小眼实物，任何一条的完整用法都不教。示例还是 fmt，导论和第 1 章一直是它，咱们接着用。

## 麻烦从哪来

底子在[从一个文件到用上一个库][intro-one]里已经打过。库是分开的两半，头文件交给编译器，二进制交给链接器。那篇里咱们亲手造过一次两半不配套的事故：greet-new 的头文件里多了一个两参数的重载，库还是旧源码编的，编译那一段一声不吭，到链接才报 undefined reference。库的两半要是不同步，报错会等到最后一环才出现。

fmt 那边，导论里咱们用的时候库是系统里装好的，咱们没问过它是谁装的。头文件里的 FMT_VERSION 是 120200，库文件叫 libfmt.so.12.2.0，两半对得上，是因为装包的人把两半一起装的。换一台电脑，这个库可能根本没装，也可能装的是别的版本。[一个 C++ 项目从写完到交付][to-delivery]把这些事归进依赖这一环，说它们本身是一件要管的事。

落到咱们自己动手接库，要管的事收成三个问题：库从哪来，是什么版本，两半谁来保证配套。第 2 章就沿着三个问题走。本篇把头一个问题的答案铺开成一张地图，第二个问题认一认版本号的读法，第三个问题看它在几条路里各有解法。三个问题在手，您选路的时候就知道该问什么。

三个问题不是凭空来的，每一个后面都拖着咱们见过的事故。库从哪来，拖着换一台电脑就可能没有的 fmt。是什么版本，拖着 120200 那个咱们说了不算的数。两半配套，拖着那个编译能过、链接报错的 greet-new。咱们把问题带着，去看路。

## 路有四条

引进别人的库，常见的有四条路。咱们摆一张表，每行是路、定位、版本谁定、典型样子，然后一条一条过。

| 路 | 定位 | 版本谁定 | 典型样子 |
| --- | --- | --- | --- |
| 系统里装好的 | 发行版的包管理器装好，CMake 用 `find_package` 找 | 发行版 | apt 装的 fmt 12.2.0，`find_package(fmt)` 拿到 `fmt::fmt` |
| 源码进树 | 库的源码拷进自己的仓库，跟着工程一起编 | 自己，仓库里是什么就是什么 | `greet.cpp` 和 `main.cpp` 一起交给 `g++` |
| 构建时拉取 | configure 时从网络把库的源码拉进构建树 | 自己，写在 CMakeLists.txt 里 | `FetchContent_Declare` 声明仓库和标签，或 `CPMAddPackage` 一行 |
| 独立包管理器 | 专门的工具替您把库装进它自己管的目录 | 自己，写在清单里 | vcpkg 或 Conan 的清单加 toolchain 文件 |

表怎么读咱们说一句：路是名字，定位说它是干什么的，版本谁定说决定权在谁手里，典型样子是一个能对上号的实物。后文咱们把系统里装好的简称系统路，把构建时拉取简称拉取路，源码进树和独立包管理器照表里的名字叫。构建时拉取那一行，读到“构建时拉取长什么样”的时候，咱们回来对。

头一条，系统里装好的。发行版的包管理器装的，Debian 系是 apt，Arch 是 pacman，macOS 上常是 brew。导论里的 fmt 就是这么来的，头文件进了 /usr/include/fmt，库进了 /usr/lib。CMake 找它的办法第 1 章讲过，[依赖与 C++ 标准][find-package]里 `find_package(fmt)` 干的就是这件事：装包时放下的配置文件被找到，工程里凭空多出一个 `fmt::fmt` 的导入 target。版本不归咱们管，发行版给什么，咱们用什么，导论那会儿是 12.2.0。

系统路还有一句要交代。有些发行版把运行库和开发用的头文件分成两个包，开发的那半带 -dev 或 -devel 后缀，只装了运行库的话，头文件不在机器上，`find_package` 也找不到。咱们哪天找不着包，头一条该查的就是装没装、装全没装全，[依赖与 C++ 标准][find-package]里列过排查路径。

再一条，源码进树。把库的源码拷进自己的仓库，跟自己的代码一起编。它最小的样子咱们早就用过：`greet.cpp` 和 `main.cpp` 一起交给 `g++`，[从一个文件到用上一个库][intro-one]里就是这么跑起来的，区别只是两个文件都出自咱们自己之手。第 1 章的[Target 心智模型][target-model]里那个示例工程也做过同款的事，工程里的 fmt/ 目录放着一份模拟第三方库的极简实现，当库用、跟着工程一起编。两半配套在这一路里是天然的：两半都是同一份源码编出来的。代价也直白，仓库背着库的全部源码，升级要自己去取新版换掉旧的，换完还得自己验一遍。

另一条，构建时拉取。CMake 自带一个模块，叫 FetchContent，咱们来看手册给它的定位原句：

> This module provides commands to populate content at configure time or as part of the calling script.

咱们翻成中文，大意是：这个模块提供一批命令，在 configure 的时候或者作为调用脚本的一部分，把内容填充进来。库的地址和版本写在 CMakeLists.txt 里，configure 时从网络把源码拉进构建树，跟工程一起编。

CPM.cmake 是在 FetchContent 上面的一层包装。咱们看它的 README，说的是一份跨平台的 CMake 脚本，给 CMake 补上依赖管理的能力，版本同样写在 CMakeLists.txt 里，谁拉这个仓库，拿到的依赖就是同一份。原句是：

> CPM.cmake is a cross-platform CMake script that adds dependency management capabilities to CMake.

还有一条，独立包管理器。vcpkg 和 Conan 是咱们常见的两个，都是 C++ 圈自己的包管理器，跟发行版的 apt 不是一层东西。vcpkg 的 README 里的定位原句是：

> vcpkg is a free and open-source C/C++ package manager maintained by Microsoft and the C++ community

咱们把这句翻过来：vcpkg 是一个自由且开源的 C/C++ 包管理器，由微软和 C++ 社区维护。Conan 的 README 开头一句更短，说的是：去中心化，MIT 许可，开源的 C/C++ 包管理器。

这一路的样子是，您在清单里写明要哪个库哪个版本，独立包管理器替您把库装进它自己管的目录，构建的时候挂上它给的 toolchain 文件，`find_package` 照常能找到。[依赖与 C++ 标准][find-package]的末尾给过一行这样的 configure 命令，参数里就是 vcpkg 的 toolchain 文件。

笔者写这篇的机器上，vcpkg 和 conan 两个命令都找不到。这一路的实物本篇给不出来，能给的只有定位句和第 1 章那行 configure 命令。

表里四行就是全景。第 1 章咱们实际走过的是头一条，`find_package` 找系统里的 fmt。第三条是本教程的示例工程选定的路，实物咱们下一节就看。源码进树给到样子和代价，独立包管理器只给到定位，两边都没有构建的实物。

## 构建时拉取长什么样

咱们从配套示例开始，目录是 code/examples/vol7/dependencies/ 下的 fetchcontent-demo/，工程就两份文件，一份 CMakeLists.txt 加一份 main.cpp。CMakeLists.txt 全文如下：

```cmake
cmake_minimum_required(VERSION 3.20)
project(fetch_demo LANGUAGES CXX)

include(FetchContent)
FetchContent_Declare(
    fmt
    GIT_REPOSITORY https://github.com/fmtlib/fmt.git
    GIT_TAG 12.2.1
    GIT_SHALLOW TRUE
)
FetchContent_MakeAvailable(fmt)

add_executable(fetch_demo main.cpp)
target_link_libraries(fetch_demo PRIVATE fmt::fmt)
```

咱们一行一行看。`include(FetchContent)` 把 CMake 自带的模块引进来，和第 1 章里 `include(CTest)` 是同一种动作。中间一段是声明的主体：`FetchContent_Declare` 给依赖起名 fmt，`GIT_REPOSITORY` 写仓库地址，`GIT_TAG 12.2.1` 写版本，取的是 fmt 仓库里打着的 12.2.1 标签，`GIT_SHALLOW TRUE` 让拉取只带最新一层提交，省时间。`FetchContent_MakeAvailable(fmt)` 让声明的依赖到位，没拉过的当场拉，拉过了的直接用，它保证的是依赖已经填充好。

最后两行您一眼就认得。`add_executable` 造可执行，`target_link_libraries` 链的还是 `fmt::fmt`。写法上，[依赖与 C++ 标准][find-package]里链系统装的 fmt，用的就是同一句。这是拉取路省心的地方：库怎么来的，在 CMakeLists.txt 里写清楚。库怎么用，跟系统路是同一套写法。

main.cpp 咱们也贴出来，它干的事很朴素，把 fmt 头文件里定义的 FMT_VERSION 宏读出来，用 fmt::format 打一行问候：

```cpp
#include <fmt/format.h>

#include <iostream>

int main() {
    const int version = FMT_VERSION;
    std::cout << fmt::format("你好，{}！FMT_VERSION 是 {}。", "世界", version) << '\n';
    return 0;
}
```

main.cpp 里那行 `#include <fmt/format.h>`，咱们要问一句：编译的时候到哪里去找？答案是构建树里 `_deps/fmt-src` 的 include 目录。`_deps` 是构建树里放拉来内容的地方，fmt-src 装的是 fmt 的源码。这个 include 目录经由 `fmt::fmt` 的使用需求，流到咱们这个 target 上。这件事[依赖与 C++ 标准][find-package]里系统装的 fmt 演过一遍，导入 target 把头文件路径带过来，拉取路里是同一个机制，只是路径换到了构建树里。

咱们 configure 一遍。输出节选如下，前六行是编译器摸底，和第 1 章里贴过的那些一模一样，这里省掉了：

```terminal
$ cmake -B build -G Ninja
-- {fmt} version: 12.2.1
-- Build type:
-- Configuring done (33.7s)
-- Generating done (0.0s)
-- Build files have been written to: /tmp/pkg-fetch.gpx9ak/fetch_demo/build
```

`-- {fmt} version: 12.2.1` 这行是 fmt 自己的 CMakeLists 打的，在咱们工程的 configure 里跑了一遍。拉下来的是一份能被 configure 的完整工程。咱们把括号里的 33.7 秒单独看。[CMake 是什么][what-is-cmake]里咱们 configure 过的最小工程，0.2 秒就完事。多出来的时间花在拉 fmt 上：CMake 按 `FetchContent_Declare` 里写的地址，从 GitHub 把 fmt 的源码取下来，放进构建树，再把它当作一个子工程接着 configure。拉取发生在 configure 那一步，待会儿咱们用第二次 configure 验证它。

输出里还有两行小字咱们也认一下。`-- Build type:` 一行是空的，因为示例的 CMakeLists.txt 没设构建类型，Debug 还是 Release，第 1 章讲 CMakePresets 的那一篇给过它的去处，它空着不影响咱们要看的两样东西，版本行和耗时。末行的 /tmp/pkg-fetch.gpx9ak/fetch_demo/build 是构建树的位置。/tmp/pkg-fetch.gpx9ak 是实测时的工作目录，CMake 在它下面建的是 build/，您在别的目录里跑，末行就是别的路径。

咱们接着构建，一共七步：

```terminal
$ cmake --build build
[1/7] Building CXX object _deps/fmt-build/CMakeFiles/fmt-c.dir/src/fmt-c.cc.o
[2/7] Building CXX object CMakeFiles/fetch_demo.dir/main.cpp.o
[3/7] Building CXX object _deps/fmt-build/CMakeFiles/fmt.dir/src/os.cc.o
[4/7] Building CXX object _deps/fmt-build/CMakeFiles/fmt.dir/src/format.cc.o
[5/7] Linking CXX static library _deps/fmt-build/libfmt.a
[6/7] Linking CXX static library _deps/fmt-build/libfmt-c.a
[7/7] Linking CXX executable fetch_demo
```

七步里咱们自己的代码只占两步，编 main.cpp 和链接 fetch_demo，就是 [2/7] 和 [7/7]。另外五步全是 fmt 的：三个 .cc 各编一步，两个静态库 libfmt.a 和 libfmt-c.a 各打包一步。路径也看得明白，fmt 的步骤都在 `_deps/fmt-build` 下面。拉取路给的是源码，源码就得跟着咱们的工程一起编，编出来的库和咱们的可执行都在同一个构建树里。

步骤的次序也值得看一眼。[2/7] 编咱们的 main.cpp，排在 fmt 三个 .cc 中间，不等的只有最后的链接。Ninja 按依赖关系调度步骤，谁不依赖谁就并行跑，第 1 章[Target 心智模型][target-model] 里，咱们见过它排步骤的本事。fmt 的库没链好之前，咱们的 fetch_demo 链不出来，所以 [7/7] 压轴。

咱们跑一下：

```terminal
$ ./build/fetch_demo
你好，世界！FMT_VERSION 是 120201。
```

120201 按 12、02、01 切开读，就是 12.2.1。导论里系统装的 fmt，FMT_VERSION 是 120200，切开读是 12.2.0。两个数字差在最后一段上，咱们管那一段叫修订号。

咱们看看拉下来的东西放在哪。构建树的 `_deps` 目录下，三个目录：

```terminal
$ ls build/_deps
fmt-build
fmt-src
fmt-subbuild
```

fmt-src 的内容，咱们往里看一眼：

```terminal
$ ls build/_deps/fmt-src | head -8
ChangeLog.md
CMakeLists.txt
CONTRIBUTING.md
doc
include
LICENSE
README.md
src
```

CMakeLists.txt、include、src、doc，这是 fmt 仓库的完整样子。导论[从换一台电脑到交给用的人][intro-two]末尾数过它，默认分支上 148 个文件。fmt-build 是 fmt 的构建树，咱们回头看构建输出，那些路径的前缀 `_deps/fmt-build` 指的就是它。fmt-subbuild 是一个子构建，专门驱动拉取这件事，拉完了它就歇着。三个目录都在 build/ 下面，[Modern CMake 项目结构][project-structure]里讲过的 out-of-source 构建没有被破坏，fmt 拉来的源码和产物都留在构建树里。

咱们不动任何东西，再 configure 一遍：

```terminal
$ cmake -B build -G Ninja
-- {fmt} version: 12.2.1
-- Build type:
-- Configuring done (0.1s)
-- Generating done (0.0s)
-- Build files have been written to: /tmp/pkg-fetch.gpx9ak/fetch_demo/build
```

33.7 秒变成 0.1 秒，咱们没有再看到拉取的动作。`_deps` 里的东西都在，CMake 认得它们。手册里给 FetchContent_MakeAvailable 留了一句原话：

> FetchContent_MakeAvailable() command ensures the named dependencies have been populated, either by an earlier call, or by populating them itself.

大意是：这个命令保证声明的依赖已经填充到位，要么靠更早的一次调用，要么它自己动手填充。咱们眼前的事正好是它的注脚，第二次 configure 走的是前半句，依赖早填充过了。往后只要不删 build 目录、不改 `FetchContent_Declare` 里的声明，configure 就不再碰网络。

同一件事，咱们换成 CPM.cmake 来写，配套示例里另有一个目录 code/examples/vol7/dependencies/cpm-demo/，CMakeLists.txt 全文如下：

```cmake
cmake_minimum_required(VERSION 3.20)
project(cpm_demo LANGUAGES CXX)

include(cmake/CPM.cmake)
CPMAddPackage("gh:fmtlib/fmt#12.2.1")

add_executable(cpm_demo main.cpp)
target_link_libraries(cpm_demo PRIVATE fmt::fmt)
```

`include(cmake/CPM.cmake)` 引进的是一份单文件脚本，46027 字节，示例仓库里带着它，来处是 CPM.cmake 的发布资产，也就是它发布页上供下载的那个文件，本篇用的版本是 v0.43.2。声明依赖的活，FetchContent 那边的整段声明加 MakeAvailable，这边一行办完：`CPMAddPackage("gh:fmtlib/fmt#12.2.1")`，仓库写 gh: 前缀的短格式，gh: 后面的 fmtlib 指明仓库在谁名下，斜杠隔开的 fmt 是仓库名，井号后面跟标签。main.cpp 与 fetchcontent-demo 里的同名文件一字不差，笔者就不重贴了。

咱们再想想 cpm-demo 里多出来的东西。和 fetchcontent-demo 一比，仓库里多的是 cmake/ 目录和里面的 CPM.cmake。外来的文件进了仓库，就得跟着仓库走版本管理，跟源码进树是同一性质的事，只是小得多。

咱们 configure 一遍，输出节选（摸底的六行同样省掉了）：

```terminal
$ cmake -B build -G Ninja
-- CPM: Adding package fmt@12.2.1 (12.2.1)
-- {fmt} version: 12.2.1
-- Build type:
-- Configuring done (25.4s)
-- Generating done (0.0s)
-- Build files have been written to: /tmp/pkg-cpm3.3HjSB7/cpm_demo/build
```

`-- CPM: Adding package fmt@12.2.1 (12.2.1)` 是 CPM 自己打的行，报的是它正在加哪个包的哪个版本。咱们看时间，首次 25.4 秒，和 FetchContent 那回的 33.7 秒是同一个量级，都花在从 GitHub 拉 fmt 上。构建是五步：

```terminal
$ cmake --build build
[1/5] Building CXX object _deps/fmt-build/CMakeFiles/fmt.dir/src/os.cc.o
[2/5] Building CXX object CMakeFiles/cpm_demo.dir/main.cpp.o
[3/5] Building CXX object _deps/fmt-build/CMakeFiles/fmt.dir/src/format.cc.o
[4/5] Linking CXX static library _deps/fmt-build/libfmt.a
[5/5] Linking CXX executable cpm_demo
```

五步对七步，少的两步都在编 fmt。同一份 fmt 12.2.1，两边的构建步骤不一样，差在哪咱们不追，反正两边链接出来的可执行报的是同一个 FMT_VERSION。运行输出和 FetchContent 那回一字不差：

```terminal
$ ./build/cpm_demo
你好，世界！FMT_VERSION 是 120201。
```

还是 120201，还是 12.2.1。_deps 的布局咱们也看一眼：

```terminal
$ ls build/_deps
fmt-build
fmt-src
fmt-subbuild
```

三个目录，名字一样，分工一样。这不是巧合。CPM 底层用的就是 FetchContent，`CPMAddPackage` 把 `gh:fmtlib/fmt#12.2.1` 这样的短格式展开成整段声明加 MakeAvailable，再替咱们把缓存的判断和版本的格式管起来。咱们不动任何东西，再 configure 一遍，节选的输出是：

```terminal
$ cmake -B build -G Ninja
-- CPM: Adding package fmt@12.2.1 (12.2.1)
-- Configuring done (0.1s)
-- Build files have been written to: /tmp/pkg-cpm3.3HjSB7/cpm_demo/build
```

CPM 那行照旧打印，耗时回到 0.1 秒，fmt 没有再拉。咱们把表里构建时拉取那一行翻出来看，底下其实是同一条路，FetchContent 和 CPM 是它的两种写法：一种用 CMake 自带的模块，声明写一段。另一种用外来的脚本，声明写一行，代价是仓库里要放一份 46KB 的脚本文件。两种写法怎么挑、参数怎么配，下一篇《FetchContent 与 CPM.cmake》里讲。

## 版本怎么认

四条路都绕不开同一个词：版本。系统路里咱们用的是 12.2.0，拉取路里 CMakeLists.txt 上写的是 12.2.1。这串三个数字怎么读，常见的记法叫语义化版本，规范在 semver.org，现行的版本是 2.0.0。它把版本号定成三段，主版本号、次版本号、修订号。三段各自什么时候加一，规范第 6、7、8 条的原句是：

> Patch version Z (x.y.Z | x > 0) MUST be incremented if only backward compatible bug fixes are introduced.
>
> Minor version Y (x.Y.z | x > 0) MUST be incremented if new, backward compatible functionality is introduced to the public API.
>
> Major version X (X.y.z | X > 0) MUST be incremented if any backward incompatible changes are introduced to the public API.

咱们翻成中文，大意是：只修了向后兼容的缺陷，修订号加一。新增了向后兼容的功能，次版本号加一。公开接口出现不兼容的改动，主版本号加一。

规范里的 MUST 是强制语气，三句都是必须照办的要求。咱们拿它读 fmt 从 12.2.0 到 12.2.1 的变化，动的只有最后一段，读出来的是一个只修缺陷的版本。

两条路各自认版本的方式，咱们对一下。系统路里，版本听发行版的。系统里的 fmt 是 12.2.0，咱们用的就是 12.2.0，导论里看过的链条是 libfmt.so 指向 libfmt.so.12，再指向 libfmt.so.12.2.0。fmt 上游出了 12.2.1，要不要跟、什么时候跟，发行版说了算，咱们既不决定也未必知道。拉取路里，版本在自己手里，`GIT_TAG 12.2.1` 那一行固定下来，仓库里的 CMakeLists.txt 谁拉下来都是 12.2.1，同事、CI、三年后翻出旧仓库的人，拿到的都是同一份。升级也是自己动手，改那一行，再跑一次干净的构建。

咱们顺手把两个数字的出处对上。120200 来自 /usr/include/fmt 里的头文件，导论里咱们看过它。120201 来自 `_deps/fmt-src` 里拉下来的头文件，本篇的运行输出报的就是它。两个版本在同一台电脑上都待过咱们的构建，谁进编译，听 CMakeLists.txt 的。

第三个问题，两半配套。它坏掉的样子导论里见过，好的样子第 1 章里也见过。系统路里，装包的人把头文件和库一起装上，`find_package` 找到的 `fmt::fmt` 是个导入 target，把使用需求整个带过来，[依赖与 C++ 标准][find-package] 里咱们扒过它，它身上挂着的四条属性当时逐条读过。拉取路里，两半来自同一份源码、同一个构建树，头文件在 `_deps/fmt-src` 的 include 里，编出来的库在 `_deps/fmt-build` 里，配套是同一次拉取给出来的，不靠谁记着。

版本还有再深一层的事，几个依赖之间版本互相牵制怎么锁，咱们本篇不碰。

## 带着什么问题去选

路都摆开了，接下来是选。咱们把几个值得过一遍的问题列在这里，它们没有标准答案，得您拿自己工程的处境来答：

- configure 那一步能不能联网。拉取路的首次 configure 要从网络取库，构建服务器要是隔离的，开头一步就走不动。
- 版本要不要固定下来。固定换来的是谁来构建都拿到同一份依赖，代价是升级要自己动手。
- 要源码还是预编译的二进制。拉取路和源码进树给的是源码，编一遍要花时间，本篇实测首次 configure 半分钟左右。独立包管理器能给预编译的二进制，省编译时间，代价是平台和构建配置要对得上。
- 升级谁来管。系统路是发行版管，其余三条路是自己管。
- 团队和 CI 里谁来定。新人克隆仓库那天，不装任何别的东西，能不能直接 configure 加 build。

咱们把问题对着路粗粗过一遍。联网的问，只有拉取路要，首次 configure 从网络取库，其余三条路构建时不碰网。版本要不要固定的问，拉取路和独立包管理器写在文件里，源码进树写在仓库里，系统路听发行版的。源码还是二进制的问，拉取路和源码进树给的是源码，独立包管理器的预编译包也拿得出。升级谁来管，前面列过了。谁来定，源码进树、构建时拉取、独立包管理器，三条路都是文件说了算，系统路是发行版说了算。这些对答只是起点，真到自己的工程里，还得一条一条掂量。

清单末尾那问，CI 是最较真的场合。新人克隆下来能不能编，CI 每一次跑都在问同一件事：干净环境里，一条命令下去，工程起不起得来。持续集成怎么搭是第 6 章的内容，咱们本篇只把它列进问题清单。

本教程的示例工程选的是构建时拉取。理由写在明处：示例要的是克隆下来就能编。系统路要求读者自己的机器上已经装好了 fmt，导论里那是笔者机器的现状，别的机器未必有。独立包管理器要求读者提前装好 vcpkg 或者 Conan，机器上多一个前置条件。拉取路只要求机器上有 CMake、git 和网络，头一次 configure 时依赖自己到位。这是咱们自己的选择。约束变了，答案跟着变：离线的环境里拉取路走不通，独立包管理器把二进制提前装好反而合适。仓库体积敏感、依赖又多的时候，全部源码进树会让评审的人难受，独立包管理器也是出路。

每条路往深里走，去处咱们摆在一处：FetchContent 和 CPM 的参数、缓存、细节上的取舍，是下一篇《FetchContent 与 CPM.cmake》的内容。vcpkg 和 Conan 怎么装、清单怎么写，本章后面的篇目里讲。几条路里怎么定夺，另有一篇《选型》。

## 配套示例

本篇的配套示例在 code/examples/vol7/dependencies/ 下，两个目录。fetchcontent-demo/ 里是 CMakeLists.txt 和 main.cpp 两份文件，用 CMake 自带的 FetchContent 声明依赖。cpm-demo/ 里多一个 cmake/ 目录，放着 CPM.cmake 脚本，46027 字节，仓库里带着，不需要您去下载。两个目录的构建步骤一样：进目录，`cmake -B build -G Ninja`，再 `cmake --build build`，可执行在 build/ 下。

::: tip 首次构建需要联网
两个示例的依赖都在 configure 时从 GitHub 拉取。第一次 configure 需要联网，咱们实测分别用了 33.7 秒和 25.4 秒。拉取完成后 _deps 里留有缓存，之后的 configure 不再联网。
:::

您跑出来的输出，和本篇贴的会有两处不同。构建树的路径里带着实测时的工作目录，笔者那两回是 /tmp/pkg-fetch.gpx9ak 和 /tmp/pkg-cpm3.3HjSB7，您在自己的目录里跑，末行就是另一串路径。configure 和构建的耗时，跟着机器和网络走。其余的行，包括那句问候和 FMT_VERSION 的数字，应该一字不差。

想再动手，把 `GIT_TAG 12.2.1` 换成 12.2.0，删掉 build 目录重新 configure，FMT_VERSION 报什么，输出会告诉您。这就是拉取路里换版本的最小动作：改一行声明，重新来一次干净的 configure。

## 参考资料

- [CMake 手册，FetchContent 模块][cmake-fetchcontent]。本篇所引“在 configure 时填充内容”和 MakeAvailable 的两句原话出自这一页。
- [CPM.cmake 的 README][cpm-readme]。“给 CMake 补上依赖管理能力的跨平台脚本”的定位原话出自这里。
- [CPM.cmake 的发布页][cpm-releases]，v0.43.2 的发布资产在这一页。
- [vcpkg 的 README][vcpkg-readme]。定位原话出自这里。
- [Conan 的 README][conan-readme]。定位出自这里。
- [semver.org，语义化版本 2.0.0][semver]。三段各自含义的三句原话，引自规范第 6、7、8 条。

[intro-one]: ../chapter00-engineering-intro/01-from-one-file-to-a-project.md
[intro-two]: ../chapter00-engineering-intro/02-from-another-machine-to-delivery.md
[to-delivery]: ../chapter00-engineering-intro/03-from-code-to-delivery.md
[find-package]: ../chapter01-cmake-fundamentals/03-find-package-and-cxx-standard.md
[target-model]: ../chapter01-cmake-fundamentals/02-target-and-usage-requirements.md
[project-structure]: ../chapter01-cmake-fundamentals/05-modern-project-structure.md
[what-is-cmake]: ../chapter01-cmake-fundamentals/01-what-is-cmake.md
[cmake-fetchcontent]: https://cmake.org/cmake/help/latest/module/FetchContent.html
[cpm-readme]: https://github.com/cpm-cmake/CPM.cmake
[cpm-releases]: https://github.com/cpm-cmake/CPM.cmake/releases
[vcpkg-readme]: https://github.com/microsoft/vcpkg
[conan-readme]: https://github.com/conan-io/conan
[semver]: https://semver.org/
