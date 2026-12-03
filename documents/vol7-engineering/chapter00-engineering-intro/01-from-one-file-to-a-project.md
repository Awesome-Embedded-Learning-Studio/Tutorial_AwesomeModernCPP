---
title: "从一个文件到一个工程"
description: "跟着同一个问候程序 greet 走五步，看清一个 C++ 工程除了源码还要记哪些事：构建、依赖、平台、协作、交付"
chapter: 7
order: 1
tags:
  - host
  - cpp-modern
  - beginner
  - 入门
  - 工程实践
difficulty: beginner
platform: host
cpp_standard: [20]
reading_time_minutes: 30
prerequisites:
  - "vol1 ch00: 第一个程序"
related:
  - "一个 C++ 项目从写完到交付"
  - "CMake 是什么——构建系统生成器的两段式流水线"
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 从一个文件到一个工程

“好了！CharlieChen114514！”，笔者猜测到这里，可能一些朋友比较着急，已经打算丢弃掉 tamcpp 了。“不要再陈述你那无聊的理论了！我需要的是拿他干活！拿C++干活！完成我的杰作！”

那好，满足您！我们这个卷的一个征程，就是学习如何书写一个较为合格的C++工程！

> 嗯？啥叫较为合格呢？答案是笔者认为一个工程没有对错，只有合适。我喜欢把一个合适于对应场景的工程组织叫做合格的工程。可以理解为：“解决了问题的工程代码是合格的代码”，为什么又要加一个较为呢？是因为笔者认为这个路很长，我自己都在攀爬，自然，不敢乱说我写的东西就是好（甚至可能沾不上好这个字，QAQ）

之前的日子里，我们往往都是一个 `main.cpp` 包办了我们所有的逻辑。我们敲下终端里的一条 `g++ main.cpp`，目录里多出一个 `a.out`（哦可能您有点想法的，-o指定一下输出文件），再敲 `./a.out`，程序就跑起来了。

Good Job！你的判题程序或者是老师或者是你的死党发出了如下的感叹。

Well。对于IDE人士（我的意思是，使用IDE开发工程的朋友，没事我也是，哈哈！），通常就是点一个运行按钮。笔者想做的，是让同一个问候程序 `greet` 往前走五步：文件变多，用上库，换一台电脑，多几个人，交给用的人。每走一步，咱们都会看到一件新的事要从人的脑子里挪出去，记在别的地方。

> 本文的输出是在一台 Linux x86_64 的电脑上(WSL2)跑出来的，GCC 16.2.1，Clang 23.1.3，Make 4.4.1，还有 fmt 12.2.0，它是一个做格式化输出的库。您机器上的数字可能和这里的不一样，这不影响咱们要看的东西。

## 起点：一个文件，一条命令

咱们从配套示例的 `code/examples/vol7/engineering-intro/01-single-file/` 开始，里面只有一个 `main.cpp`，11 行：

```cpp
#include <iostream>
#include <string>

std::string greet(const std::string& name) {
    return "你好，" + name + "！";
}

int main() {
    std::cout << greet("世界") << '\n';
    return 0;
}
```

进到这个目录，咱们敲一条命令，再运行它。编出来的文件叫 `a.out`，是 30760 字节。您也可以用 `-o` 给它一个名字：

```terminal
$ g++ main.cpp
$ ./a.out
你好，世界！

$ g++ main.cpp -o hello
$ ./hello
你好，世界！
```

两条命令编出来的程序一样大，都是 30760 字节，区别只在名字。您没说名字，编译器就叫它 `a.out`。您给了 `-o hello`，它就叫 `hello`。这个做法没有错，笔者不打算把它说成一个要改掉的毛病。不过有两件事，现在是您自己在记着：要编译哪几个文件，产物叫什么名字。文件只有一个的时候，这两件事小到不用特意去记。

## 文件变多了，要记的事跟着变多

`greet` 这个函数，笔者不想让它和 `main` 挤在同一个文件里。咱们把它挪出去，头文件里放声明，另一个源文件里放定义。配套示例的 `02-many-files/` 目录里有三个文件，`include/greet.h` 是这样：

