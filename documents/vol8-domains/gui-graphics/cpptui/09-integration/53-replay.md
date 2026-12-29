---
title: "53 · 把一次操作变成能反复运行的测试"
chapter: 9
order: 53
description: "给 TinyScope 重放方向键和空格，故意少按最后一下，看看画面已经不一样了，为什么测试还肯通过。"
tags: [host, cpp-modern, intermediate, 实战]
difficulty: intermediate
platform: host
cpp_standard: [23]
prerequisites: ["52 · 让不同系统把按键交给同一份界面代码"]
related: ["54 · 让配置器借用仪表盘的画法"]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 53 · 把一次操作变成能反复运行的测试

您还记得[第一次关掉 MOSI](../05-scope/24-channels.md)时按了哪几个键吗？笔者提醒您一下，开头高亮在 SCK 上。咱们按 `↓`，按空格，再按 `↑`。

请点一下右边的波形，让演示收到键盘输入，也可以直接用图下那三个键。按完以后，点「回到开头」，再逐次点「回放一步」。这次请您留意最后那一下 `↑`，看看它让哪条波形发生了变化。

<CppTuiScope />

一条也没有。那如果笔者写个程序，替您检查屏幕上有没有 `通道  3/4`，再看看 MOSI 前面是不是个空方框，能查出来我偷懒少按了最后一下吗？

咱们真写一个试试。

## 给 TinyScope 发按键，非得打开终端吗？

[上回给仪表盘发 Q](./51-restore.md)，咱们要开一对伪终端，还得等它设好输入模式。这回笔者连 `tui` 都不想启动。您看 `TinyScope` 的 `update`，它怎么知道方向键是从键盘上按出来的，还是笔者在程序里写进去的呢？

在 `~/my-tui` 新建 `replay_test.cpp`。下面几段连起来是同一个文件。第一段从 `main` 开始，咱们暂时不写结尾的右花括号。

```cpp
#include "board.hpp"
#include "centered_counter.hpp"
#include "responsive.hpp"
#include "tiny_scope.hpp"

int main() {
    using tui::Event;
    tui::Size size{88, 26};
    TinyScope scope;
    for (auto key : {"\x1b[B", " ", "\x1b[A"}) {
        scope.update({Event::key, key}, size);
    }
    auto screen = scope.frame(size).plain();
    if (!screen.contains("通道  3/4") || !screen.contains("[ ] MOSI")) return 1;
```

这里跳过了终端和解码器。`update` 每回收到一个已经分好的按键，仍然用咱们现在的 `Event::text` 表示。您在[上一篇](./52-portable.md)单独试过的 `Arrow` 还没接进 `TinyScope`。网页里录下的操作也不用下载，笔者把要重演的那一小段按原来的次序写在了循环里。

咱们管这种做法叫**事件回放**。您把初始状态和窗口大小定下来，按顺序把事件送给界面，想停在哪一步，就在哪一步把画面取出来。Qt 6 的 GUI 测试文档里也有个很小的例子，用 `QTest::keyClicks` 给输入框打字，再查里面的文字。它送的是 Qt 内部的事件，所以这个实验并不要求操作系统真的把键盘焦点交给那个窗口。<RefLink :id="1" preview="Qt Test 在示例里向 QLineEdit 发送内部事件，再核对输入框的内容。" />

`plain()` 取出了此刻这一帧的纯文本，您可以把它看成一张只留下文字和空格的快照。咱们没有把整张快照存成一个文件挨个字符地比。哪天您把右侧波形挪远了两列，MOSI 还是关着的，笔者不想因为这两列空格让测试报错。

不过，放过这两列空格的同时，咱们好像连焦点也一块儿放过了。等编好了咱们回来查它。

## 要知道清零好不好使，得先让它有个数可清

```cpp
    CenteredCounter counter;
    counter.update({Event::key, "\r"}, size);
    if (!counter.frame(size).plain().contains("计数  1")) return 2;
    counter.update({Event::key, "\x1b[Z"}, size);
    counter.update({Event::key, "\r"}, size);
    if (counter.value != 0) return 3;
```

又见面了，[加一和清零](../06-widgets/31-capture.md)。计数一开始就是 0，要是直接去按清零，按钮根本没接回调也看不出来。咱们这回先在「加一」上按一次回车，然后用 `Shift+Tab` 从第一枚按钮绕回末尾的「清零」，再按回车。

您看这两处检查写得不大对称。第一次查的是画面上有没有 `计数  1`，第二次怎么直接跑去读 `value` 了？

您可以试着让绘制函数一直画 `计数  1`。加一的时候碰巧画对了，清零以后 `value` 也确实是 0，屏幕上却还是 1。按这两句判断，测试发现不了。要是您关心清零后读者看见的数，还得在第二次回车后再取一帧。反过来，光查画面上的字也得当心，`计数  10` 的开头同样有 `计数  1`。C++23 的 `contains` 找的是子串，它不知道旁边那个 0 也是读数的一部分。<RefLink :id="2" preview="C++23 的 basic_string::contains 检查子串是否存在，不要求匹配整行。" />

## 进度条要走四秒，咱们也得等四秒吗？

```cpp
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
```

您在配置器里按第一次回车，`pending` 里就有了准备给您确认的配置。笔者把它留在 `snapshot` 里。注意这回存下来的是配置文字，跟刚才拿 `plain()` 取出来的整幅画面没关系。第二次回车才开始[应用这份配置](../07-board/42-snapshot.md)。

