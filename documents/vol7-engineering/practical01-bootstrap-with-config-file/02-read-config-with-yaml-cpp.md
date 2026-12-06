---
title: "读进来：用 yaml-cpp 读配置"
description: "把实践话题的第一个第三方库接进工程：FetchContent 拉 yaml-cpp 0.9.0 的源码，LoadFile 把 greet.yaml 读成 Node 树，as<T> 取出问候语和次数，三个判别式认节点类型，迭代器把名单走一遍，configure、构建、运行、类型判别都有本机实录"
chapter: 7
order: 2
tags:
  - host
  - cpp-modern
  - beginner
  - 入门
difficulty: beginner
platform: host
cpp_standard: [20]
reading_time_minutes: 18
prerequisites:
  - "vol7 实践话题 01: 配置文件管什么"
  - "vol7 ch02 02: FetchContent 与 CPM.cmake"
related:
  - "配置文件管什么"
  - "对上自己的结构体"
  - "FetchContent 与 CPM.cmake"
---

# 读进来：用 yaml-cpp 读配置

## 文件有了，程序还不会读它

上一篇[《配置文件管什么》](01-what-belongs-in-config.md)咱们把 greet.yaml 从第 1 行读到第 11 行，四个键一个一个认完，映射、序列、标量也分得清了。程序那边一点变化都没有，配套示例里的问候语还写在 main.cpp 里，greet.yaml 躺在目录里，没有一行代码去碰它。

文件是文件，程序是程序。两头要接上，中间缺一个把字节读进来、再变成程序伸手能取的东西。缩进、引号、流式写法、类型推断、注释和空行，YAML 的这些细节单拎一样出来都够写一篇，笔者不打算自己造一个解析器。

这一篇咱们用上 yaml-cpp，实践话题引进的第一个第三方库。引进一个库，路数差不多是四步：找到要用的库，读它的文档，用 CMake 的 FetchContent 把源码拉进工程，调它给的接口。这四步走顺了，往后接 spdlog 这类库，都是同一条路，换的只是库名和几行声明。

咱们按四步往前走。yaml-cpp 进得了工程、编得过。程序能把 greet.yaml 读成一棵节点树，按名字取出字符串和整数，还认得出每个节点是标量、序列还是映射。configure、构建、运行、类型判别都有实录，咱们一段一段看。

咱们把范围划一下。错误处理在这一篇不展开，只说明文件不存在时 LoadFile 会抛异常。完整的 try/catch 在下一篇示例的 main 里能看到，正文不展开。按规划，把节点映射成自己的结构体是下一篇的事，写回文件还在更后面。CPM、vcpkg、Conan 怎么挑，第 2 章第 1 篇讲过了，这里只回指。

## 把 yaml-cpp 引进来

yaml-cpp 把自己是什么写在 README 的第一段<RefLink :id="1" preview="yaml-cpp README, 定位句与官方接法" />，咱们把原句请出来：

> `yaml-cpp` is a YAML parser and emitter in C++ matching the YAML 1.2 spec.

咱们把它翻过来：用 C++ 写的 YAML 解析器与生成器，作者说它对齐 YAML 1.2 规范。解析器管读，生成器管写，这一篇只用读的那一半，写的那一半按规划在《写回去》里见。

许可这件事，挑库的时候得看一眼。yaml-cpp 用的是 MIT<RefLink :id="3" preview="yaml-cpp LICENSE, MIT, Jesse Beder" />，版权人写的是 Jesse Beder，年份从 2008 年到 2015 年。MIT 允许咱们在自己的工程里用、改、再发布，条件是保留版权声明和许可声明，商用也放行。

版本用 0.9.0，2026 年 2 月 4 日发布<RefLink :id="4" preview="yaml-cpp 0.9.0, GitHub releases, 2026-02-04" />。版本要固定下来，第 2 章第 2 篇[《FetchContent 与 CPM.cmake》](../chapter02-dependencies/02-fetchcontent-and-cpm.md)试过 GIT_TAG 的两种写法，写 tag 和写它指向的提交哈希，拉下来的东西一样。咱们照那篇的做法，写 tag。

标签名带前缀，写成 yaml-cpp-0.9.0，光写 0.9.0 不行。这个前缀是仓库自己定的，README 的接法里把它写成 `<tag_name>` 占位符，咱们填的时候照着仓库里的标签名来，别拿版本号自己拼。

README 给的官方接法，咱们原样贴在下面：