```cpp
#pragma once

#include <string>

std::string greet(const std::string& name);
```

接着看 `greet.cpp`，函数的定义搬到了这里，咱们让它包含自己的头文件：

```cpp
#include "greet.h"

std::string greet(const std::string& name) {
    return "你好，" + name + "！";
}
```

最后是 `main.cpp`，咱们让它的 `#include` 指向 `greet.h`，自己不再写 `greet` 的声明：

```cpp
#include <iostream>

#include "greet.h"

int main() {
    std::cout << greet("世界") << '\n';
    return 0;
}
```

命令也得跟着改。咱们照老办法，把两个 `.cpp` 都交给编译器，名字用 `-o` 指定：

```terminal
$ g++ main.cpp greet.cpp -o hello
main.cpp:3:10: fatal error: greet.h: No such file or directory
    3 | #include "greet.h"
      |          ^~~~~~~~~
compilation terminated.
greet.cpp:1:10: fatal error: greet.h: No such file or directory
    1 | #include "greet.h"
      |          ^~~~~~~~~
compilation terminated.
```

报错说的是同一件事，两个文件都找不到 `greet.h`。原因很直接，`greet.h` 在 `include/` 目录里，而带引号的 `#include` 默认到当前文件所在的目录找，找不到再到一组系统目录里找，`include/` 不在其中。您得告诉它去 `include/` 找，这是 `-I` 选项干的事。

咱们补上 `-Iinclude`，却故意只给 `main.cpp`，把 `greet.cpp` 漏在外面：

```terminal
$ g++ -Iinclude main.cpp -o hello
/usr/bin/ld: /tmp/ccCMhnAh.o: in function `main':
main.cpp:(.text+0x4b): undefined reference to `greet(std::__cxx11::basic_string<char, std::char_traits<char>, std::allocator<char> > const&)'
collect2: error: ld returned 1 exit status
```

后一个报错和前一个长得不一样，咱们把它开头的地方认清楚。前一个是 `main.cpp:3:10:` 打头，说的是 `fatal error`，那是编译器在读 `main.cpp` 的时候报的。后一个打头的是 `/usr/bin/ld`，它是链接器。您平时敲的 `g++` 其实是 GCC 的驱动程序，它按顺序调用真正干活的几个程序，编译器编完了，再通过 `collect2` 去调链接器。所以链接这一步的报错，打头的是 `/usr/bin/ld`，收尾的是 `collect2`。本篇为了说话方便，把从源码到目标文件这一段叫编译，把从目标文件到可执行文件这一段叫链接。链接器开口说话，意思是编译那一段已经过了，卡住的是链接那一段。

它在抱怨 `undefined reference`，也就是找不到定义。`main.cpp` 里只有对 `greet` 的调用，加上头文件里的一句声明。`greet` 的函数体在 `greet.cpp` 里，而 `greet.cpp` 没有被交给编译器。链接器拿着 `main.cpp` 的目标文件去找 `greet` 的定义，哪里都没有，只好报错。咱们把 `greet.cpp` 也给上，就通了。

卷一第一个程序那篇里，咱们把编译分成四步看过，中间的 `.o` 文件也见过。四步里出目标文件的是汇编那一步，本篇说的编译，把到目标文件为止的前三步合在一起叫。这里笔者把和工程最相关的两段单独摆出来，因为后面很多麻烦都出在它们的分界线上。`g++` 这一行命令其实连着干了两种活，咱们用 `-c` 让它干完第一种就停：

```terminal
$ g++ -Iinclude -c main.cpp
$ g++ -Iinclude -c greet.cpp
$ ls -l main.o greet.o | awk '{print $5, $9}'
30352 greet.o
22160 main.o
$ g++ main.o greet.o -o hello
$ ./hello
你好，世界！
```

