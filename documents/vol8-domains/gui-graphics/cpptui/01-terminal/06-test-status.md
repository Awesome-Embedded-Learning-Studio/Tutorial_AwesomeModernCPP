---
title: "给状态行写一个会失败的测试"
chapter: 1
order: 6
description: "CppTUI 第 6 课：用 CTest 检查状态行的数字顺序，交换参数读一次失败报告再改回来，看看通道名换成汉字以后按字节补空格为什么会错位"
tags: [host, cpp-modern, beginner, 实战]
difficulty: beginner
platform: host
cpp_standard: [23]
prerequisites: ["不用颜色，怎么让标题和读数一眼分开？"]
related: ["把一个“雪”字读成一个码点"]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 给状态行写一个会失败的测试

上一课咱们在[不用颜色，怎么让标题和读数一眼分开？](05-monochrome.md)里把两行读数排齐了。要是哪天把状态行的 `3/4` 写成了 `4/3`，您拿纸稿去比位置还真看不出毛病来，数字占的格子压根儿没变。

## 让 CTest 检查数字的顺序

咱们把要求写得具体点：程序的输出里得有 `通道  3/4`，连中间的两个空格也算上。检查输出的活就交给 CMake 自带的测试工具 CTest。待会儿咱们故意把两个参数写反，看看它怎么报错。

## 在 CMakeLists.txt 里写下测试条件

请您在 `~/my-tui` 里新建 `CMakeLists.txt`，跟上节的 `main.cpp` 放在一起。咱们用它告诉 CMake 怎样构建程序、怎样测试：

```cmake
cmake_minimum_required(VERSION 3.20)
project(MyTui LANGUAGES CXX)
add_executable(tui main.cpp)
target_compile_features(tui PRIVATE cxx_std_23)
enable_testing()
add_test(NAME status.line COMMAND tui)
set_tests_properties(status.line PROPERTIES PASS_REGULAR_EXPRESSION "通道  3/4")
```

头两行咱们给 CMake 定了最低版本 3.20，工程的名字叫 `MyTui`，用的语言是 C++。`add_executable` 说 `tui` 这个可执行文件是从 `main.cpp` 编出来的。咱们在 `target_compile_features` 里写的 `cxx_std_23`，要求编译 `tui` 时至少用 C++23 的模式。具体用什么选项得看 CMake 和您用的编译器，不一定是上一课咱们手敲的 `-std=c++23`。

接着咱们用 `enable_testing()` 启用测试，用 `add_test` 注册了一个名叫 `status.line` 的测试，执行的命令就是运行 `tui`。末行的 `PASS_REGULAR_EXPRESSION` 指定了要在输出里找的文字模式，也就是咱们常说的正则表达式。这里写的是 `通道  3/4`，找不到它测试就失败了。至于下面的两行有没有排齐，咱们可没让 CTest 检查。

## 动手：配置、编译、测试、运行

存好了配置文件，咱们把 `main.cpp` 的内容换成下面一版。生成状态行的代码抽成了 `status` 函数，咱们特意保留了原来的 `SCK`，好跟新加的 `时钟` 排在一起比一比：

```cpp
#include <iostream>
#include <string>

std::string status(int visible, int total) {
    return "通道  " + std::to_string(visible) + '/' + std::to_string(total);
}

int main() {
    std::cout << "\x1b[1;7m SPI \x1b[0m\n\n";
    std::cout << status(3, 4) << '\n';
    for (std::string label : {"SCK", "时钟"}) {
        label.resize(8, ' ');
        std::cout << label << "[x]\n";
    }
}
```

请您在终端里用 `cd ~/my-tui` 进入工程根目录，后面的命令都在这里敲。这回咱们还得检查一下构建和测试用的工具，因为这里按 Linux 下的 Unix Makefiles 来讲，CMake 生成的构建文件要交给 make 执行。

请您分别运行 `cmake --version`、`ctest --version` 和 `make --version`。如果您用的是 Ubuntu，缺了工具可以用 `sudo apt install cmake make` 安装。装好以后请您再查一遍版本，确认 CMake 和配套的 CTest 都是 3.20 或更新的版本，`make` 也能报出自己的版本号。