```cmake
include(FetchContent)

FetchContent_Declare(
  yaml-cpp
  GIT_REPOSITORY https://github.com/jbeder/yaml-cpp.git
  GIT_TAG <tag_name> # Can be a tag (yaml-cpp-x.x.x), a commit hash, or a branch name (master)
)
FetchContent_MakeAvailable(yaml-cpp)

target_link_libraries(YOUR_LIBRARY PUBLIC yaml-cpp::yaml-cpp) # The library or executable that require yaml-cpp library
```

有两处要留意。GIT_TAG 那一行就是上面说的标签名，0.9.0 要写成 yaml-cpp-0.9.0。最后一行用的是 `yaml-cpp::yaml-cpp`，带双冒号的别名 target，头文件路径、编译定义、库文件由它一起带过来，您不用手写 include 目录。

CMakeLists.txt 一共 19 行，比官方接法多出几样：开头的工程声明，声明段里的 GIT_SHALLOW TRUE，链接段从一个示例目标拆成 greet 和 yaml_types 两个目标，PUBLIC 换成 PRIVATE。咱们贴在下面：

```cmake
cmake_minimum_required(VERSION 3.20)
project(greet LANGUAGES CXX)

include(FetchContent)
FetchContent_Declare(
    yaml-cpp
    GIT_REPOSITORY https://github.com/jbeder/yaml-cpp.git
    GIT_TAG yaml-cpp-0.9.0
    GIT_SHALLOW TRUE
)
FetchContent_MakeAvailable(yaml-cpp)

add_executable(greet main.cpp)
target_compile_features(greet PRIVATE cxx_std_20)
target_link_libraries(greet PRIVATE yaml-cpp::yaml-cpp)

add_executable(yaml_types types.cpp)
target_compile_features(yaml_types PRIVATE cxx_std_20)
target_link_libraries(yaml_types PRIVATE yaml-cpp::yaml-cpp)
```

行号咱们对一遍。第 4 到 11 行是 yaml-cpp 待的地方，include 在最上面，声明占中间六行，FetchContent_MakeAvailable 收尾。第 13 到 15 行建 greet 并链接，第 17 到 19 行建 yaml_types 并链接。两个可执行共用一份库源码，构建树里只有一份 yaml-cpp。

第 9 行是 GIT_SHALLOW TRUE，拉取只带最新一层提交，仓库的历史不跟着下来，省流量。第 2 章第 2 篇提过这个选项，只说了浅克隆，没展开，咱们这一篇也不展开。

第一次 configure，咱们得把 yaml-cpp 的源码从 GitHub 克隆下来。实录如下：

```console
-- The CXX compiler identification is GNU 16.2.1
-- Detecting CXX compiler ABI info
-- Detecting CXX compiler ABI info - done
-- Check for working CXX compiler: /usr/sbin/c++ - skipped
-- Detecting CXX compile features
-- Detecting CXX compile features - done
-- Configuring done (19.4s)
-- Generating done (0.0s)
-- Build files have been written to: /tmp/tmp.h8ty8Tpd5M/build
```

头六行是编译器探测，每台机器都要走一遍。换一台电脑，版本号和 `/usr/sbin/c++` 这段路径就变了，您那边跑出来的多半跟这里不同。最后一行给出构建树的位置，这一次落在 /tmp 下的一个临时目录。

接着构建，全部输出贴出来太长，咱们摘开头五行：

```console
[0/2] Re-checking globbed directories...
[1/44] Building CXX object _deps/yaml-cpp-build/CMakeFiles/yaml-cpp.dir/src/directives.cpp.o
[2/44] Building CXX object _deps/yaml-cpp-build/CMakeFiles/yaml-cpp.dir/src/binary.cpp.o
[3/44] Building CXX object _deps/yaml-cpp-build/CMakeFiles/yaml-cpp.dir/src/null.cpp.o
[4/44] Building CXX object _deps/yaml-cpp-build/CMakeFiles/yaml-cpp.dir/src/exceptions.cpp.o
```

开头那行 `[0/2]` 是 yaml-cpp 用 glob 收集源文件时的一次复查，属于正常输出。后面每一步编一个源文件，路径里带着 `_deps/yaml-cpp-build`，您从路径里就能看出编译的是拉下来的源码。库编完链成静态库，接着编 yaml-cpp 自带的三样小工具，read、parse、sandbox，最后才轮到咱们的 greet 和 yaml_types。

产物在 `build/_deps/yaml-cpp-build/libyaml-cpp.a`。yaml-cpp 默认编静态库。README 里说想编动态库得把 `YAML_BUILD_SHARED_LIBS` 开成 ON<RefLink :id="1" preview="yaml-cpp README, 静态库默认" />，咱们没开这个开关，拿到的是静态库，链接时把用到的目标文件并进可执行文件。

