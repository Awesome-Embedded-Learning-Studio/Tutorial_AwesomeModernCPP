---
title: "从一个文件到用上一个库"
description: "问候程序 greet 走前两步：文件变多，头文件和源文件分家；用上库，头文件和二进制两半配套。漏文件、两半不同步，各造一次事故看现象"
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
reading_time_minutes: 14
prerequisites:
  - "vol1 ch00: 第一个程序"
related:
  - "从换一台电脑到交给用的人"
  - "一个 C++ 项目从写完到交付"
  - "CMake 是什么——构建系统生成器的两段式流水线"
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 从一个文件到用上一个库

“好了！CharlieChen114514！”，笔者猜测到这里，可能一些朋友比较着急，已经打算丢弃掉 tamcpp 了。“不要再陈述你那无聊的理论了！我需要的是拿他干活！拿C++干活！完成我的杰作！”

那好，满足您！我们这个卷的一个征程，就是学习如何书写一个较为合格的C++工程！

> 嗯？啥叫较为合格呢？答案是笔者认为一个工程没有对错，只有合适。我喜欢把一个合适于对应场景的工程组织叫做合格的工程。可以理解为：“解决了问题的工程代码是合格的代码”，为什么又要加一个较为呢？是因为笔者认为这个路很长，我自己都在攀爬，自然，不敢乱说我写的东西就是好（甚至可能沾不上好这个字，QAQ）

之前的日子里，我们往往都是一个 `main.cpp` 包办了我们所有的逻辑。我们敲下终端里的一条 `g++ main.cpp`，目录里多出一个 `a.out`（哦可能您有点想法的，-o指定一下输出文件），再敲 `./a.out`，程序就跑起来了。

Good Job！你的判题程序或者是老师或者是你的死党发出了如下的感叹。

Well。对于IDE人士（我的意思是，使用IDE开发工程的朋友，没事我也是，哈哈！），通常就是点一个运行按钮。笔者想做的，是让同一个问候程序 `greet` 往前走五步：文件变多，用上库，换一台电脑，多几个人，交给用的人。每走一步，咱们都会看到一件新的事要从人的脑子里挪出去，记在别的地方。

> 本文的输出是在一台 Linux x86_64 的电脑上(WSL2)跑出来的，GCC 16.2.1，Clang 23.1.3，还有 fmt 12.2.0，它是一个做格式化输出的库。您机器上的数字可能和这里的不一样，这不影响咱们要看的东西。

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

报错了！实际上，如果你是从IDE过来的朋友，会下意识的想起来：“点一下这里，勾一下那里，OK这个头文件加进来了”。其实，映射到编排编译步骤这边看到的场景是这样的：

1. 报错的两个文件都抱怨`greet.h`找不到：No such file or directory
2. 这是因为，编译器自己不会自己找目录，必须要有人告诉他，你需要到 `include/` 目录下找东西。
3. 那为什么需要找呢？因为带引号的 `#include` 默认到当前文件所在的目录找，找不到再到一组系统目录里找，`include/` 不在其中。
4. 所以您得告诉它去 `include/` 找，这是 `-I` 选项干的事。

咱们补上 `-Iinclude`，却故意只给 `main.cpp`，把 `greet.cpp` 漏在外面：

```terminal
$ g++ -Iinclude main.cpp -o hello
/usr/bin/ld: /tmp/ccCMhnAh.o: in function `main':
main.cpp:(.text+0x4b): undefined reference to `greet(std::__cxx11::basic_string<char, std::char_traits<char>, std::allocator<char> > const&)'
collect2: error: ld returned 1 exit status
```

妈妈生的！这是哪一出呢？

冷静下来，喝口水扶下额。看清楚：前一个是 `main.cpp:3:10:` 打头，说的是 `fatal error`，那是编译器在读 `main.cpp` 的时候报的。后一个打头的是 `/usr/bin/ld`，它是链接器。您平时敲的 `g++` 其实是 GCC 的驱动程序，它按顺序调用真正干活的几个程序，编译器编完了，再通过 `collect2` 去调链接器。所以链接这一步的报错，打头的是 `/usr/bin/ld`，收尾的是 `collect2`。本篇为了说话方便，把从源码到目标文件这一段叫编译，把从目标文件到可执行文件这一段叫链接。链接器开口说话，意思是编译那一段已经过了，卡住的是链接那一段。

它在抱怨 `undefined reference`，也就是找不到定义。`main.cpp` 里只有对 `greet` 的调用，加上头文件里的一句声明。`greet` 的函数体在 `greet.cpp` 里，而 `greet.cpp` 没有被交给编译器。链接器拿着 `main.cpp` 的目标文件去找 `greet` 的定义，哪里都没有，只好报错。咱们把 `greet.cpp` 也给上，就通了。

> 啥？不清楚？我想想看，你也许真的需要去《编译与链接》这一卷去读一下，地址就在这里: [编译与链接深入](/compilation/)，先看第一篇[从 .cpp 到可执行文件的四个阶段](/compilation/01-compilation-pipeline)。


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

前两条命令各编各的，`main.cpp` 变成 `main.o`，`greet.cpp` 变成 `greet.o`。`ls -l` 的输出有很多列，命令末尾接的 `awk '{print $5, $9}'` 是为了只留大小和文件名两列。编的时候两个文件互相不知道对方的存在。咱们把最后一条命令单独看，它不带 `-c`，也不碰任何 `.cpp`，只拿两个目标文件拼出 `hello`，这一步是链接。所以一行 `g++ -Iinclude main.cpp greet.cpp -o hello`，背后是从源码到目标文件走两回，最后链接一次，文件越多，前一段走的次数越多。链接器怎么认目标文件里的名字，[编译与链接那一卷](/compilation/)讲，本篇只看现象。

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