现在咱们让 CMake 读取当前目录里的 `CMakeLists.txt`。`-S .` 里的点指的就是当前目录，而 `-B build` 指定了生成的构建文件放在哪儿：

```bash
cmake -S . -B build
```

有了构建文件，咱们就可以编译 `tui` 了。咱们用 `--parallel 2` 让构建工具最多同时执行两个任务。不过这里只有一个 `main.cpp`，得等它编译完了才能链接出 `tui`：

```bash
cmake --build build --parallel 2
```

接下来咱们请 CTest 到 `build` 目录里找刚才注册的测试。它会运行 `tui` 并自动比对程序的输出，咱们看报告就行了：

```bash
ctest --test-dir build --output-on-failure
```

```text
100% tests passed out of 1
```

测试通过了，说明 CTest 找到了 `通道  3/4`。`--output-on-failure` 要求 CTest 在失败时打印程序的输出。想看这回的画面，您得运行刚编出来的 `./build/tui`，别再敲上一课的 `./tui`：

```bash
./build/tui
```

```text
 SPI

通道  3/4
SCK     [x]
时钟  [x]
```

咱们照上节的写法在标题两侧各放了一个空格。网页上的输出和下面的失败报告都省略了行尾的空格。

## 故意弄坏一次，读一遍失败报告

现在请您把 `main.cpp` 里的 `status(3, 4)` 改成 `status(4, 3)`，把当前可见的通道数和总数调个位置。测试条件咱们不改，保存了源码就重跑下面两条命令：

```bash
cmake --build build --parallel 2
ctest --test-dir build --output-on-failure
```

```text
1/1 Test #1: status.line ......................***Failed  Required regular expression not found. Regex=[通道  3/4
]  0.00 sec
 SPI

通道  4/3
SCK     [x]
时钟  [x]


0% tests passed, 1 tests failed out of 1

The following tests FAILED:
	  1 - status.line (Failed)
```

请您把报告开头的 `Regex=` 和中间的程序输出对着读。CTest 要找的是 `通道  3/4`，程序给的却是 `通道  4/3`，所以 `status.line` 失败了。咱们把 `main.cpp` 里的调用改回 `status(3, 4)` 并保存，再按上面的顺序重跑构建和测试两条命令，就能看到 `100% tests passed out of 1` 了。

## 通道名换成汉字，右边的 `[x]` 歪了

回到刚才 `./build/tui` 的画面，您看 `SCK` 和 `时钟` 后面的 `[x]`，两边的左方括号并没有排成一列。明明都用 `resize(8, ' ')` 补到了八个字节，怎么会歪？咱们把输出交给 `od` 数字节：

```bash
./build/tui | od -An -tx1
```

```text
 1b 5b 31 3b 37 6d 20 53 50 49 20 1b 5b 30 6d 0a
 0a e9 80 9a e9 81 93 20 20 33 2f 34 0a 53 43 4b
 20 20 20 20 20 5b 78 5d 0a e6 97 b6 e9 92 9f 20
 20 5b 78 5d 0a
```

字节数一摆出来就明白了。`resize(8, ' ')` 数的是字节，咱们数出 `SCK` 占三个字节，`resize` 就补了五个空格凑到八。而 `时钟` 两个字各占三个字节的 UTF-8 编码，`e6 97 b6` 对应的是时字，`e9 92 9f` 对应的是钟字，两个字合起来一共占了六个字节，只剩两个空格的位置。可咱们要补齐的是显示宽度，也就是这串字在终端里占了几格。`SCK` 加上五个空格占了八格，`时钟` 本身只占了四格，补了两个空格也才六格，难怪它后面的 `[x]` 往左挪了两格。下一课咱们从 UTF-8 的字节里逐个解出码点，到了第 8 课再算每个码点的列宽。

## 参考资料

- [add_test 命令文档，CMake 3.20](https://cmake.org/cmake/help/v3.20/command/add_test.html)
- 本课改动的源码：<https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/tree/main/code/volumn_codes/vol8-labs/cpptui/course/06>