FetchContent 在 configure 时拉源码、`_deps` 目录怎么分工、第二次 configure 凭什么不重拉，这些在[《FetchContent 与 CPM.cmake》](../chapter02-dependencies/02-fetchcontent-and-cpm.md)里都讲过。咱们这一部分只做一件事，把 yaml-cpp 按那套写法接进来，看它编得过。fmt 和 yaml-cpp 在构建树里的位置、目录名、stamp 文件是同一套，换库不换流程。

## 一行读进文件

工程里有了 yaml-cpp，读文件这件事咱们就剩一行代码。main.cpp 第 13 行就是它：

```cpp
YAML::Node config = YAML::LoadFile("greet.yaml"); // 这一步，从文件中读取完毕之后直接解析得到结果
```

`LoadFile` 打开路径上的文件，把整份 YAML 解析完，返回树的根节点。返回值的类型 `YAML::Node` 在 yaml-cpp 里是节点的统称，根节点、中间的映射、末尾的标量都用它表示，形状不同，类型是同一个。咱们拿到 config，等于拿到整份 greet.yaml 的入口。

取值靠 `as<T>`，两个值各占一行，在第 14 行和第 15 行，咱们看代码：

```cpp
// 拿东西
const std::string greeting = config["greeting"].as<std::string>();
const int repeat = config["repeat"].as<int>();
```

咱们读这两行。`config["greeting"]` 从根节点里按名字取 greeting 这一枝，`as<std::string>()` 说的是按字符串取。写成 `as<int>()` 就是按整数取，括号里的类型就是咱们要的 C++ 类型，取出来的数能直接进 for 循环，不用再转一道。

main.cpp 全文 27 行，咱们贴在下面：

```cpp
#include <yaml-cpp/yaml.h>

#include <iostream>
#include <string>

int main(int argc, char* argv[]) {
  if (argc != 2) {
    std::cerr << "用法：greet <名字>\n";
    return 1;
  }
  const std::string name = argv[1];

  YAML::Node config = YAML::LoadFile("greet.yaml");
  const std::string greeting = config["greeting"].as<std::string>();
  const int repeat = config["repeat"].as<int>();

  for (int i = 0; i < repeat; ++i) {
    std::cout << greeting << "，" << name << "！\n";
  }

  for (YAML::const_iterator it = config["default_recipients"].begin();
       it != config["default_recipients"].end(); ++it) {
    std::cout << greeting << "，" << it->as<std::string>() << "！\n";
  }

  return 0;
}
```

咱们顺着看程序的结构。第 6 到 11 行接命令行参数，没给名字就打一行用法退出。第 13 行读文件，第 14 和 15 行取两个值。第 17 到 19 行按 repeat 的次数打印问候，第 18 行的名字来自命令行。第 21 到 24 行遍历默认名单，名单里的每个名字也打一遍。第 26 行返回 0。

咱们在示例目录里运行，命令带一个名字：

```console
$ ./build/greet Alice
你好，Alice！
你好，Alice！
你好，小明！
你好，小红！
你好，小刚！
```

咱们数一下，五行输出。头两行的名字是 Alice，greet.yaml 里 repeat 是 2，循环转两圈。后三行是 default_recipients 里的三个名字，一人一行。问候语“你好”来自 greet.yaml 第 2 行，main.cpp 里没有写死它。

您可以自己改一下 greet.yaml 第 2 行的问候语，存盘，再敲同一条命令，输出就跟着换了，可执行文件一个字节都不用重编。上一篇末尾说改值不用重新编译，到这儿才算看见。

::: warning 相对路径按工作目录找
`"greet.yaml"` 里没有目录，您运行的时候，程序按自己的工作目录去找文件。在示例目录里运行，文件就在旁边。换到别的目录，程序找的是那个目录里的 greet.yaml，找不到时 `LoadFile` 抛异常。
:::

咱们不带参数运行一次，程序打一行用法就退出，走的是第 7 到 10 行的分支：

```console
$ ./build/greet
用法：greet <名字>
```

## 认节点类型

yaml-cpp 另外留了一份 Tutorial wiki，讲新 API 的用法，咱们看里面一句<RefLink :id="5" preview="yaml-cpp Tutorial wiki, Basic Parsing and Node Editing" />：

> All nodes in a YAML document (including the root) are represented by `YAML::Node`.

意思是说，一份 YAML 文档里的所有节点，连根节点算在内，都由 `YAML::Node` 表示。Tutorial 演示了 `IsSequence()`，`IsScalar()` 与 `IsMap()` 是 Node 上同类的判别式，0.9.0 实测都能用，咱们三个一起拿来问一个节点是标量、序列还是映射。