> 比如说，笔者从事的工作的工程代码量飙到了近千万行，小几万份文件，如此巨大的工程量，我们要是再按照手搓的方式组织，哼哼。。。

## 用了一个库，库是分开的两半

`greet` 现在有自己的头文件和源文件，别的程序想用它，不必再把 `greet.cpp` 拷过去一起编。

可能有朋友不太理解我这个话的弦外之音。如果你编程足够多，应该意识到C++是一个声明和实现分离的语言，头文件往往习惯性的承载声明的功能，告诉外部程序我们提供对应的接口功能，实现则是把声明画的大饼给圆回来。

咱们可以把 `greet` 单独编好，打成一个包，这个包就是库。配套示例的 `03-using-a-library/` 目录里有三处：`greet/` 是做库的那一边，`app/` 是用库的那一边，`fmt_demo/` 里是一个用别人库的小程序。`greet/` 里的 `greet.h` 和 `greet.cpp` 您已经见过，内容没变，只是 `greet.cpp` 里的 `#include` 从引号写法换成了尖括号写法。咱们在 `greet/` 里把 `greet.cpp` 编成目标文件，再用 `ar` 把它打成一包，起名 `libgreet.a`，`ls -l` 后面接的 `awk` 还是只留两列：

```terminal
$ cd greet
$ g++ -Iinclude -c src/greet.cpp -o greet.o
$ ar rcs libgreet.a greet.o
$ ls -l libgreet.a greet.o | awk '{print $5, $9}'
30352 greet.o
34058 libgreet.a
```

咱们把库分成两半看。一半是头文件 `greet.h`，它告诉编译器有一个函数叫 `greet`，接收什么，返回什么。有了它，编译用库的程序时，那句 `greet("世界")` 才能通过检查。另一半是 `libgreet.a`，里面是编好的机器码，链接的时候要拿它去对 `greet` 的定义。编译器只看头文件，链接器只看二进制，两半分别交给两个工具。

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

四次运行，笔者挨着说。头文件在哪，靠 `-I`。第一次什么都没给，报的还是上一节那个 `No such file or directory`，咱们知道它是编译那一段报的。库名靠 `-l`，`-l` 后面写的是名字，不是文件名，咱们写 `-lgreet`，意思是去找一个叫 `libgreet` 的库（我说一下，这个至少在glibc是这样的），`lib` 前缀和 `.a`、`.so` 后缀都不用写。第二次给了 `-I`，没给库名，编译过了，链接报了那个熟悉的 `undefined reference`。第三次给了 `-lgreet`，链接器知道要找 `libgreet` 了，却不知道去哪找。库在哪，靠 `-L`。第四次三样都给上，就通了。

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

咱们把这个 `undefined reference` 和上一节漏掉 `greet.cpp` 的那个放在一起看。两个长得一样，打头的都是 `/usr/bin/ld`，原因却完全是另一回事。上一节是编译器根本没见过 `greet` 的定义。这一回定义见过，也编出来了，只是编的是旧的 `greet.cpp`，里面没有两个参数的版本。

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

这个 fmt 是谁装的，装的是哪个版本，咱们写 `fmt_demo` 的时候没有想过。换一台电脑，可能根本没装，也可能装的是别的版本。把库装到机器上，从哪来，放在哪，是什么版本，这本身是一件要管的事。它归第 2 章，依赖与包管理。章号是本篇第一次出现，笔者在这里交代一下：这一卷的章从 0 编起，第 0 章就是您正在读的三篇导论，往后第 1 章讲构建与 CMake，第 2 章讲依赖与包管理，一章一章往下数。导论之后的各章讲方法，方法讲完，实践话题拿真库用一遍，讲配置文件和日志的篇目就在那里，它们不占章号。

`greet` 到这儿走完了前两步：文件变多，用上库。后三步，换一台电脑，多几个人，交给用的人，咱们在下一篇《从换一台电脑到交给用的人》里接着走。

## 配套示例

配套示例在 `code/examples/vol7/engineering-intro/` 下，本篇用到前三个目录。`01-single-file/` 里只有 `main.cpp`。`02-many-files/` 里有 `main.cpp`、`greet.cpp` 和 `include/greet.h`。`03-using-a-library/` 有三处，`greet/` 里是 `include/greet.h` 和 `src/greet.cpp`，`app/` 里是用库的 `main.cpp`，`fmt_demo/` 里是用 fmt 的 `main.cpp`。后面三个目录是下一篇的。每个目录怎么构建，写在 `code/examples/vol7/engineering-intro/README.md` 里。您进到对应目录，照着本文的命令敲，可以看到同样的现象。报错里的临时文件名每次运行都不一样，会和您那里的不同。编出来的 `.o`、`.a` 和可执行文件，请不要提交。

## 参考资料

- [GCC CPP 手册，Search Path][cpp-search-path]，带引号的 `#include` 默认到哪里找。
- [GNU ld 手册，Options][ld-options]，`-l` 后面写的是名字。

[cpp-search-path]: https://gcc.gnu.org/onlinedocs/cpp/Search-Path.html
[ld-options]: https://sourceware.org/binutils/docs/ld/Options.html