前两条命令各编各的，`main.cpp` 变成 `main.o`，是 22160 字节，`greet.cpp` 变成 `greet.o`，是 30352 字节。`ls -l` 的输出有很多列，命令末尾接的 `awk '{print $5, $9}'` 是为了只留大小和文件名两列。编的时候两个文件互相不知道对方的存在，这一点咱们用 `nm` 看 `main.o` 里的符号就能看出来：

```terminal
$ g++ -Iinclude -c main.cpp -o main.o && nm -C main.o | grep greet
                 U greet(std::__cxx11::basic_string<char, std::char_traits<char>, std::allocator<char> > const&)
```

`greet` 前面是 `U`，表示这个符号在 `main.o` 里没有定义。咱们把最后一条命令单独看，它不带 `-c`，也不碰任何 `.cpp`，只拿两个目标文件拼出 `hello`，这才是链接。所以一行 `g++ -Iinclude main.cpp greet.cpp -o hello`，背后是从源码到目标文件走两回，最后链接一次。文件越多，前一段走的次数越多。

分开以后有一个新麻烦，咱们现场造一次。笔者把 `greet.cpp` 里的“你好，”改成“您好，”，只改上面 `greet.cpp` 代码块里第 4 行里的一个词。然后只链接，不重新编译 `greet.cpp`：

```terminal
$ g++ main.o greet.o -o hello
$ ./hello
你好，世界！
$ g++ -Iinclude -c greet.cpp
$ g++ main.o greet.o -o hello
$ ./hello
您好，世界！
```

源文件明明改了，程序输出的还是“你好”。原因在命令上，咱们拿去链接的是上一步留下的 `greet.o`，它是用旧的 `greet.cpp` 编出来的，源文件的改动没有进去。把 `greet.cpp` 重新编译一次，再链接，输出才变成“您好”。以后您看到改了却没生效，请查一查是不是有哪一步用了旧的目标文件。

到这里，咱们要记的事比一个文件的时候多了。三个文件，一个头文件目录，哪个 `.o` 是从哪个 `.cpp` 来的，哪个 `.o` 过期了。这些都还在咱们脑子里，文件再多一点，脑子就不够用了。

## 用了一个库，库是分开的两半

`greet` 现在有自己的头文件和源文件，别的程序想用它，不必再把 `greet.cpp` 拷过去一起编。咱们可以把 `greet` 单独编好，打成一个包，这个包就是库。配套示例的 `03-using-a-library/` 目录里有三处：`greet/` 是做库的那一边，`app/` 是用库的那一边，`fmt_demo/` 里是一个用别人库的小程序。`greet/` 里的 `greet.h` 和 `greet.cpp` 您已经见过，内容没变，只是 `greet.cpp` 里的 `#include` 从引号写法换成了尖括号写法。咱们在 `greet/` 里把 `greet.cpp` 编成目标文件，再用 `ar` 把它打成一包，起名 `libgreet.a`，`ls -l` 后面接的 `awk` 还是只留两列，然后用 `nm` 看包里有什么：

```terminal
$ cd greet
$ g++ -Iinclude -c src/greet.cpp -o greet.o
$ ar rcs libgreet.a greet.o
$ ls -l libgreet.a greet.o | awk '{print $5, $9}'
30352 greet.o
34058 libgreet.a
$ file libgreet.a
libgreet.a: current ar archive
$ nm -C libgreet.a | grep greet
greet.o:
0000000000000000 T greet(std::__cxx11::basic_string<char, std::char_traits<char>, std::allocator<char> > const&)
```

`file` 告诉您它是一个 `ar` 归档。`nm` 列的是目标文件里的符号，符号前面的字母是类型，`U` 表示这个符号在该文件里没有定义，`T` 表示定义在代码段，`-C` 把 C++ 编译器改写过的名字还原成人能读的。您看到 `libgreet.a` 里装着 `greet.o`，`greet.o` 里有一个 `greet` 函数，前面是 `T`。咱们把库分成两半看。一半是头文件 `greet.h`，它告诉编译器有一个函数叫 `greet`，接收什么，返回什么。有了它，编译用库的程序时，那句 `greet("世界")` 才能通过检查。另一半是 `libgreet.a`，里面是编好的机器码，链接器要拿它把 `main.o` 里那个 `U` 对上。编译器只看头文件，链接器只看二进制，两半分别交给两个工具。

