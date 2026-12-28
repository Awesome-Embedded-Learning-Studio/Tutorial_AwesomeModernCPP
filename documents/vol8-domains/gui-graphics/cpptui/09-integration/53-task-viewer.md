---
title: "用自己的框架做一个构建任务查看器"
chapter: 9
order: 53
description: "CppTUI 第 53 课的毕业题：在 ~/my-tui 里独立实现 struct Viewer，做出能键盘切换任务、缩窗不乱的构建任务查看器，并用 tasks_test.cpp 的退出码逐条验收"
tags: [host, cpp-modern, intermediate, 实战]
difficulty: intermediate
platform: host
cpp_standard: [23]
prerequisites: ["让配置器借用仪表盘的画法"]
related: ["让配置器借用仪表盘的画法"]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 用自己的框架做一个构建任务查看器

[让配置器借用仪表盘的画法](52-reuse.md)那一课，咱们让配置器借了 `plot/bars.hpp` 的画法，把含义留在了应用层，绘图代码也就让两边共用了。整门课到这儿就剩最后一道题了，仓库里没有现成的答案，得您在 `~/my-tui` 这个工程里亲手把它做出来，也就是做一个您自己的构建任务查看器，数据全用模拟的，让编译、链接、测试这三项都带上各自的百分比，您按方向键就能切换，缩了窗口以后画面也不许乱。

## 题目给的限制

框架和布局由您自己定，前面 TinyScope、TinyCounter、TinyBoard、TinyMonitor 各自的主程序界面不许拿来改改就算，而这正是要练的地方。不过有一件事您不必自己做，事件循环您就别去重写了，库里现成的 `tui::run` 正等着您用。在您动键盘之前，笔者建议您拿张纸画个黑白草稿，把选中项前面的 `>` 和右边的百分比列都标好位置，画过了再写代码，返工就少得多了。

接口上题目替您定了四条，`struct Viewer` 得有它的默认构造，`update` 收的是事件加尺寸，返回的是布尔，`frame` 得按给的尺寸画出一帧画面，`interval` 返回的是一拍多长，拿空的 `{}` 交差也行。`update` 的返回值还有个约定，不过它只管键鼠输入和时钟这类事件，您交了假，主循环也就会跟着退出了，缩窗的尺寸事件主循环就不去查它的返回值了。所以按了 `Q` 这类退出键要交假，平时的按键就交真。这套约定跟前面几课的界面组件是同一套，您写起来应该不会陌生。

缩窗的要求也得单独说说。题目把验收里的缩窗尺寸定成了 30 列 8 行，这个尺寸下的画面到底能装得下多少东西，其实得由您的实现说了算，所以您得自己决定要保什么，比如留下的是任务名和百分比，多余的装饰全丢掉。定夺的依据其实只有一个，用户在这么小的窗口里还能不能选中并看清当前的任务。

## 验收的尺子

题目配套了两份文件给您用，都在本课的源码目录里，您把它们放进 `~/my-tui` 就行。`tasks.hpp` 的完整内容如下：

```cpp
#pragma once
#include "app/run.hpp"
#include <array>

struct Task {
    std::string_view label;
    int percent;
};

inline constexpr std::array<Task, 3> tasks{{{"编译", 100}, {"链接", 60}, {"测试", 0}}};

template <class Viewer>
int check_viewer(Viewer& view) {
    tui::Size normal{68, 24};
    if (!view.frame(normal).plain().contains("> 编译")) return 1;
    if (!view.update({tui::Event::key, "\x1b[B"}, normal)) return 2;
    if (!view.frame(normal).plain().contains("> 链接")) return 3;
    tui::Size small{30, 8};
    view.update({tui::Event::resize}, small);
    auto text = view.frame(small).plain();
    if (!text.contains("> 链接") || !text.contains("60%")) return 4;
    if (view.update({tui::Event::key, "Q"}, small)) return 5;
    return 0;
}
```

`check_viewer` 其实是个模板，它会拿您的 `Viewer` 一关一关地过五关，每关失败就返回不同的数，这个数最后从 `main` 的返回值变成退出码，您拿它对着排查就行。`tasks_test.cpp` 的完整内容如下：

