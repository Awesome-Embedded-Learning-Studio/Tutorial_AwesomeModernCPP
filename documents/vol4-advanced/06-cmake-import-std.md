---
chapter: 11
contributors:
- github: Charliechen114514
  roles:
  - idea
cpp_standard:
- 20
- 23
description: CMake 4.5 起 import std 转正，普通 C++20 工程零额外配置可用，但生成器与工具链有边界，本文附实测
difficulty: intermediate
order: 6
platform: host
prerequisites:
- '一文读懂 MSVC C++ Modules：原理、动机与工程实践'
reading_time_minutes: 15
tags:
- cpp-modern
- host
- intermediate
- CMake
- 工具链
title: CMake 4.5 与标准库模块，import std 转正了
---

# CMake 4.5 与标准库模块，import std 转正了

上一篇[《一文读懂 MSVC C++ Modules》](./msvc-cpp-modules)咱们聊了 `import std;` 本身：标准库的接口被编进 BMI，宏污染和重复解析的问题跟着消失。不过那篇刻意绕开了构建系统，因为在 Visual Studio 里新建工程，MSVC 会替您把一切打理好，您几乎感知不到接口文件是什么时候编出来的。

CMake 项目就长期没这个待遇了。`import std;` 在 CMake 里挂了两年多的实验牌子：想用它，得把 `CMAKE_EXPERIMENTAL_CXX_IMPORT_STD` 设成一串 UUID，CMake 每次大版本升级，这串数字还会换，换个版本构建就直接红给您看。笔者当年看到这个配置就默默退回了 `#include` 的世界，相信这么干的不止我一个。