做库的这一边做完了，咱们换到用库的那一边。`app/main.cpp` 和上一节的 `main.cpp` 只差一行，`#include "greet.h"` 换成了 `#include <greet.h>`。用库的人有三样东西要告诉 `g++`，咱们一样一样补，看每补一样之前各报什么错：

```terminal
$ cd ../app
$ g++ main.cpp -o app
main.cpp:3:10: fatal error: greet.h: No such file or directory
    3 | #include <greet.h>
      |          ^~~~~~~~~
compilation terminated.

$ g++ -I../greet/include main.cpp -o app
/usr/bin/ld: /tmp/ccl0TKK4.o: in function `main':
main.cpp:(.text+0x4b): undefined reference to `greet(std::__cxx11::basic_string<char, std::char_traits<char>, std::allocator<char> > const&)'
collect2: error: ld returned 1 exit status

$ g++ -I../greet/include main.cpp -lgreet -o app
/usr/bin/ld: cannot find -lgreet: No such file or directory
collect2: error: ld returned 1 exit status

$ g++ -I../greet/include main.cpp -L../greet -lgreet -o app
$ ./app
你好，世界！
```

四次运行，笔者挨着说。头文件在哪，靠 `-I`。第一次什么都没给，报的还是上一节那个 `No such file or directory`，咱们知道它是编译那一段报的。库名靠 `-l`，`-l` 后面写的是名字，不是文件名，咱们写 `-lgreet`，意思是去找一个叫 `libgreet` 的库，`lib` 前缀和 `.a`、`.so` 后缀都不用写。第二次给了 `-I`，没给库名，编译过了，链接报了那个熟悉的 `undefined reference`。第三次给了 `-lgreet`，链接器知道要找 `libgreet` 了，却不知道去哪找。库在哪，靠 `-L`。第四次三样都给上，就通了。

三样东西各管一段，也就带来了一种新的错法：头文件和库不是同一个版本。咱们把它造出来。笔者把 `greet/` 复制一份叫 `greet-new/`，在它的头文件里加一行，声明一个带两个参数的 `greet`，库 `libgreet.a` 原样带过去，没有重做。`greet-new/include/greet.h` 变成：

```cpp
#pragma once

#include <string>

std::string greet(const std::string& name);
std::string greet(const std::string& name, const std::string& mark);
```

笔者再写一个 `main2.cpp`，它只把那句调用改成两个参数的 `greet("世界", "！")`。编译没问题，因为头文件里有声明。链接的时候出了问题：

```terminal
$ g++ -I../greet-new/include -c main2.cpp -o main2.o
$ g++ main2.o -L../greet-new -lgreet -o app2
/usr/bin/ld: main2.o: in function `main':
main2.cpp:(.text+0x88): undefined reference to `greet(std::__cxx11::basic_string<char, std::char_traits<char>, std::allocator<char> > const&, std::__cxx11::basic_string<char, std::char_traits<char>, std::allocator<char> > const&)'
collect2: error: ld returned 1 exit status
```

咱们把这个 `undefined reference` 和上一节漏掉 `greet.cpp` 的那个放在一起看。两个长得一样，打头的都是 `/usr/bin/ld`，原因却完全是另一回事。上一节是编译器根本没见过 `greet` 的定义。这一回定义见过，也编出来了，只是编的是旧的 `greet.cpp`，里面没有两个参数的版本。笔者用 `nm` 去看 `greet-new/` 里的库，列出来的还是只有收一个参数的 `greet`。

::: warning 头文件和库必须配套
编译器只看头文件，链接器只看二进制。头文件是新的、库是旧的，编译能过，到链接才报 `undefined reference`。用别人的库，笔者建议您把头文件和库当成一样东西来装、来升级，不要分开换。
:::

