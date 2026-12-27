---
title: "把一次操作变成能反复运行的测试"
chapter: 9
order: 51
description: "CppTUI 第 51 课：在工程里新增 replay_test.cpp，用回放的按键事件驱动逻辑分析仪、计数器、配置器和仪表盘，比对纯文本快照并接进 CTest"
tags: [host, cpp-modern, intermediate, 实战]
difficulty: intermediate
platform: host
cpp_standard: [23]
prerequisites: ["让不同系统把按键交给同一份界面代码"]
related: ["让配置器借用仪表盘的画法"]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 把一次操作变成能反复运行的测试

[上一节](50-portable.md)咱们把来自终端的转义序列和 Windows 的虚拟键码都转换成了 `Arrow`，两路按键也就走上了同一个接口，`keys_test` 验了那层适配。不过笔者接着写就发现，那样的测试只盯着接口本身，界面的按钮和列表还是得靠人手去点，点起来慢、漏了哪处也没有人喊。所以本课咱们干一件干脆的事：把模拟按键直接喂给界面，画面画完以后存一份纯文本的快照来对比，再把它接进咱们的 CTest 里统一跑。工程还是上一课的同一份，咱们没有另开目录。这里说的回放，指的是程序自己按顺序发出一串本来要靠手指敲出来的按键事件，咱们每次改动都能这么查一遍。

## 一份测试，四个控件

新增的文件叫 `replay_test.cpp`，咱们把项目里已有的逻辑分析仪（`TinyScope`）、居中计数器（`CenteredCounter`）、`TinyBoard` 的配置表单面板和仪表盘（`Responsive`）全塞了进去，完整的源码在下面。

```cpp
#include "board.hpp"
#include "centered_counter.hpp"
#include "responsive.hpp"
#include "tiny_scope.hpp"

int main() {
    using tui::Event;
    tui::Size size{88, 26};
    TinyScope scope;
    for (auto key : {"\x1b[B", " ", "\x1b[A"}) scope.update({Event::key, key}, size);
    auto screen = scope.frame(size).plain();
    if (!screen.contains("通道  3/4") || !screen.contains("[ ] MOSI")) return 1;

    CenteredCounter counter;
    counter.update({Event::key, "\r"}, size);
    if (!counter.frame(size).plain().contains("计数  1")) return 2;
    counter.update({Event::key, "\x1b[Z"}, size);
    counter.update({Event::key, "\r"}, size);
    if (counter.value != 0) return 3;

    TinyBoard board;
    board.focus = Form::preview;
    board.update({Event::key, "\r"}, size);
    auto snapshot = board.pending;
    board.update({Event::key, "\r"}, size);
    board.focus = Form::project;
    board.update({Event::key, "\x01"}, size);
    board.update({Event::key, "A"}, size);
    for (int i = 0; i < 20; ++i) board.update({Event::tick}, size);
    if (board.saved != snapshot || board.focus != Form::project) return 4;
    if (!board.update({Event::key, "q"}, size) || board.name != "Aq") return 5;

    Responsive monitor;
    monitor.update({Event::key, " "}, size);
    auto samples = monitor.probes[0].sample;
    monitor.update({Event::tick}, size);
    monitor.update({Event::key, "\x1b[C"}, size);
    if (monitor.probes[0].sample != samples || monitor.interval().count() != 0) return 6;
    if (!monitor.frame({30, 8}).plain().contains("24s")) return 7;
    std::cout << "scope, counter, board, monitor ok\n";
}
```

逐段说咱们在验什么。开头的 `Size{88, 26}` 是一帧画面的宽和高，控件画图的时候都要用它。

逻辑分析仪 `TinyScope` 的那段连发三下方向键加空格，咱们拿 `frame(size).plain()` 取来一帧纯文本，`plain` 的意思是不带颜色标记、只剩字，所以能拿 `contains` 直接去找“通道  3/4”和 MOSI 那行的选框，找不到的时候就返回 1。拿一帧文字当比对对象的做法就是快照对比，机器替您核对画面，比咱们人眼扫一遍可靠。

居中计数器 `CenteredCounter` 的那段验的是回车加一以后，咱们再用 Shift+Tab 挪走焦点，接着咱们再回车，这时计数也不会误加了，所以拿 `counter.value` 的字段直接比对，咱们看到它等于 0 才算通过。

`TinyBoard` 的那段最绕，咱们把焦点挪到预览区记下待存的内容，再到工程区按 Ctrl+A 和字母 `A` 改了名，随后空转了 20 拍时钟，确认保存的内容没有被搅乱、焦点也没有漂。

仪表盘 `Responsive` 的那段验空格暂停以后，时钟走了采样却不再增加，时窗挪动也不影响已存的样本，最后咱们在 30 列的小画面里找到“24s”，顺带试了它对小尺寸的适应。每个返回值对应的是一处判断，报错的时候一眼就知道坏在哪。

## 接进 CTest

测试写好了得让 CMake 认识它。这一课的 `CMakeLists.txt` 在下面，咱们逐块说明改了哪里。

