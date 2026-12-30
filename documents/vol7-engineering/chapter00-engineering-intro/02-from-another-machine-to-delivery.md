---
title: "从换一台电脑到交给用的人"
description: "greet 的后三步：换一台电脑，命令里的假设露出来；多一个人，格式和行为要有人管；交给用的人，交出去的是一组文件。收拢工程是什么，麻烦归哪一章管"
chapter: 7
order: 2
tags:
  - host
  - cpp-modern
  - beginner
  - 入门
  - 工程实践
difficulty: beginner
platform: host
cpp_standard: [20]
reading_time_minutes: 15
prerequisites:
  - "vol7 ch00 01: 从一个文件到用上一个库"
related:
  - "从一个文件到用上一个库"
  - "一个 C++ 项目从写完到交付"
  - "CMake 是什么——构建系统生成器的两段式流水线"
---

# 从换一台电脑到交给用的人

上一篇[《从一个文件到用上一个库》](01-from-one-file-to-a-project.md)里，`greet` 走完了前两步：文件变多，用上库，头文件和二进制两半配套。这一篇咱们接着走后三步：换一台电脑，多几个人，交给用的人。每一步还是同一条线，一件靠人记的事，挪出去记在别的地方。

## 换一台电脑，命令里的假设露出来

咱们把 `greet.cpp` 写得稍微复杂一点。名字以句点结尾的，笔者把它当作缩写，句尾不加感叹号。配套示例的 `04-another-machine/` 里，`greet.cpp` 是这样，`main.cpp` 多打印了一行 `greet("Dr.")`，`greet.h` 没变：

```cpp
#include "greet.h"

std::string greet(const std::string& name) {
    const std::string hello = "你好，";
    // 名字以句点结尾的当作缩写，句尾不加感叹号。ends_with 是 C++20 才有的。
    if (name.ends_with('.')) {
        return hello + name;
    }
    return hello + name + "！";
}
```

同一台电脑上，咱们把两个编译器各试一遍，命令只换最前面的一个词：

```terminal
$ g++ main.cpp greet.cpp -Iinclude -o hello_gcc
$ ./hello_gcc
你好，世界！
你好，Dr.
$ clang++ main.cpp greet.cpp -Iinclude -o hello_clang
greet.cpp:6:14: error: no member named 'ends_with' in 'std::basic_string<char>'
    6 |     if (name.ends_with('.')) {
      |         ~~~~ ^
1 error generated.
```

同一条命令，`g++` 通过，`clang++` 说 `std::string` 没有 `ends_with` 这个成员。咱们回看 `greet.cpp` 的注释，里面其实写了，`ends_with` 是 C++20 才有的。两个编译器的差别在默认标准上。GCC 16 的发布说明里有一句，说它把 C++ 编译的默认语言版本从 `-std=gnu++17` 改成了 `-std=gnu++20`。Clang 23 默认还是 C++17。

您不查文档也能在本机看到两个默认值。`__cplusplus` 是编译器内建的一个宏，它的值标着当前按哪个 C++ 标准编译，让编译器把内建的宏都列出来就能看到，`202002L` 对应 C++20，`201703L` 对应 C++17：

```terminal
$ echo | g++ -x c++ -dM -E - | grep -F '__cplusplus '
#define __cplusplus 202002L
$ echo | clang++ -x c++ -dM -E - | grep -F '__cplusplus '
#define __cplusplus 201703L
```

源文件一个字没改，只是换了编译器，结果就不一样。咱们这回是在同一台电脑上换的。换一台电脑，可能是换了一个编译器，或者换了它的版本。给 Clang 加上 `-std=c++20`，它也通过了，输出和 `g++` 的一样：

```terminal
$ clang++ -std=c++20 main.cpp greet.cpp -Iinclude -o hello_clang
$ ./hello_clang
你好，世界！
你好，Dr.
```

所以咱们用的 C++ 标准是多少，要写在命令里，不能指望编译器的默认值。

警告选项也跟着人走。笔者随手写了一个两行的 `warn.cpp`，`scale` 函数的第二个参数没有用到，文件里就是 `int scale(int value, int factor) { return value * 2; }` 和 `int main() { return scale(1, 2); }` 这两行：