趁进度还没走完，咱们把焦点挪到工程名，按 `Ctrl+A` 全选，敲个 `A`。如果程序图省事，到进度走完才去读表单，保存下来的名字可就跟您刚才确认的不一样了。等进度走完，咱们还要接着打字，所以焦点也得留在工程名上。您瞅瞅笔者偏偏挑了个什么字母来打？`q`。只要它越过了编辑框，传到了表单的退出判断那儿，您这工程可就起不成 `Aq` 这个名字了。

那四秒到哪儿去了？`TinyBoard` 忙起来时请事件循环每隔 200 毫秒送一次 `tick`，每收到一次，进度加 5。咱们想查的是收到二十次以后保存了什么，所以直接送二十次。要是您怀疑主循环压根没按时发事件，这种写法一回也查不出来。同样，直接给 `focus` 赋值省下了好几次 Tab，也就没试过用 Tab 能不能走到那里。

仪表盘这边笔者倒想反过来试。明明已经按了暂停，还硬给它送一次 `tick`。再按右方向键把时间窗从 12 秒切到 24 秒，咱们把画面缩到三十列，看看这个新读数还能不能找到。

```cpp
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

`interval()` 返回零，表示往后不用再给我定时送消息了。至于这次送到跟前的消息会不会让采样编号偷偷往前走一步，咱们得另看 `probes[0].sample`。您看，写测试还有个方便的地方，平时很难凑巧赶上的时机，在这里把两行代码挨着放就行了。

## 让 CTest 连同以前的程序一起跑

到这儿，您的 `~/my-tui` 里应该还留着[检查通道快捷键的 keyboard_test.cpp](../05-scope/28-keyboard.md)、上回的 `keys_test.cpp` 和打开伪终端的 `tty_test.cpp`。加上刚才写的文件，咱们把这几个原本要单独敲命令运行的程序都交给 CTest。

请用下面这份内容**替换**跟着文章写到这里的 `CMakeLists.txt`。如果您还加了自己的目标，就保留自己的那几行，别把同名目标再登记一遍。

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

`foreach` 里这几个程序都自己构造要测的对象。只有 `tty_test` 还得启动另一个程序，所以咱们用 `$<TARGET_FILE:tui>` 把 `tui` 的实际路径交给它。

```bash
cmake -S . -B build
cmake --build build --parallel 2
./build/replay_test
ctest --test-dir build --output-on-failure
```

单独运行 `replay_test` 时，走到末尾会打印：

![回放程序跑完了全部四组操作，终端打印 scope, counter, board, monitor ok](../images/terminal/replay.png)

下面是这份跟写工程的 CTest 输出节选，您那边的耗时会有些差别。

```text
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

::: warning 为什么我这边数出来的测试不一样？
仓库里的 [CMakeLists.txt](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch09-integration/CMakeLists.txt) 还登记了预览、频率历史和任务查看器。上面的六项对应您自己的工程。`terminal.restore` 仍然要能打开伪终端，单独运行 `ui.replay` 不需要这个条件。
:::

## 把最后一下上方向键拿掉

回到 [replay_test.cpp](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch09-integration/replay_test.cpp) 最前面的循环，只保留 `{"\x1b[B", " "}`。您可以先在网页里重置，再按这两个键，看一眼高亮停在哪儿。接着只构建刚才改的程序：

```bash
cmake --build build --target replay_test
./build/replay_test
echo $?
```

笔者这里照样打印了 `scope, counter, board, monitor ok`，退出码还是 0。可您在网页里看得清清楚楚，焦点明明还在 MOSI 上呀。请在第一段的 `return 1` 那个判断后面补上一行，再用同样的命令试试：

```cpp
    if (scope.focus != 0) return 8;
```

这回没等计数器出场，程序就以 8 退出了。把 `"\x1b[A"` 补回循环，焦点才回到 SCK。要是您还想知道读者到底看不看得见这个焦点，请翻一下 `keyboard_test.cpp`。那里除了看 `focus`，还特意看了画布上 `(0, 1)` 那一格有没有 `>`。两份测试里的按键各写各的，您改短一份，另一份可不会跟着少按一下。

要是您只用 CTest 看结果，怎么知道刚才错的是焦点还是计数呢？笔者把计数器那句检查改成找 `计数  2`，重新编译再跑，六项里只有 `ui.replay` 报了 `***Failed`。单独运行 `./build/replay_test`，紧接着敲 `echo $?`，才见到对应的退出码 2。您要是也试了一遍，请记得改回 `计数  1`，重新构建，让这段回放能继续往下跑。

前面那段配置器的回放笔者还舍不得丢。既然每次应用完配置，咱们都知道刚才保存的是什么，干脆[把最近几回用过的采样频率画到进度条下面](./54-reuse.md)。您还记得仪表盘右边那几排小方块吗？

<ReferenceCard title="参考资料">
  <ReferenceItem :id="1" author="The Qt Company" title="Qt 6 · Simulating GUI Events" url="https://doc.qt.io/qt-6/qttestlib-tutorial3-example.html" />
  <ReferenceItem :id="2" author="cppreference" title="std::basic_string::contains (C++23)" url="https://en.cppreference.com/w/cpp/string/basic_string/contains.html" />
</ReferenceCard>