types.cpp 干的就是这件事，全文 20 行，咱们贴在下面：

```cpp
#include <yaml-cpp/yaml.h>

#include <iostream>

void report(const YAML::Node& node, const char* name) {
  std::cout << name << ": IsScalar=" << node.IsScalar()
            << " IsSequence=" << node.IsSequence()
            << " IsMap=" << node.IsMap() << "\n";
}

int main() {
  YAML::Node config = YAML::LoadFile("greet.yaml");
  report(config, "整份文件");
  report(config["greeting"], "greeting");
  report(config["repeat"], "repeat");
  report(config["default_recipients"], "default_recipients");
  report(config["output"], "output");
  report(config["output"]["color"], "output.color");
  return 0;
}
```

第 5 到 9 行是 report 函数，收一个节点和一个名字，把三个判别式的结果挨着打出来。iostream 默认把 true 打成 1，把 false 打成 0，所以输出里只有 0 和 1。咱们数一下，第 12 行读文件，第 13 到 18 行把六个节点挨个递进去，其中 output.color 递的是 `config["output"]["color"]`。

咱们跑一遍：

```console
$ ./build/yaml_types
整份文件: IsScalar=0 IsSequence=0 IsMap=1
greeting: IsScalar=1 IsSequence=0 IsMap=0
repeat: IsScalar=1 IsSequence=0 IsMap=0
default_recipients: IsScalar=0 IsSequence=1 IsMap=0
output: IsScalar=0 IsSequence=0 IsMap=1
output.color: IsScalar=1 IsSequence=0 IsMap=0
```

咱们一行一行看。整份文件三个数里只有 IsMap 是 1，根节点是映射。greeting 和 repeat 的 IsScalar 是 1，两个值都是标量。default_recipients 的 IsSequence 是 1，名单是序列。output 自己的 IsMap 是 1，它也是一个映射，里面还套着 color。output.color 的 IsScalar 是 1，颜色开关是标量。

咱们拿它去对第 1 篇说的那三样基础件<RefLink :id="2" preview="YAML 1.2.2 规范, 第 1 章 Introduction to YAML" />，三行对三样，一一都对得上：

| 第 1 篇的叫法 | YAML 里的写法        | 程序里的判别式 | greet.yaml 里的例子 |
| ------------- | -------------------- | -------------- | ------------------- |
| 映射          | 键值对，冒号后面跟值 | IsMap()        | 整份文件、output    |
| 序列          | 短横线开头，一行一条 | IsSequence()   | default_recipients  |
| 标量          | 单个值               | IsScalar()     | 你好、2、true       |

嵌套取值跟第 1 篇顺着缩进读是同一件事，咱们只是把读的人换成了程序。output.color 在代码里写成 `config["output"]["color"]`，第一个方括号进 output 这一层，第二个方括号再进 color。缩进往里一层，程序里就多一个方括号，层数和位置都对得上。

认类型这件事，写配置的人不当回事，读配置的程序很当回事。您拿到一份没见过的 YAML，问清根节点是什么，再一层层问下去，哪一枝是序列、哪一枝是映射，问完再动手取，取出来的东西才不会跟想的不一样。

## 遍历名单

名单在 greet.yaml 里叫 default_recipients，程序里那一枝是序列，长度三条。序列怎么走，Tutorial 给了两种写法，一种按下标，一种用迭代器<RefLink :id="5" preview="yaml-cpp Tutorial wiki, Basic Parsing and Node Editing" />，咱们照迭代器那版来。摘录里 `primes` 是 Tutorial 前面 `YAML::Load("[2, 3, 5, 7, 11]")` 读出来的序列，咱们只摘了后半段：

```cpp
for (YAML::const_iterator it=primes.begin();it!=primes.end();++it) {
  std::cout << it->as<int>() << "\n";
}
```

main.cpp 用的是同一副写法:

```cpp
for (YAML::const_iterator it = config["default_recipients"].begin();
     it != config["default_recipients"].end(); ++it) {
  std::cout << greeting << "，" << it->as<std::string>() << "！\n";
}
```

咱们把三个动作分开说。`begin()` 给出指向第一个条目的迭代器，`end()` 给出末尾那个不能取值的位置，`++it` 把迭代器往后挪一格，挪到 end() 就等于走完了。循环体里 `it->as<std::string>()` 把当前条目按字符串取，取到的就是名单里的一个名字。

每个条目取出来是一个标量，跟 greeting 一样是标量，只是它挂在序列下面。名字对程序来说是陌生的字符串，`std::string` 收下就好，咱们不用为它们改代码。