```terminal
$ g++ -c warn.cpp -o warn.o
$ g++ -Wall -Wextra -c warn.cpp -o warn.o
warn.cpp: In function ‘int scale(int, int)’:
warn.cpp:1:26: warning: unused parameter ‘factor’ [-Wunused-parameter]
    1 | int scale(int value, int factor) { return value * 2; }
      |                      ~~~~^~~~~~
```

第一条命令什么都没说。第二条加了 `-Wall -Wextra`，编译器才把“参数 `factor` 没有用到”说出来。未使用参数这个警告默认不开，是拿 `-Wall -Wextra` 换来的，`-Wall -Wextra` 是一批警告选项的开关。编译器默认也报别的，比如函数该返回值却没有返回，笔者写了一个两行的 `w1.cpp` 试过，不加任何选项它也报：

```terminal
$ printf '%s\n' 'int f() {}' 'int main() { return f(); }' > w1.cpp && g++ -c w1.cpp -o w1.o
w1.cpp: In function ‘int f()’:
w1.cpp:1:10: warning: no return statement in function returning non-void [-Wreturn-type]
    1 | int f() {}
      |          ^
```

开哪些警告由敲命令的人定，两个人合作的时候，您开的和同事开的就可能不一样。

路径也跟着人走。笔者把头文件目录写成本机的绝对路径，把命令原样打印出来，再照它编一次：

```terminal
$ echo g++ -I$PWD/include main.cpp greet.cpp -o hello
g++ -I/tmp/intro.Zldbpz/src/04-another-machine/include main.cpp greet.cpp -o hello
$ g++ -I$PWD/include main.cpp greet.cpp -o hello_abs && ./hello_abs && rm -f hello_abs
你好，世界！
你好，Dr.
```

拷到您的电脑上，`/tmp/intro.Zldbpz` 这个目录不存在，它就跑不了。要编哪几个文件，标准是哪一版，警告开不开，头文件在哪，这四件事现在都装在一条命令里，靠人记，靠人敲。咱们得把这四件事从人的脑子里搬出来，写进一份跟着工程走的文件，谁来构建都照文件办。构建这件事怎么管，下一篇会一层一层看，方法从第 1 章讲起，那里要学的工具是 CMake，2000 年由 Kitware 为美国国家医学图书馆的 ITK 项目做的，起因是需要一种跨平台的构建环境。它是什么、为什么出现，第 1 章的第一篇[CMake 是什么][what-is-cmake]讲得比这里细，它怎么用，也归这一章。这一章在站点的目录里叫 CMake 基础，是同一个章。

## 不止一个人，格式和行为都要有人管

程序编得出来了，咱们再多请一个人。另一个人也在改这几个文件，新麻烦一个接一个来。头一个是格式。配套示例的 `05-more-people/` 里多了一个 `test_greet.cpp`，一个 14 行的检查程序，它调用一次 `greet`，看结果对不对。笔者拿它做了一件事，用 clang-format 把它分别按三种格式排一遍，一种按本仓库的 `.clang-format` 文件，一种按 Google 的风格，一种按 GNU 的风格，排出来的三份分别存成 `f_file.cpp`、`f_google.cpp` 和 `f_gnu.cpp`：

```terminal
$ clang-format --style=file:/home/charliechen/Tutorial_AwesomeModernCPP/code/.clang-format test_greet.cpp > f_file.cpp
$ clang-format --style=Google test_greet.cpp > f_google.cpp
$ clang-format --style=GNU test_greet.cpp > f_gnu.cpp
```

第一条命令里 `.clang-format` 的路径是笔者本机的，您换成自己仓库里那个文件的位置。然后拿按本仓库格式排出来的 `f_file.cpp` 去比另外两份，也和原文件比一次，数有多少行不一样：

```terminal
$ diff f_file.cpp test_greet.cpp | grep -c '^[<>]'
0
$ diff f_file.cpp f_google.cpp | grep -c '^[<>]'
17
$ diff f_file.cpp f_gnu.cpp | grep -c '^[<>]'
20
```

和本仓库的格式比，差别是 0 行，说明这个文件本来就是按仓库的格式排的。和 Google 的格式比，17 行。和 GNU 的格式比，20 行。文件总共才 14 行，数出来却超过 14，是因为 diff 把两边有差别的行都算了，同一段改动，左边算一行，右边也算一行。GNU 风格把 `int main() {` 分成了三行，就是这样一个差别。咱们把三份排好的文件并排放着看，谁都没改过程序的逻辑，光排版就让同一个文件看着像三个文件。三种格式各排各的。