```cpp
#include "tasks.hpp"

#if __has_include("viewer.hpp")
#    include "viewer.hpp"
int main() {
    Viewer view;
    return check_viewer(view);
}
#else
int main() {
    for (auto task : tasks) std::cout << task.label << ' ' << task.percent << "%\n";
    std::cout << "仅展示模拟数据，请实现 viewer.hpp 再验收。\n";
    return 77;
}
#endif
```

咱们把验收程序和界面分成两个目标，方便单独检查退出码。请在自己工程的 `CMakeLists.txt` 末尾加上这两行：

```cmake
add_executable(tasks_test tasks_test.cpp)
target_link_libraries(tasks_test PRIVATE base)
```

回到 `~/my-tui`，构建并运行测试：

```bash
cmake -S . -B build
cmake --build build --target tasks_test
./build/tasks_test
```

编好了跑起来，您见着的画面就是下面这样：

```text
编译 100%
链接 60%
测试 0%
仅展示模拟数据，请实现 viewer.hpp 再验收。
```

第一次编译时还没有您的 `viewer.hpp`，所以编译器走了 `#else` 那半边，程序打印模拟数据之后就把退出码给到了 77，您拿 `echo $?` 一验就能见着，这个数其实不算通过。

第一次新建 `viewer.hpp` 后，请您用 `cmake --build build --target tasks_test --clean-first` 重新编译，避免继续运行之前只显示模拟数据的程序。以后再改这个头文件，正常构建就可以了。请按下面的退出码检查结果：

- 0：五关全过，自动测试算是过了，`interval` 和接入主循环后的实际切换、缩窗还得您再验。
- 1：68 列 24 行的整帧里找不到 `> 编译`，初始画面没把选中项标出来。
- 2：按下方向键下时 `update` 交了假，假是退出的意思，普通按键得交真。
- 3：切过去之后画面里没有 `> 链接`，切换没生效或者 `>` 没跟着挪。
- 4：缩到 30 列 8 行后找不到 `> 链接` 或 `60%`，小窗口丢的信息太多。
- 5：按 `Q` 时 `update` 交了真，退出键没按约定交假。

毕业验收请您看 `tasks_test` 的退出码。咱们在[第 51 课的回放验收](51-replay.md)里跑过的六项 CTest 测试，只有 `ui.replay` 把四个界面的按键操作放到了一起。第 52 课的 `history_test` 只检查了历史图。这些旧测试没有检查您刚写的 `Viewer`。如果您直接构建第九站，CTest 还会运行 `graduation.viewer`，缺少 `viewer.hpp` 时会显示 `Skipped`。等 `tasks_test` 返回了 0，也只说明自动测试过了，而五关并没有查 `interval`，您还得在 `main.cpp` 里构造自己的 `Viewer`，把它交给库里的 `tui::run`。实测的做法就是等咱们把它接入了事件循环，跑起来以后您用键盘切到链接任务，咱们又把窗口缩到 30 列 8 行，您还能看清 `> 链接` 和 `60%` 吗？两边都实测过了，咱们才能说这道题整题合格。

## 一个能试错又改回的小实验

您要是想验证第 4 项检查，可以故意把小窗口的信息藏一藏试试。做法是在自己的 `frame` 里加个条件，只有宽度够 40 列的时候才画百分比，这样 30 列 8 行的画面里就找不到 `60%` 了，而按 `tasks.hpp` 里的判断，重新编好了程序再跑，退出码其实就会从 0 变成 4，`echo $?` 一眼就见着了。看完了记得把这个条件删掉，再编好了再跑，退出码回到了 0，就说明改回来了。

## 哪些验过，哪些还没

`tasks_test` 是直接调用 `Viewer` 的单元测试，跑的是编译好的程序，咱们没有让键盘经过伪终端回放，喂给它的事件都在代码里写死了。为了核对退出码的行为，笔者还照着 `tasks.hpp` 写过一版临时的 `viewer.hpp`，写好了放在 `/tmp` 里跑，五关全过了，见着的退出码是 0，故意让它不处理向下键的话，退出码就变成了 3。

## 本课源码

- [`tasks.hpp`](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch09-integration/tasks.hpp)、[`tasks_test.cpp`](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch09-integration/tasks_test.cpp)。