自己做的库，两半都在咱们手上。真正别人的库是什么样子？本机装着一个，fmt，一个做格式化输出的库，咱们就拿它试。它在配套示例 `03-using-a-library/` 的 `fmt_demo/` 里。`fmt_demo/main.cpp` 的输出那句换成了 `fmt::format("你好，{}！", name)`，另外多两句 `#include`，`fmt/format.h` 和 `string`，后一句是给 `name` 变量用的，不再包含 `greet.h`。只给源文件，不给库名。下面是报错的原文，三行，前两行很长，咱们没有删节：

```terminal
$ g++ main.cpp -o fmt_demo
/usr/bin/ld: /tmp/ccEz2hD4.o: in function `std::__cxx11::basic_string<char, std::char_traits<char>, std::allocator<char> > fmt::v12::format<std::__cxx11::basic_string<char, std::char_traits<char>, std::allocator<char> > const&>(fmt::v12::fstring<std::__cxx11::basic_string<char, std::char_traits<char>, std::allocator<char> > const&>::t, std::__cxx11::basic_string<char, std::char_traits<char>, std::allocator<char> > const&)':
main.cpp:(.text._ZN3fmt3v126formatIJRKNSt7__cxx1112basic_stringIcSt11char_traitsIcESaIcEEEEEES7_NS0_7fstringIJDpT_EE1tEDpOSB_[_ZN3fmt3v126formatIJRKNSt7__cxx1112basic_stringIcSt11char_traitsIcESaIcEEEEEES7_NS0_7fstringIJDpT_EE1tEDpOSB_]+0x77): undefined reference to `fmt::v12::vformat[abi:cxx11](fmt::v12::basic_string_view<char>, fmt::v12::basic_format_args<fmt::v12::context>)'
collect2: error: ld returned 1 exit status
```

报错很长，咱们只认打头的 `/usr/bin/ld`，中间的 `undefined reference to`，和收尾的 `collect2`。`undefined reference to` 后面跟着的 `fmt::v12::vformat` 是 fmt 里的一个函数。报错里没有提到 `fmt/format.h` 找不到，说明头文件找到了，编译过了，缺的是库的那一半。咱们加上 `-lfmt`：

```terminal
$ g++ main.cpp -lfmt -o fmt_demo
$ ./fmt_demo
你好，世界！
```

咱们没写 `-I`，也没写 `-L`，因为这个库的两半都装在编译器默认会去找的目录里。头文件在 `/usr/include/fmt`，一共 15 个文件，库在 `/usr/lib`：

```terminal
$ ls -l /usr/lib/libfmt.so*
lrwxrwxrwx 1 nobody nobody     12 Jun 18 23:51 /usr/lib/libfmt.so -> libfmt.so.12
lrwxrwxrwx 1 nobody nobody     16 Jun 18 23:51 /usr/lib/libfmt.so.12 -> libfmt.so.12.2.0
-rwxr-xr-x 1 nobody nobody 170024 Jun 18 23:51 /usr/lib/libfmt.so.12.2.0
```

`libfmt.so` 是一个符号链接，指向 `libfmt.so.12`，它也是一个符号链接，指向真正的文件 `libfmt.so.12.2.0`，170024 字节。您机器上第三列和第四列显示的用户名和用户组，可能和这里的 `nobody` 不一样。头文件里 `FMT_VERSION` 的值是 120200，也就是 12.2.0，和库文件的名字对得上。这是本机装的版本。

这个 fmt 是谁装的，装的是哪个版本，咱们写 `fmt_demo` 的时候没有想过。换一台电脑，可能根本没装，也可能装的是别的版本。把库装到机器上，从哪来，放在哪，是什么版本，这本身是一件要管的事。它归第 2 章，依赖与包管理。章号是本篇第一次出现，笔者在这里交代一下：这一卷的章从 0 编起，第 0 章就是您正在读的这两篇导论，往后第 1 章讲构建与 CMake，第 2 章讲依赖与包管理，一章一章往下数。导论之后的各章讲方法，方法讲完，实践话题拿真库用一遍，讲配置文件和日志的篇目就在那里，它们不占章号。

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