格式不统一，看改动前后两个版本的差别时会难受。记版本的工具是 Git，这里笔者只用它比一比改动前后。只把 `test_greet.cpp` 里输出的 `greet: ok` 改成 `ok: greet`，Git 给出的统计是块里的第一行。咱们把文件还原，按 Google 的格式重排一遍，再做同一个改动，统计是第二行：

```text
 1 file changed, 1 insertion(+), 1 deletion(-)
 1 file changed, 9 insertions(+), 8 deletions(-)
```

第一行是一行增，一行删，咱们一眼就看出了真正的改动。第二行是 9 行增，8 行删，改动的还是那一行，多出来的 15 行差异全是格式。评审的人要在 17 行差异里找出那一行真正的改动，文件越长，越难找。

接口改了、另一处没跟上，编译器能抓住。咱们把头文件里的 `greet` 加一个参数 `mark`，`greet.cpp` 和 `main.cpp` 都不动，只编译 `main.cpp`：

```terminal
$ g++ -std=c++20 -Iinclude -c main.cpp -o main.o
main.cpp: In function ‘int main()’:
main.cpp:6:23: error: too few arguments to function ‘std::string greet(const std::string&, const std::string&)’
    6 |     std::cout << greet("世界") << '\n';
      |                  ~~~~~^~~~~~~~
In file included from main.cpp:3:
include/greet.h:5:13: note: declared here
    5 | std::string greet(const std::string& name, const std::string& mark);
      |             ^~~~~
```

编译器告诉咱们，`main.cpp` 第 6 行调用 `greet` 的时候少给了一个参数，还指出了新声明在 `greet.h` 的第 5 行。这样的改动逃不过编译，只要每个人在提交以前都编一遍。

行为改了、另一处没跟上，编译器抓不住。咱们把 `greet.cpp` 里的“你好，”改成“你好 ”，把全角逗号换成一个空格。头文件没动，接口没变，编译什么都不知道：

```terminal
$ g++ -std=c++20 -Wall -Wextra -Iinclude main.cpp greet.cpp -o hello
$ ./hello
你好 世界！
```

连一条警告都没有，`-Wall -Wextra` 全开着。程序的行为变了，咱们要靠别的办法知道。办法是一个检查程序，就是刚才拿去排格式的 `test_greet.cpp`，咱们逐字看一遍：

```cpp
#include <iostream>

#include "greet.h"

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

它做的事很朴素，咱们跟着走一遍。调一次 `greet("世界")`，把结果 `got` 和期望的 `want` 比一下，不一样就把两个值都打出来，以 1 退出。一样就打一行 `greet: ok`，以 0 退出。把它和 `greet.cpp` 一起编出来，在改坏的版本上跑一次，把 `greet.cpp` 改回去重新编，再跑一次：

```terminal
$ g++ -std=c++20 -Wall -Wextra -Iinclude test_greet.cpp greet.cpp -o test_greet
$ ./test_greet
greet("世界") 得到 "你好 世界！"，期望 "你好，世界！"

$ g++ -std=c++20 -Wall -Wextra -Iinclude test_greet.cpp greet.cpp -o test_greet
$ ./test_greet
greet: ok
```

改坏的时候期望值和实际值都摆在眼前，退出码是 1。改回去以后是一行 `greet: ok`，退出码是 0。编译器管的是接口对不对，检查程序管的是行为对不对，两种检查咱们都见过了。这个检查程序是手写的，一个程序只查一个函数的一次调用。把它写成一套的办法归第 4 章，测试。格式的事也一样，各人按各人的格式排，不如交给一个工具统一排，这归第 5 章，代码质量。还有一件事，笔者只说一句。几个人改同一份源码，要有一个地方放着同一份，大家用的是 Git，构建出来的 `.o` 和可执行文件不进版本库。

## 要交给用的人，交出去的是一组文件

最后一步，程序要离开咱们的电脑。配套示例的 `06-delivery/` 里是改回原样的三个源文件，一共 18 行，去掉空行是 13 行。咱们编一个 `hello` 出来，准备拷给用的人。拷以前咱们看一眼它身上带着什么，`ldd` 列出的是这个可执行文件运行时要加载的共享库：

```terminal
$ g++ -std=c++20 -Wall -Wextra -Iinclude main.cpp greet.cpp -o hello
$ ./hello
你好，世界！
$ ldd hello
	linux-vdso.so.1 (0x00007bd87e6da000)
	libstdc++.so.6 => /usr/lib/libstdc++.so.6 (0x00007bd87e200000)
	libm.so.6 => /usr/lib/libm.so.6 (0x00007bd87e577000)
	libgcc_s.so.1 => /usr/lib/libgcc_s.so.1 (0x00007bd87e54a000)
	libc.so.6 => /usr/lib/libc.so.6 (0x00007bd87de00000)
	/lib64/ld-linux-x86-64.so.2 => /usr/lib64/ld-linux-x86-64.so.2 (0x00007bd87e6dc000)