```cmake
cmake_minimum_required(VERSION 3.20)
project(MyTui LANGUAGES CXX)
add_library(base INTERFACE)
target_include_directories(base INTERFACE ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_features(base INTERFACE cxx_std_23)
add_executable(tui main.cpp)
target_link_libraries(tui PRIVATE base)
enable_testing()
add_executable(status_test status_test.cpp)
target_link_libraries(status_test PRIVATE base)
add_test(NAME status.line COMMAND status_test)
set_tests_properties(status.line PROPERTIES PASS_REGULAR_EXPRESSION "通道  3/4")
add_executable(text_test text_test.cpp)
target_link_libraries(text_test PRIVATE base)
add_test(NAME text.width COMMAND text_test)
foreach(name IN ITEMS keyboard keys replay)
    add_executable(${name}_test ${name}_test.cpp)
    target_link_libraries(${name}_test PRIVATE base)
    add_test(NAME ui.${name} COMMAND ${name}_test)
endforeach()
add_executable(tty_test tty_test.cpp)
target_link_libraries(tty_test PRIVATE base)
add_test(NAME terminal.restore COMMAND tty_test $<TARGET_FILE:tui>)
```

前半段和之前是一样的，`status.line` 和 `text.width` 咱们原样留着，所以没动。中间的 `foreach` 把 `keyboard_test.cpp`、`keys_test.cpp` 和新来的 `replay_test.cpp` 三个测试用一个循环登记成了 `ui.keyboard`、`ui.keys`、`ui.replay`，写法上省了三遍重复，咱们读起来也容易看出它们是一类。末尾的 `tty_test` 沿用第 49 课（[用伪终端检查退出后的屏幕和输入](49-restore.md)）的写法，它要真的开一个内核伪终端让程序跑起来再退出，`$<TARGET_FILE:tui>` 的生成器表达式会把 `tui` 可执行文件的路径填进去，CTest 替咱们传参。

## 编译和统一跑

咱们在工程目录里操作，下面的三步挨着来。头一步咱们配置并生成构建目录：

```text
$ cmake -S . -B build
```

第二步咱们编译，全部的目标一遍过，`--parallel 2` 的意思是开两个任务并行。真实的输出里七个目标各报了一行 Built target，中间的几行和前面雷同，所以下面只保留末尾的最后一行，其余的几行都省略掉了：

```text
$ cmake --build build --parallel 2
[100%] Built target replay_test
```

第三步咱们让 CTest 把六个测试全跑了一遍。咱们是在从第一课累积下来的 `~/my-tui` 工程里配置的，跑之前又把全部的源文件连同这一课的 `replay_test.cpp` 拷进了临时目录，所以输出里的路径是 /tmp 开头的。下面的输出是完整的，`terminal.restore` 花了 0.06 秒，比别的慢了些，因为它真开了一个伪终端：

```text
$ ctest --test-dir build --output-on-failure
Test project /tmp/cppclass-51.kz0d5jso/source/build
    Start 1: status.line
1/6 Test #1: status.line ......................   Passed    0.00 sec
    Start 2: text.width
2/6 Test #2: text.width .......................   Passed    0.00 sec
    Start 3: ui.keyboard
3/6 Test #3: ui.keyboard ......................   Passed    0.00 sec
    Start 4: ui.keys
4/6 Test #4: ui.keys ..........................   Passed    0.00 sec
    Start 5: ui.replay
5/6 Test #5: ui.replay ........................   Passed    0.00 sec
    Start 6: terminal.restore
6/6 Test #6: terminal.restore .................   Passed    0.06 sec

100% tests passed out of 6

Total Test time (real) =   0.07 sec
```

咱们看到六个测试全部通过，就说明按钮、列表的交互逻辑不靠人手也有兜底了。要留意的是最后的 `terminal.restore`，它得在带伪终端的环境里跑，咱们的 WSL2 正好有，所以它能过。在精简的容器里没有伪终端，它就会失败了，这不是测试坏了。

## 一个能试错又改回的小实验

咱们想亲眼看看测试肯不肯报错的话，可以故意改坏其中的一处，所以笔者把 `replay_test.cpp` 里的 `contains("计数  1")` 改成了 `contains("计数  2")`，重新编译了再跑一遍 `ctest --test-dir build --output-on-failure`。咱们改坏了这个判断以后，看到输出里就只有 `ui.replay` 一行变成了 `***Failed`，而别的五个照常通过，因为每个测试是独立的进程，一个坏了也不牵连别的。CTest 的那一行状态里不会打印程序自己的退出码，咱们想看退出码的话，就得直接运行编出来的 `replay_test`，那时进程返回的正是代码里 `return 2` 的那个 2。看完咱们把 `2` 改回了 `1`，再编译再跑了一遍，六行就又全部通过了。

## 哪些验过，哪些还没

笔者这一课的实测是在 WSL2 里的 Arch Linux 上做的，用的编译器是 GCC 16.2.1，全部的按键都由程序回放，咱们没有安排真人碰键盘。桌面环境下的交互、原生 Windows 上的控制台，这两块咱们照旧没有验，所以别把这里的判断外推到那边。下一课咱们试着让配置器调用 `plot/bars.hpp` 里的 `tui::bars`，把最近几次的采样频率画成一条小图。

## 本课源码

- [course/51 目录（replay_test.cpp 与 CMakeLists.txt）](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/tree/main/code/volumn_codes/vol8-labs/cpptui/course/51)
