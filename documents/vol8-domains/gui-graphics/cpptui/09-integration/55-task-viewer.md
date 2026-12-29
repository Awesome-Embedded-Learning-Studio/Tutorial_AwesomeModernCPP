---
title: "55 · 用自己的框架做一个构建任务查看器"
chapter: 9
order: 55
description: "给编译、链接和测试各画一行进度，选中链接再缩小窗口。咱们让任务查看器单独运行，也给它留一份能回放操作的测试。"
tags: [host, cpp-modern, intermediate, 实战]
difficulty: intermediate
platform: host
cpp_standard: [23]
prerequisites: ["54 · 让配置器借用仪表盘的画法"]
related: ["56 · 咱们写的框架，离日常使用还有多远？"]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 55 · 用自己的框架做一个构建任务查看器

咱们这一阵子，敲得最多的命令里恐怕得有一句 `cmake --build build`。要是哪天工程大了，您把编译窗口缩到编辑器旁边，只留这么宽，您还想看见什么？

笔者在纸上画了这么几行。百分比是随手填的模拟数据，咱们暂时不去猜编译器还要忙多久。

```text
  编译    100%
> 链接     60%
  测试      0%
```

我想用上下键翻一翻这几个任务。等窗口宽一些，右边还可以画进度条，或者留给选中任务的详细信息。不过我刚刚选了「链接」，把窗口拉窄再拉回来，它还得给我停在「链接」上。

这回请您自己写一个 `Viewer`。笔者把数据和用来操作它的小程序写好了，仓库里没放一份现成的 `Viewer`。有个挺有意思的地方，咱们写了那么多文件，今天终于可以试试，离开了那几个原来的程序，这套框架到底好不好用。

## 先让工程里多出一个能自己运行的小程序

咱们在 `~/my-tui` 里动手，留着[配置器的入口](./54-reuse.md)，后面给任务查看器另起个名字。请新建 `tasks.hpp`，把下面的内容放进去。前半截只有一张任务表，后半截的 `check_viewer` 则记了一次用户操作。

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

您可能有点奇怪，连 `Viewer` 长什么样都没定，怎么已经写到 `view.frame` 了？咱们在这里用的是函数模板，等您把自己的对象传进来，编译器才需要为这个类型生成相应的检查代码。<RefLink :id="1" preview="函数模板的隐式实例化发生在需要定义的场合。" /> 眼下还没有那个对象，咱们就先让程序把要显示的内容打出来。请在旁边新建 `tasks_test.cpp`。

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

`__has_include` 是 C++17 就有的预处理功能，咱们的 C++23 工程用它来查编译时能不能找到 `viewer.hpp`。没有这个头文件，编进去的就是下面那个打印数据的 `main`。您要是建了个空文件，预处理器倒是找着它了，可上半段里那句 `Viewer view` 就没人能解释了。所以这会儿让它空缺着就好。<RefLink :id="2" preview="__has_include 按头文件搜索规则检查能否找到指定文件，不检查其中有没有 Viewer。" />

把这两行加到 `CMakeLists.txt` 末尾：

```cmake
add_executable(tasks_test tasks_test.cpp)
target_link_libraries(tasks_test PRIVATE base)
```

```bash
cmake -S . -B build
cmake --build build --target tasks_test
./build/tasks_test
```

![还没有 viewer.hpp 时，程序列出编译 100%、链接 60%、测试 0%，随后 echo 显示退出码 77](../images/terminal/tasks.png)

紧接着用 `echo $?` 看看，退出码是 77。这个数是咱们在后半段 `main` 里自己挑的。仓库的参考工程还用 `SKIP_RETURN_CODE` 把它登记给了 CTest，所以您直接跑参考工程，会看到 `graduation.viewer` 这一项跳过了。它没跑您写的界面，自然也没法告诉您界面能不能用。<RefLink :id="3" preview="CTest 可以给一项测试指定代表跳过的返回码。" />

## 按了下方向键，到底是哪份数据变了？

您看开头的草图，`>` 在第二行。要是再往下按一下，哪一项工作的进度得跟着改？

哪一项也不用。编译器甚至用不着知道您正在看它。笔者会把 `tasks` 留给所有要看构建进度的地方，当前选中的行号则放在 `Viewer` 身上。假如以后并排开两个窗口，一个看编译，一个看链接，咱们读的是同一份进度，两个窗口的选择却不妨各管各的。GUI 里面说的**视图状态**，就有这么一部分是留给这个窗口自己用的。

现在可以写 `viewer.hpp` 了。请在开头包含 `tasks.hpp`，定义一个可以直接写 `Viewer view` 的 `struct Viewer`。您不用继承原来的四个程序，也不用自己接手终端。咱们翻回[事件循环](../04-events/22-loop.md)，从它调用您的地方往回写。

`view.frame(size)` 要交回一张 `tui::Canvas`。先让它在 68 列、24 行里画出三行任务，初始选中「编译」。咱们用 `> 编译` 这个写法，大于号后面留一个空格。百分比可以用 `std::format("{}%", task.percent)` 拼出来。笔者建议您拿 100% 给读数留出四列，再把 60% 和 0% 靠右摆，免得任务的进度从 9 走到 10 时，百分号也跟着往右挤。