```

`hello` 是咱们自己写的 18 行代码，运行的时候它要去找四个库，`libstdc++`、`libm`、`libgcc_s`、`libc`（依次是 C++ 标准库、数学库、GCC 的运行库、C 标准库）。这些库不在它身上，在它指望运行它的电脑上。咱们用 `readelf` 看它自己记下来的清单：

```terminal
$ readelf -d hello | grep NEEDED
 0x0000000000000001 (NEEDED)             Shared library: [libstdc++.so.6]
 0x0000000000000001 (NEEDED)             Shared library: [libm.so.6]
 0x0000000000000001 (NEEDED)             Shared library: [libgcc_s.so.1]
 0x0000000000000001 (NEEDED)             Shared library: [libc.so.6]
```

`NEEDED` 的意思是“我需要它”。四行，四个库。链接完成的时候，清单已经在 `hello` 里了，程序启动时加载器照着它找库。少一个会怎样？咱们用一个自己做的库来试，这样少带的文件是咱们自己的，好找。`-shared` 让 `g++` 把 `greet.cpp` 做成共享库 `libgreet.so`，和用 `ar` 打包的 `libgreet.a` 不是同一种东西。`-fPIC` 让编译器生成位置无关的代码，适合放进共享库，这里照敲就行。咱们再编一个链接 `libgreet.so` 的程序，叫 `app_dyn`，把它单独拷到一个空目录里，库不带，再跑一次：

```terminal
$ g++ -std=c++20 -Iinclude -fPIC -shared greet.cpp -o libgreet.so
$ g++ -std=c++20 -Iinclude main.cpp -L. -lgreet -o app_dyn
$ LD_LIBRARY_PATH=. ./app_dyn
你好，世界！

$ ./app_dyn
./app_dyn: error while loading shared libraries: libgreet.so: cannot open shared object file: No such file or directory

$ LD_LIBRARY_PATH=. ./app_dyn
你好，世界！
```

第一次，库在旁边，它跑起来了。咱们用 `readelf` 看 `app_dyn` 的清单，它比 `hello` 的多出第一行 `libgreet.so`：

```terminal
$ readelf -d app_dyn | grep NEEDED
 0x0000000000000001 (NEEDED)             Shared library: [libgreet.so]
 0x0000000000000001 (NEEDED)             Shared library: [libstdc++.so.6]
 0x0000000000000001 (NEEDED)             Shared library: [libm.so.6]
 0x0000000000000001 (NEEDED)             Shared library: [libgcc_s.so.1]
 0x0000000000000001 (NEEDED)             Shared library: [libc.so.6]
```

`LD_LIBRARY_PATH=.` 是告诉加载器也到当前目录来找库，它只适合做实验。第二次只拷了主程序，程序自己就在那里，一个字节都没少，它起不来的原因是清单上的第一项找不到。退出码是 127，程序自己的代码一行都没跑到。这一点笔者另外编了一个 `probe` 试过，它在 `main` 的第一行往标准错误打一行字，只拷主程序不带库的时候，那行字没有出现。第三次把 `libgreet.so` 也拷过去，`app_dyn` 又跑起来了。

另一条路是把运行库塞进可执行文件。咱们试两个档位，一个是只把 C++ 的运行库塞进去，一个是全塞：

```terminal
$ g++ -std=c++20 -Iinclude -static-libstdc++ -static-libgcc main.cpp greet.cpp -o hello_semi
$ readelf -d hello_semi | grep NEEDED
 0x0000000000000001 (NEEDED)             Shared library: [libm.so.6]
 0x0000000000000001 (NEEDED)             Shared library: [libc.so.6]
 0x0000000000000001 (NEEDED)             Shared library: [ld-linux-x86-64.so.2]