2026 年 11 月 13 日，[CMake 4.5 发布](https://www.kitware.com/cmake-4-5-0-available-for-download/)，这块牌子摘了。这篇咱们就看两件事：现在用 `import std;` 到底要多少配置，以及官方手册里那些没写进发布摘要的边界条件。例子全部实机跑过，环境后面交代。

## 跑起来只要一个普通工程

CMake 4.5 里，您只要有一个普通的 C++20 工程，配置上不需要为模块多写一个字。

咱们把演示工程压到两个文件。`main.cpp` 的全部内容如下：

```cpp
import std;

int main() {
    std::vector<int> v{1, 2, 3};
    std::println("sum = {}", std::ranges::fold_left(v, 0, std::plus<>{}));
}
```

`CMakeLists.txt` 咱们也不陌生：

```cmake
cmake_minimum_required(VERSION 3.30)
project(import_std_demo CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

add_executable(demo main.cpp)
```

笔者本机是 Arch Linux，CMake 4.5.1、Ninja 1.13.2、GCC 16.2.1。配置、构建、运行：

```text
$ cmake -B build -G Ninja
$ cmake --build build
$ ./build/demo
sum = 6
```

就这样。您翻遍配置也找不到 UUID 和 `CMAKE_CXX_MODULE_STD`，连 `CXX_SCAN_FOR_MODULES` 都没出现。您要是把标准改成 20、把 `println` 换成 `cout`，照样编过，我两种都跑了：`import std;` 不要求 C++23，从 C++20 起就能用，这一点 CMake 4.5 的手册写得很直白，所有支持模块扫描的语言标准（也就是 C++20 及以上）都可以。

您可能注意到了，咱们什么模块相关的配置都没写，那扫描是谁开的？答案是 CMake 自己。在 4.x 下，只要编译器和生成器支持，C++20 及以上的源文件默认就会被扫描，这是 policy `CMP0155` 定下的行为。配置里一个模块相关的字都没有，不代表构建系统什么都没干，只是这些活儿轮不到咱们管了。

## 支持条件，逐项过一遍

能跑和到处能跑是两回事。[cmake-cxxmodules(7) 手册](https://cmake.org/cmake/help/latest/manual/cmake-cxxmodules.7.html)把 `import std;` 的边界列得很清楚，咱们逐项过：

- CMake 要 4.5 及以上。这是转正的版本线，4.4 及以前都得走实验开关，老配置长什么样，咱们在最后一节单独说。
- 生成器必须是 Ninja 或 Ninja Multi-Config，ninja 本体还要 1.11 及以上。这是眼下最容易踩空的一条，原因值得单独开一节，下一段就说。
- 编译器和标准库要成对支持，光编译器新还不够：

| 工具链组合 | 版本门槛 |
| ---------- | -------- |
| Clang + libc++ 或 libstdc++ | 18.1.2 起 |
| MSVC 工具集（随 VS 17.6 起） | 14.36 起 |
| GCC（Linux 及 Windows） | 15 起 |
| GCC（macOS） | 16 起 |

GCC 15 是 2025 年才发布的版本，您要是还在用 GCC 14，CMake 装到 4.5 也用不了 `import std;`。报错的时候别急着怀疑 CMake，拿 `gcc --version` 对一张上面的表更管用。

手册里还记了一个发行版问题，咱们碰上了别冤枉 CMake。Ubuntu 26.04 之前自带的 `libstdc++.modules.json` 文件是坏的，来龙去脉见 [Ubuntu issue 2141579](https://bugs.launchpad.net/ubuntu/+source/gcc-15/+bug/2141579)。它就是 GCC 交给构建系统的清单，写着“标准库模块的源码在哪”，它一坏，工具链再新也白搭。好在 CMake 4.5 新增了 `CMAKE_CXX_STDLIB_MODULES_JSON` 变量，咱们可以手动指定一份正确的清单文件绕过去，算是个官方出口。

## 最反直觉的一条：Visual Studio 生成器不行

MSVC 是最早完整支持标准库模块的编译器之一，结果 CMake 的 `import std;` 恰恰不支持 Visual Studio 生成器，只认 Ninja 系。第一次看到这个限制的时候，笔者愣了几秒。

原因出在 BMI 的兼容性上。上一篇咱们说过，BMI 是编译器前端序列化出来的接口描述，它对编译选项和标准版本极其敏感，同一个模块面对不同消费者时，经常需要分别编出不同的 BMI。CMake 为此给外部目标（IMPORTED）专门准备了合成目标的机制，而 Visual Studio 生成器不支持为 IMPORTED 目标构建 BMI，`import std;` 依赖的恰好就是这套机制。所以手册写得很干脆：目前只有 Ninja 生成器支持 `import std;`。

对咱们 MSVC 用户来说这不是坏消息，只是要换个姿势。Ninja 生成器和 MSVC 工具链不冲突，`cl.exe` 照样被 CMake 调用。Visual Studio 的“打开文件夹”方式本身就支持 Ninja 生成器的 CMake 工程（[微软文档](https://learn.microsoft.com/en-us/cpp/build/cmake-projects-in-visual-studio?view=msvc-170)），咱们在 IDE 里编辑、调试的体验都还在。要避开的只有一件事，就是别拿 `.sln` 那套 Visual Studio 生成器去配 `import std;`。

## 构建的时候，CMake 多干了什么

配置里一个模块相关的字都没有，那 CMake 在背后做了哪些事？这事值得咱们展开，因为它能解释一个上一篇遗留的问题。

头文件时代，编译顺序无所谓，每个 `.cpp` 自己把自己 include 的东西拷齐就能开工。模块时代不行了，`import` 的依赖关系藏在源码里，B 得等 A 的 BMI 编出来才能编。咱们看 CMake 的做法：在构建期插入一个扫描步骤，让编译器去扫每个源文件，把“谁 import 了谁、谁 export 了什么”写进一份 P1689R5 格式的依赖清单，再把扫描结果汇总排序，动态补进构建图里。

构建期补依赖的场景，正好是 Ninja 1.11 加入的动态依赖（dyndep）机制支持的。Unix Makefiles 没有这套机制，我实测 Makefile 生成器配 `import std;` 直接在编译期报错，这就是生成器门槛的另一半。

那标准库的 BMI 从哪来？上一篇在 MSVC 直连的场景下咱们说过，加载的是 STL 官方预编译的 `.ifc` 文件。换到 CMake 这边，事情变成了构建系统自己动手：GCC 和 Clang 会随编译器带一份模块清单（就是前面提到的 `libstdc++.modules.json` 这类文件），告诉 CMake 标准库模块的源码位置，CMake 照着清单在构建期把 `std` 模块的 BMI 现场编出来，再喂给您的翻译单元。MSVC 工具集在 CMake 下走的也是类似流程。所以构建日志里您会看到 `std` 模块在您自己的源文件之前被编出来，别当成哪里配错了，正常现象。

## 关掉扫描会怎样，以及什么时候该关

好奇的朋友可能会问：既然扫描是默认开的，把它关了会怎样？我拿同一个工程试了，`cmake -B build -G Ninja -DCMAKE_CXX_SCAN_FOR_MODULES=OFF`，报错来得干脆：

```text
main.cpp:1:1: error: 'import' does not name a type
main.cpp:2:19: error: 'println' is not a member of 'std'
```

编译器根本不知道 `import` 是什么，说明模块语义完全依赖扫描步骤喂进来的编译选项。这个报错也提醒咱们另一件事：如果您的项目压根不用模块，CMake 4.x 默认开扫描反而是白付一笔扫描开销。手册给的建议是在顶层 `CMakeLists.txt` 里写 `set(CMAKE_CXX_SCAN_FOR_MODULES 0)`，并且别放进 cache，免得顺着 `FetchContent` 传染给别人。本仓库 vendored 的 tomlplusplus 就是这么处理的，不用模块的第三方库照着做即可。

## CMake 4.5 之前的老配置长什么样

维护老项目的朋友还需要一个对照。CMake 3.30 到 4.4 之间，想让 `import std;` 工作，您得在配置里写两样东西。一个是指定实验门的 `CMAKE_EXPERIMENTAL_CXX_IMPORT_STD`，值是一串随 CMake 版本变化的 UUID。另一个是 `CMAKE_CXX_MODULE_STD`，把它设成 ON 才会给用 C++23 的目标挂上标准库模块的依赖。

CMake 4.5 里，这套东西整体退场：`import std;` 在所有开了扫描的源文件上自动处理，`CMAKE_CXX_MODULE_STD` 不再起任何作用。您在老项目里见到它们，知道是历史产物就行，升级到 4.5 之后删掉也不影响构建。

这篇讲到这里，配置、边界、机制、历史就都齐了。想在自己机器上试一把的朋友，从上面那个两文件的工程开始就好，跑通之后您再回头看看构建日志里 `std` 模块被编出来的那几行，正好把这篇讲的东西全部串一遍。