`view.update(event, size)` 收到 `"\x1b[B"` 往下选，收到 `"\x1b[A"` 往上选。到末行再按一下，您喜欢停在那儿，还是绕回去？两种都能写。倒是[前面那个 select](./52-portable.md) 不能直接搬过来，里面写的 4 是通道数，咱们今天的任务表可只有三行。普通按键处理完返回 `true`，按 `Q` 才返回 `false`，告诉事件循环可以退出了。窗口尺寸变化时，主循环会把新尺寸送进来，随后重画，它不看这一次 `update` 的返回值。

还有个 `check_viewer` 完全没问过的函数，`view.interval()`。现在三项进度都不会自己动，您让它返回 `std::chrono::milliseconds{0}` 就好，等有了新输入再画。您要是忘了写它，单独编译测试时可能一点事也没有，等到用 `tui::run` 启动交互界面时，主循环就得找您要了。

写到能画宽窗口，笔者就会把画布换成 30 列、8 行再试一次。您不妨把进度条都拿掉，留着任务名和百分比。请别在 `frame` 里每逢窗口变窄就把选中项换回第一行，要不然咱们辛辛苦苦选好的链接任务，拖一下窗口就丢了。

## 把您写的界面接进来

第一次加上 `viewer.hpp` 后，咱们得让刚才的 `tasks_test.cpp` 重新编译一次。之前它压根没包含这个文件，增量构建有可能还在用那个只会打印三行字的程序。这里请在自己的跟写工程里运行：

```bash
cmake --build build --target tasks_test --clean-first
./build/tasks_test
echo $?
```

`--clean-first` 会先清理构建产物，稍后咱们再把其他目标也编回来。以后再改已经包含进来的头文件，正常构建即可。`check_viewer` 不打印说明，您拿退出码来找它停下的位置：

| 退出码 | 程序停在哪儿了 |
| --- | --- |
| 1 | 初始画面里没找到 `> 编译`，看看选中标记和中间的空格。 |
| 2 | 刚按下 `↓`，`update` 就要求退出了。 |
| 3 | 按过 `↓`，画面里却没有 `> 链接`。 |
| 4 | 缩到 30 列、8 行以后，`> 链接` 和 `60%` 至少有一个没找到。 |
| 5 | 按 `Q` 以后，程序还想接着运行。 |
| 0 | 这段操作走完了，接下来可以进终端试试。 |

为了核对这几处判断，笔者在 `/tmp` 里给测试配过一份临时的 `viewer.hpp`，正常切换时返回 0，故意不处理向下键时返回了 3。您也可以在画百分比的地方试一次，只在宽度不小于 40 列时才画读数。重新编译运行，按上面的判断应该会得到 4。试过了请把窄窗口的读数补回去。

::: warning `60%` 画错行，检查也可能通过
`check_viewer` 在整幅画面里分别找了 `> 链接` 和 `60%`。如果您把百分比画到「测试」旁边，这两串字也可能都在。您可以把 `text` 按换行符分成一行行，在带着 `> 链接` 的那一行找 `60%`。如果窄屏设计把读数单独放在底栏，那就改查底栏，切一次任务再看读数有没有跟着变。
:::

咱们再新建 `viewer_main.cpp`，让任务查看器和配置器能在同一份工程里各自运行。

```cpp
#include "viewer.hpp"

int main(int argc, char** argv) {
    Viewer view;
    return tui::run(view, argc, argv);
}
```

`CMakeLists.txt` 末尾再添上：

```cmake
add_executable(viewer viewer_main.cpp)
target_link_libraries(viewer PRIVATE base)
```

```bash
cmake -S . -B build
cmake --build build --parallel 2
./build/viewer --plain 30 8
./build/viewer
```

第一条运行命令只画刚启动的那一帧，您看见的应该还是「编译」。等第二条命令打开界面，按 `↓` 选到「链接」，把窗口拉窄到 30 列、8 行。还看得清它的进度吗？再按 `↑`，看看 100% 回来了没有，按 `Q` 退出。

现在您还可以拿早先写的测试来查这个新程序了。到目前为止，您往那份测试里加过一行和构建任务有关的代码吗？

```bash
./build/tty_test ./build/viewer
```

配套的 [tasks.hpp](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch09-integration/tasks.hpp) 和 [tasks_test.cpp](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch09-integration/tasks_test.cpp) 管的是这个程序怎么选任务。刚才那份 [tty_test](./51-restore.md) 连它画了几行都不关心，只管它退出时有没有把终端还给您。原来六项 CTest 里的 `terminal.restore` 传的还是 `tui`，所以这回得自己把 `viewer` 的路径交给它。

笔者还想给这个程序添个开关，叫「隐藏已完成的任务」。您再看一眼开头那张草图，选中了链接以后，编译那一行消失了。咱们刚才存在 `Viewer` 里的行号，现在指着谁呢？[拿这张表去问问别的界面框架](./56-beyond-terminal.md)。

<ReferenceCard title="参考资料">
  <ReferenceItem :id="1" author="cppreference" title="Function template · Implicit instantiation" url="https://en.cppreference.com/w/cpp/language/function_template.html#Implicit_instantiation" />
  <ReferenceItem :id="2" author="cppreference" title="Source file inclusion · __has_include (C++17)" url="https://en.cppreference.com/w/cpp/preprocessor/include.html" />
  <ReferenceItem :id="3" author="Kitware" title="CTest · SKIP_RETURN_CODE" url="https://cmake.org/cmake/help/latest/prop_test/SKIP_RETURN_CODE.html" />
</ReferenceCard>