拷到您的电脑上，`/tmp/intro.Zldbpz` 这个目录不存在，它就跑不了。要编哪几个文件，标准是哪一版，警告开不开，头文件在哪，这四件事现在都装在一条命令里，靠人记，靠人敲。咱们把它们写进一个文件：

```make
CXX      := g++
CXXFLAGS := -std=c++20 -Wall -Wextra -Iinclude

hello: main.cpp greet.cpp include/greet.h
	$(CXX) $(CXXFLAGS) main.cpp greet.cpp -o $@

.PHONY: clean
clean:
	rm -f hello
```

这个文件叫 `Makefile`，是给 Make 看的。Make 是贝尔实验室的 Stuart Feldman 写的，1976 年 4 月有了早期版本，他 1979 年发表的论文，标题直译过来是“Make：一个用来维护计算机程序的程序”。笔者在这里只贴这个文件，不讲它的语法，您只要看出编译命令原样住在文件里就够了。进到这个目录，咱们敲 `make`，敲完再敲一次，然后笔者把 `greet.cpp` 里那行注释改了几个字，敲第三次：

```terminal
$ make
g++ -std=c++20 -Wall -Wextra -Iinclude main.cpp greet.cpp -o hello
$ ./hello
你好，世界！
你好，Dr.
$ make
make: 'hello' is up to date.
$ make
g++ -std=c++20 -Wall -Wextra -Iinclude main.cpp greet.cpp -o hello
```

三段输出各有各的意思。谁来构建都一样，命令在文件里，不在谁的脑子里。文件变了它自己知道，`Makefile` 里 `hello` 后面列着它依赖的三个文件，`greet.cpp` 是其中之一，Make 发现这个文件比 `hello` 新，就重新跑了一遍。前面讲文件变多的时候，那个“改了 `greet.cpp` 没有重新编译”的麻烦，到这里是 Make 替咱们记着的。

`Makefile` 自己也带着假设，咱们从第一行看起。它写死了 `g++`，换到只装了 `clang++` 的电脑上，这一行就得改。警告选项、C++ 标准、路径，也都写在这个文件里，换一个环境就得动它。像这样跨平台地描述一个工程，有专门的工具做。CMake 是 2000 年由 Kitware 为美国国家医学图书馆的 ITK 项目做的，起因是需要一种跨平台的构建环境。它是什么、为什么出现，第 1 章构建与 CMake 的第一篇，[CMake 是什么][what-is-cmake]，讲得比这里细。这一章在站点的目录里现在叫 CMake 基础，是同一个章。它怎么用，也归这一章。

## 不止一个人，格式和行为都要有人管

程序能在一台电脑上重复编出来了，咱们再多请一个人。另一个人也在改这几个文件，新麻烦一个接一个来。头一个是格式。配套示例的 `05-more-people/` 里多了一个 `test_greet.cpp`，一个 14 行的检查程序，它调用一次 `greet`，看结果对不对。笔者拿它做了一件事，用 clang-format 把它分别按三种格式排一遍，一种按本仓库的 `.clang-format` 文件，一种按 Google 的风格，一种按 GNU 的风格，排出来的三份分别存成 `f_file.cpp`、`f_google.cpp` 和 `f_gnu.cpp`：