咱们想按下标走也行，Tutorial 那版的 `primes[i].as<int>()` 是同一个意思，`config["default_recipients"][0]` 拿到第一个名字。这一篇用迭代器，因为序列的长度写在配置文件里，程序事前不知道，迭代器不问长度，走一条取一条，碰到 end() 就停。

名单里的三条名字，在上面那次运行输出里各出现一次，跟 greet.yaml 第 6 到 8 行一一对应。您换一份名单，程序照样走得完，代码一个字不用改。

## 四步走完，yaml-cpp 的样板走通了

回头数一遍，咱们这一篇留下的东西不算少。yaml-cpp 进了工程，CMakeLists.txt 第 4 到 11 行是它待的地方，往后把库换成 spdlog 或者别的，动的也是这一段。

程序那边，`LoadFile` 一行把 greet.yaml 读成 Node 树，`as<T>` 从树上取到问候语和次数，三个判别式认得出标量、序列、映射。把 yaml-cpp 引进工程、读出配置的样板，咱们到这儿算走通了。

下一个库照同一条路走，咱们把这四步再走一遍，找到库，读它的文档，用 FetchContent 接进来，再调它的接口。麻烦的地方每个库不一样，yaml-cpp 麻烦在节点类型多，取之前要问清形状，fmt 那边一句 format 就够。

按规划，下一篇《对上自己的结构体》把节点映射到自己的类型上。您写结构体的时候，greet.yaml 的键跟成员对不上、键少了一个、类型不对，这些事都要有个交代。再往后的《写回去》讲把 Node 写成 YAML 文件。

这一篇没碰的东西，咱们也交代一句。写回文件还没碰，几种包管理器的对比在第 2 章第 1 篇讲过，这里没有重讲。

## 配套示例

四份文件放在 `code/examples/vol7/practice-config/02-yaml-read/`，咱们数一下：CMakeLists.txt、main.cpp、types.cpp，还有跟第 1 篇逐字一致的 greet.yaml。构建在示例目录里做，两条命令：

```console
$ cmake -B build -G Ninja
$ cmake --build build
```

两个可执行文件落在 build/ 下。greet 带一个名字跑，打五条问候，不带参数打一行用法。yaml_types 不带参数，打类型表。两个程序都用相对路径找 greet.yaml，咱们在示例目录里运行最省事。

::: tip 第一次构建需要联网

FetchContent是一个联网操作，所以，这个CMake工程的构建你必须上网才能构建，否则会配置失败。

从二次开始之后就不需要了！因为拉下来的源码留在 build/_deps 里。所以如果你发现拉下来的东西坏了，办法是删掉构建目录，下一次 configure 还要再拉一遍。
:::

## 参考资料

咱们正文引到的外部文献都在下面的卡里，编号跟正文的引用标记对应。示例源码和构建实录不在卡里，它们来自仓库里的示例目录和本机实测，位置与命令写在上一节。

<ReferenceCard title="参考文献">
  <ReferenceItem
    :id="1"
    author="Jesse Beder"
    title="yaml-cpp README"
    publisher="GitHub"
    chapter="定位句、官方 FetchContent 接法、静态库默认"
    url="https://raw.githubusercontent.com/jbeder/yaml-cpp/master/README.md"
  />
  <ReferenceItem
    :id="2"
    author="YAML Language Development Team"
    title="YAML Ain't Markup Language (YAML™) Specification, Revision 1.2.2"
    publisher="yaml.org"
    :year="2021"
    url="https://yaml.org/spec/1.2.2/"
  />
  <ReferenceItem
    :id="3"
    author="Jesse Beder"
    title="yaml-cpp LICENSE (MIT)"
    publisher="GitHub"
    chapter="Copyright (c) 2008-2015 Jesse Beder"
    url="https://raw.githubusercontent.com/jbeder/yaml-cpp/master/LICENSE"
  />
  <ReferenceItem
    :id="4"
    author="Jesse Beder"
    title="yaml-cpp 0.9.0"
    publisher="GitHub releases"
    :year="2026"
    chapter="yaml-cpp-0.9.0, 2026-02-04"
    url="https://github.com/jbeder/yaml-cpp/releases/tag/yaml-cpp-0.9.0"
  />
  <ReferenceItem
    :id="5"
    author="Jesse Beder"
    title="yaml-cpp Tutorial (wiki)"
    publisher="GitHub Wiki"
    chapter="Basic Parsing and Node Editing"
    url="https://raw.githubusercontent.com/wiki/jbeder/yaml-cpp/Tutorial.md"
  />
</ReferenceCard>