$ g++ -std=c++20 -Iinclude -static main.cpp greet.cpp -o hello_static
$ readelf -d hello_static | grep -c NEEDED
0
$ ldd hello_static
	not a dynamic executable
$ ./hello_static
你好，世界！
```

只塞 C++ 运行库的 `hello_semi`，清单从四项变成三项，剩下 `libm`、`libc` 和加载器自己，`libstdc++` 和 `libgcc_s` 不在里面了，这正是咱们塞进去的两个库。全塞进去的 `hello_static`，清单是空的，`ldd` 说它不是一个动态可执行文件，它照样跑得起来。三份产物的体积，`awk` 还是只留两列：

```terminal
$ ls -l hello hello_semi hello_static | awk '{print $5, $9}'
30792 hello
1560272 hello_semi
2524984 hello_static
$ strip hello_static -o hello_static_stripped && ls -l hello_static_stripped | awk '{print $5, $9}'
2042592 hello_static_stripped
```

`hello` 是 30792 字节，`hello_semi` 是 1560272 字节，大了五十倍。`hello_static` 是 2524984 字节，再用 `strip` 把符号信息去掉，是 2042592 字节。半静态的 `hello_semi` 不再依赖对方的电脑上有没有 `libstdc++` 和 `libgcc_s`，塞进去换的都是体积。怎么选，笔者在这里不讲，只把数字摆出来。

咱们不塞进去，就要面对版本。`hello` 的清单上写的是 `libstdc++.so.6`，没有版本号，但程序内部记着它用到了这个库的哪些版本。用 `objdump` 看 `hello` 的符号表里记了哪些版本，再用 `strings` 从本机的 `libstdc++.so.6` 里把版本号列出来，取最高的一个：

```terminal
$ objdump -T hello | grep -o 'GLIBCXX_[0-9.]*' | sort -u
GLIBCXX_3.4
GLIBCXX_3.4.21
GLIBCXX_3.4.32
$ strings /usr/lib/libstdc++.so.6 | grep -o '^GLIBCXX_3\.4\.[0-9]*' | sort -V | tail -1
GLIBCXX_3.4.36
```

`GLIBCXX_3.4.32` 这样的名字叫符号版本，库里的函数带着版本标记，程序用到哪些，就把哪些记在自己的符号表里。`hello` 用到的 `libstdc++` 符号版本有三个，最高是 3.4.32。本机的 `/usr/lib/libstdc++.so.6` 提供到 3.4.36，比程序要求的高，所以能跑。换到一台更旧的电脑上，那里的 `libstdc++` 如果只提供到 3.4.30，加载器一比，发现程序要的版本自己给不了，会拒绝加载程序。加载器拒绝加载的报错，笔者本机没有复现出来，所以不贴它的原文。

::: warning 在新系统上编译，拿到旧系统上运行
`libstdc++` 在同一个系列里，新版的库保留着旧版的符号，用旧库链接的程序拿到新库上照样能跑，反过来不行。在新的系统上编出来的程序，拿到旧的系统上可能起不来。咱们这篇里的 `hello` 要求到 `GLIBCXX_3.4.32`，对方的 `libstdc++` 得提供到不低于它的版本。
:::

咱们把交给用的人的东西归拢一下。交给用的人的是这几样：`hello`，加上清单上的每一个库，加上这些库的版本要求，再加上每次改动以后把这些重新验一遍的流程。这件事归第 6 章，持续集成与发布。

## 所以工程是什么

这一路走下来，笔者收成一个说法。**一个工程，除了源码，还有构建和内容的可视化和可读的描述，也就是编哪些文件、用什么标准、警告怎么开这些事，里面有什么，分别做什么**。它有依赖，每一个依赖的头文件和二进制要配套。它有检查，格式交给工具统一，行为交给检查程序验证。

源码在一个真实的仓库里占多大？笔者数了一个咱们已经用过的，fmt 的仓库。2026 年 11 月 27 日，它的默认分支上一共 148 个文件，根目录有 9 个文件，咱们按给谁看的分成两堆。给工具看的 5 个，笔者逐个说它们管什么。`.clang-format` 是 clang-format 的配置文件，clang-format 按它排代码。`.clang-tidy` 是 clang-tidy 的配置文件，clang-tidy 读代码，找风格问题和可疑的写法。`.cmake-format` 是 cmake-format 的配置文件，cmake-format 专门排 CMake 输入文件的版式。`.gitignore` 告诉 Git 哪些文件是有意不追踪的。`CMakeLists.txt` 是 CMake 的输入文件，工程的构建描述就写在里面。

## 配套示例

配套示例在 `code/examples/vol7/engineering-intro/` 下，本篇用到后三个目录。`04-another-machine/` 里是三个源文件，另有一份 `Makefile`，讲构建的那篇[《一个 C++ 项目从写完到交付》][to-delivery]拿它做演示。`05-more-people/` 里多了一个 `test_greet.cpp`。`06-delivery/` 里是三个源文件。前三个目录是上一篇的。每个目录怎么构建，写在 `code/examples/vol7/engineering-intro/README.md` 里。您进到对应目录，照着本文的命令敲，可以看到同样的现象。报错里的临时文件名、`ldd` 列出的地址，每次运行都不一样，会和您那里的不同。有几步笔者没有列命令：用 Git 比版本的那几条，把 `greet.cpp` 改坏的那一步。编出来的 `.o`、`.a`、`.so` 和可执行文件，请不要提交。

## 参考资料

- [GCC 16 发布说明][gcc16-changes]，C++ 一节里有默认标准改成 `-std=gnu++20` 的原句。
- [GCC 手册，Warning Options][gcc-warnings]，`-Wall -Wextra` 是一批警告选项的开关。
- [GCC 手册，Code Gen Options][gcc-codegen]，`-fPIC` 的条目。
- [GNU libstdc++ 手册，ABI][libstdcxx-abi]，同一个系列里新版库保留旧版符号。
- [CMake 官方历史页][cmake-history]，CMake 在 2000 年为 ITK 项目而做。
- [Software engineering，Wikipedia][se-wiki]，1968 年的 NATO 会议。会议报告由 Peter Naur 和 Brian Randell 编辑，见 [报告 PDF][nato-report]。
- [reproducible-builds.org，可重复构建的定义][repro-def]。
- fmt 仓库根目录那 9 个文件的出处：[.gitignore][git-ignore]、[CONTRIBUTING.md][contributing-file]、[CMakeLists.txt][cmake-language]、[.clang-format][clang-format-doc]、[.clang-tidy][clang-tidy-doc]、[.cmake-format][cmake-format-doc]、[ChangeLog.md][keep-a-changelog]。`README.md` 和 `LICENSE` 没有取到原句，用的是最朴素的说法。

[what-is-cmake]: ../chapter01-cmake-fundamentals/01-what-is-cmake.md
[to-delivery]: 03-from-code-to-delivery.md
[gcc16-changes]: https://gcc.gnu.org/gcc-16/changes.html
[gcc-warnings]: https://gcc.gnu.org/onlinedocs/gcc/Warning-Options.html
[gcc-codegen]: https://gcc.gnu.org/onlinedocs/gcc/Code-Gen-Options.html
[libstdcxx-abi]: https://gcc.gnu.org/onlinedocs/libstdc++/manual/abi.html
[cmake-history]: https://cmake.org/history/
[se-wiki]: https://en.wikipedia.org/wiki/Software_engineering
[nato-report]: http://homepages.cs.ncl.ac.uk/brian.randell/NATO/nato1968.PDF
[repro-def]: https://reproducible-builds.org/docs/definition/
[git-ignore]: https://git-scm.com/docs/gitignore
[contributing-file]: https://docs.github.com/en/communities/setting-up-your-project-for-healthy-contributions/creating-a-default-community-health-file
[cmake-language]: https://cmake.org/cmake/help/latest/manual/cmake-language.7.html
[clang-format-doc]: https://clang.llvm.org/docs/ClangFormat.html
[clang-tidy-doc]: https://clang.llvm.org/extra/clang-tidy/
[cmake-format-doc]: https://cmake-format.readthedocs.io/
[keep-a-changelog]: https://keepachangelog.com/en/1.1.0/