```terminal
$ clang-format --style=file:/home/charliechen/Tutorial_AwesomeModernCPP/.clang-format test_greet.cpp > f_file.cpp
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

前面六节，笔者收成一个说法。一个工程，除了源码，还有构建的描述，也就是编哪些文件、用什么标准、警告怎么开这些事。它有依赖，每一个依赖的头文件和二进制要配套。它有检查，格式交给工具统一，行为交给检查程序验证。它还有交付的流程，哪些文件一起发出去，发出去以前由谁来验一遍。这些都得写下来，不能只在谁的脑子里。

还有一样是走五步的时候一步一步冒出来的。走到不止一个人那一步，格式怎么排、检查怎么写，就不只是一个人和文件之间的事了，得大家说定一个做法，谁来了都照这个做法做，而且要能在很多电脑、很长的时间里照样重复。笔者把这样的说定叫约定。少了任何一样，程序在写它的人的电脑上照样能跑，换个人、换台电脑就未必。

源码在一个真实的仓库里占多大？笔者数了一个咱们已经用过的，fmt 的仓库。2026 年 11 月 27 日，它的默认分支上一共 148 个文件，3257782 字节，文件大小按 git 里 blob 的大小算，blob 是 git 里存文件内容的对象。其中真正是 C++ 源码的是 `include/` 和 `src/` 两个目录，加起来 20 个文件，710197 字节，约占百分之二十二。`test/` 一个目录是 69 个文件，1981278 字节，约占百分之六十一。剩下的一成多在 `doc/`、`support/`、`.github/` 和根目录。

根目录有 9 个文件，咱们按给谁看的分成两堆。给工具看的 5 个，笔者逐个说它们管什么。`.clang-format` 是 clang-format 的配置文件，clang-format 按它排代码。`.clang-tidy` 是 clang-tidy 的配置文件，clang-tidy 读代码，找风格问题和可疑的写法。`.cmake-format` 是 cmake-format 的配置文件，cmake-format 专门排 CMake 输入文件的版式。`.gitignore` 告诉 Git 哪些文件是有意不追踪的。`CMakeLists.txt` 是 CMake 的输入文件，工程的构建描述就写在里面。

给人看的 4 个，您打开任何一个开源仓库都能见到类似的一组。`README.md` 是项目说明，来的人从它看起。`LICENSE` 是项目的开源许可证。`CONTRIBUTING.md` 告诉想贡献的人该怎么贡献。`ChangeLog.md` 是变更记录。这 9 个文件里没有一个是 C++ 源文件。

“软件工程”这个词有一段来历。这个词在 1960 年代中期已经零星出现。1968 年 10 月，NATO 科学委员会在西德的加米施办了一次会议，会议的名字就叫软件工程，这个词从此流行开来。报告由两个人编辑，Peter Naur 和 Brian Randell。谁最早提出这个词有争议，这里不写。在笔者看来，这段来历和咱们这五步是对得上的，程序大到一个人记不住所有事的时候，就得有一整套办法来管。

前面说少了任何一样，换个人、换台电脑就未必能跑。对“换台电脑还能跑”，有一个更高的要求，叫可重复构建。reproducible-builds.org 给的定义是：给定同样的源代码、构建环境和构建指令，任何一方都能重新做出所有指定产物的逐位相同的副本。咱们前面看到的 `Makefile`，做到的是谁来构建，跑的都是同一条命令。离在任何一台电脑上都做出逐位相同的文件，还差着构建环境这一层。

## 麻烦不会消失，只会被管理

咱们把五步各自冒出来的麻烦排成一张表，右边是这一卷里管它的章。

| 冒出来的麻烦                                       | 归哪一章管                   |
| -------------------------------------------------- | ---------------------------- |
| 文件多了，编哪些、产物是什么、哪个过期了，要有人记 | 第 1 章，构建与 CMake        |
| 用了库，头文件和二进制要配套，库从哪来、是什么版本 | 第 2 章，依赖与包管理        |
| 换一台电脑，C++ 标准、警告选项、路径都跟着人走     | 第 1 章，构建与 CMake        |
| 多一个人，格式要统一，行为要有检查                 | 第 4 章测试，第 5 章代码质量 |
| 交给用的人，一组文件和它们的版本要一起验           | 第 6 章，持续集成与发布      |

咱们看表里的每一行，都是把一件原本靠人记的事，交给一个工具或者一套流程来管。接下来的路线是第 1 章构建与 CMake，第 2 章依赖与包管理，第 3 章调试，第 4 章测试，第 5 章代码质量，第 6 章持续集成与发布，方法讲完，实践话题拿真库用一遍。[一个 C++ 项目从写完到交付][to-delivery] 把右边那一列展开，从构建到发布排成一条线。

## 配套示例

配套示例在 `code/examples/vol7/engineering-intro/` 下，咱们按目录过一遍。每个目录是 `greet` 走到某一步时的样子。`01-single-file/` 里只有 `main.cpp`。`02-many-files/` 里有 `main.cpp`、`greet.cpp` 和 `include/greet.h`。`03-using-a-library/` 有三处，`greet/` 里是 `include/greet.h` 和 `src/greet.cpp`，`app/` 里是用库的 `main.cpp`，`fmt_demo/` 里是用 fmt 的 `main.cpp`。`04-another-machine/` 里是三个源文件和一个 `Makefile`。`05-more-people/` 里多了一个 `test_greet.cpp`。`06-delivery/` 里是三个源文件。每个目录怎么构建，写在 `code/examples/vol7/engineering-intro/README.md` 里。您进到对应目录，照着本文的命令敲，可以看到同样的现象。报错里的临时文件名、`ldd` 列出的地址，每次运行都不一样，会和您那里的不同。有几步笔者没有列命令：用 Git 比版本的那几条，把 `greet.cpp` 改坏的那一步。编出来的 `.o`、`.a`、`.so` 和可执行文件，请不要提交。

## 参考资料

- [GCC 16 发布说明][gcc16-changes]，C++ 一节里有默认标准改成 `-std=gnu++20` 的原句。
- [GCC CPP 手册，Search Path][cpp-search-path]，带引号的 `#include` 默认到哪里找。
- [GCC 手册，Warning Options][gcc-warnings]，`-Wall -Wextra` 是一批警告选项的开关。
- [GCC 手册，Code Gen Options][gcc-codegen]，`-fPIC` 的条目。
- [GNU ld 手册，Options][ld-options]，`-l` 后面写的是名字。
- [GNU binutils 手册，nm][binutils-nm]，`nm` 列的是目标文件里的符号。
- [GNU libstdc++ 手册，ABI][libstdcxx-abi]，同一个系列里新版库保留旧版符号。
- [Make (software)，Wikipedia][make-wiki]，记有 Stuart Feldman 在贝尔实验室写成 Make，早期版本完成于 1976 年 4 月。
- [GNU Make 手册][make-manual]，Make 靠文件的最后修改时间决定哪些文件需要更新，上面 `make` 重新构建那一段讲的就是这个机制。
- [CMake 官方历史页][cmake-history]，CMake 在 2000 年为 ITK 项目而做。
- [Software engineering，Wikipedia][se-wiki]，1968 年的 NATO 会议。会议报告由 Peter Naur 和 Brian Randell 编辑，见 [报告 PDF][nato-report]。
- [reproducible-builds.org，可重复构建的定义][repro-def]。
- fmt 仓库根目录那 9 个文件的出处：[.gitignore][git-ignore]、[CONTRIBUTING.md][contributing-file]、[CMakeLists.txt][cmake-language]、[.clang-format][clang-format-doc]、[.clang-tidy][clang-tidy-doc]、[.cmake-format][cmake-format-doc]、[ChangeLog.md][keep-a-changelog]。`README.md` 和 `LICENSE` 没有取到原句，用的是最朴素的说法。

[what-is-cmake]: ../chapter01-cmake-fundamentals/01-what-is-cmake.md
[to-delivery]: 02-from-code-to-delivery.md
[gcc16-changes]: https://gcc.gnu.org/gcc-16/changes.html
[cpp-search-path]: https://gcc.gnu.org/onlinedocs/cpp/Search-Path.html
[gcc-warnings]: https://gcc.gnu.org/onlinedocs/gcc/Warning-Options.html
[gcc-codegen]: https://gcc.gnu.org/onlinedocs/gcc/Code-Gen-Options.html
[ld-options]: https://sourceware.org/binutils/docs/ld/Options.html
[binutils-nm]: https://sourceware.org/binutils/docs/binutils/nm.html
[libstdcxx-abi]: https://gcc.gnu.org/onlinedocs/libstdc++/manual/abi.html
[make-wiki]: https://en.wikipedia.org/wiki/Make_(software)
[make-manual]: https://www.gnu.org/software/make/manual/make.html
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
