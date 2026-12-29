---
title: "56 · 咱们写的框架，离日常使用还有多远？"
chapter: 9
order: 56
description: "给任务查看器加一个隐藏已完成任务的开关，从错行的选择、按住的取消按钮和跳动的百分比，看看 Qt、Dear ImGui 与 LVGL 分别解决了什么。"
tags: [host, cpp-modern, intermediate, 实战]
difficulty: intermediate
platform: host
cpp_standard: [23]
prerequisites: ["55 · 用自己的框架做一个构建任务查看器"]
related: ["31 · 在加一上按下，在清零上松手", "15 · 画面没变，还要再发一遍吗？"]
---

# 56 · 咱们写的框架，离日常使用还有多远？

要是您问笔者，明天能不能拿[刚写的查看器](./55-task-viewer.md)在自己的 Linux 终端里看构建进度，我愿意试。把模拟数据换成构建程序报过来的进度，让我翻翻哪一项还没做完，这个小窗口就挺合用。

不过，您要是在每一行后面添一个「取消」按钮，真让它去停掉正在跑的任务，笔者就得请您等一下了。

咱们拿上篇那张草图多画两笔。假设现在能隐藏已经完成的任务，左边是打开开关以前，右边是打开以后。行号从 0 开始数，选中项暂时还记着原来的行号 1。

```text
0   编译   100%                 0   链接    60%   [取消]
1 > 链接    60%   [取消]        1 > 测试     0%   [取消]
2   测试     0%   [取消]
```

您刚刚还打算停掉链接，怎么现在选中测试了？

别急着把行号减一。您把开关拨回去，往后再给它添个按进度排序，难道每多一种排法，咱们都要给选中项补一套加减法吗？

## 先弄明白，咱们说的是哪张表里的第 1 行

请您把上篇的 `tasks.hpp` 打开。编译、链接、测试这三个任务，打开开关以后，您打算把编译那条记录删掉吗？笔者可舍不得删，待会儿把开关拨回去，还要看它呢。

既然原表不动，咱们只写出现在看得见的任务在原表里的位置就行了。开关关着，纸上写 `0, 1, 2`，打开以后，划掉开头的 0，剩下 `1, 2`。您指着右边草图里的第 0 行，顺手去这张小表里找第 0 个数，读到了 1。这才是咱们去原表里找「链接」该用的下标。

那么按 `↓` 怎么办？您在看得见的两行之间挪动，选中第 1 行，再回原表找下标 2。反过来，如果您记得上次选的是原表里的 1，重新排好以后，就去 `1, 2` 里找 1 现在排在哪儿。您看，两头都得找，方向正好反过来。

Qt 6 里面有个名字挺长的类，叫 `QSortFilterProxyModel`。咱们把保存原始数据的对象叫作**源模型**，把负责排序、筛选，给视图提供另一种排列的对象叫作**代理模型**。在 Qt 里，从显示出来的一行回去找源模型中的数据用 `mapToSource`，从源模型找它现在显示在哪儿用 `mapFromSource`。刚才您写在纸上的那几个数字，已经够咱们解释为什么需要这两个方向了。<RefLink :id="1" preview="Qt 的排序筛选代理在源模型与视图之间映射索引，无需为了显示顺序重排原始数据。" />

不过上面的办法还有个前提，原表自己别乱跑。假如构建程序这会儿又加了一项「生成头文件」，恰好排在编译前面，您攥着原表的下标 1 也找不回链接了。

Qt 有一种可以留到以后再用的索引，叫 `QPersistentModelIndex`。比如源模型要挪动一批行，按 `QAbstractItemModel` 的要求用 `beginMoveRows` 和 `endMoveRows` 把这次移动报告给框架，框架就有机会跟着更新持久索引。您要是只在自己存数据的地方悄悄换了两行，Qt 可猜不出您做了什么。使用前仍然要查 `isValid()`，对应的记录可能已经删掉了。<RefLink :id="2" preview="QPersistentModelIndex 可以保存起来以后再访问，Qt 建议使用前检查索引是否有效。" /><RefLink :id="3" preview="QAbstractItemModel::beginMoveRows 说明了移动行时如何维护持久索引。" />

咱们给三项固定任务写个开关，一张下标表就够了。等到要接实际的构建记录，笔者会问构建程序要一个从任务创建到结束都不变的编号。两次构建里都能有个叫「链接」的任务，要是编号每次从头数，还得带上是哪一回构建。您要隔天再打开昨天的记录，Qt 的模型索引也不能替您回答这个问题。

## 我按下去的时候，它还在这儿呢

现在把键盘放一边。您在左图「链接」那行的「取消」上按住鼠标，手别动。假如程序这会儿自动收起了已完成的任务，画面变成右边那样，您松开了手。

咱们在[写按钮捕获](../06-widgets/31-capture.md)的时候不是已经解决过这个问题了吗？`Press` 里留了 `owner_`，后续的移动和松手都交给原来那枚按钮。可您想想，假如笔者图省事，只给屏幕上的每个位置造一枚按钮，换行时顺带把回调改了，您按住的那枚按钮还在原地，里面干的活儿却已经换成了取消测试。`contains` 查了半天，鼠标的确还在框里呀。

所以这里多了个问题，**这枚按钮替谁办事**？

您在[立即模式和保留模式的讨论](../06-widgets/29-widget-state.md)里见过按帧描述界面的写法。拿 Dear ImGui 举例，假如咱们在同一个窗口的同一作用域里挨着写两回 `ImGui::Button("取消")`，光看这两个标签，库没法区分您按住的是哪一枚。Dear ImGui 用控件所在的路径和标签算出标识，靠它来跟踪正在操作的控件。您可以在画每一行时用 `PushID` 添上一层标识，画完这一行再用 `PopID` 退出来。<RefLink :id="4" preview="Dear ImGui 的 FAQ 用同名按钮和循环解释 ID 栈，也讨论了用下标和用对象标识保存状态的差异。" />

这里最有意思的地方是，您给 `PushID` 传行号，同一帧里两枚「取消」已经能分开了。可一旦任务换了位置，下一帧第 1 行的标识仍归第 1 行用。笔者会把刚才从构建程序要来的稳定编号放进去，让标识跟着任务走。至于这个任务能不能取消，还得回到构建程序，问它现在是不是已经做完了。

回到自己的 CppTUI，笔者会选个保守的办法。按下时记住任务编号，筛选或者重排让按钮换了地方，这次按压就作废。松手时再核对任务是否还在、是否允许取消。多点一次鼠标不怎么费事，把别人的构建停了，事情可就大了。

::: warning 先取消捕获，再移除按钮
咱们的 [Press::cancel](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch09-integration/ui/press.hpp) 还要通过 `owner_` 把原来按钮的 `pressed` 改回去。要是您打算销毁旧按钮、重建整行，得趁它还活着时调用 `cancel()`。按钮已经销毁了才想起来取消，这个指针就不能再用来访问原对象的成员了。<RefLink :id="5" preview="C++23 中，对象的生存期结束后，不能再通过原来的指针访问该对象的非静态数据成员。" />
:::

您可以给[回放程序](./53-replay.md)添个比最后一帧更有用的观察量：让「取消」只往一张空表里记任务编号，暂时别去停进程。按住链接，隐藏编译，在原地松手，表里应该一条记录也没有。再到新位置踏踏实实点一次，表里应当只有链接的编号。哪怕两次操作之后屏幕上的百分比一动没动，您也知道命令发给谁了。

## 60% 变成 61%，咱们重画了多少？

您大概会说，一个 0 换成了 1，当然只画了一格。笔者这里得追问一句，您说的「画」，指的是 `Viewer::frame` 往画布上写，还是 `Renderer::draw` 最后交给终端的那串字节？

咱们让任务表暂时只剩一个读数，免得进度条也跟着动。您在 `~/my-tui` 里新建一份 `percent.cpp`，用的还是咱们自己那份 `base/paint.hpp`。

```cpp
#include "base/paint.hpp"
#include <iostream>

int main() {
    tui::Renderer renderer;
    tui::Canvas frame(30, 8);
    frame.put(2, 1, "60%");
    renderer.draw(frame);
    frame.put(2, 1, "61%");
    auto changed = renderer.draw(frame);
    auto same = renderer.draw(frame);
    std::cout << changed.size() << ' ' << same.size() << '\n';
    return changed == "\x1b[2;4H\x1b[0m1\x1b[0m" && same.empty() ? 0 : 1;
}
```

这回只编译这一个文件，咱们不改查看器的构建配置。在 `~/my-tui` 下运行：

```bash
c++ -std=c++23 percent.cpp -o build/percent
./build/percent
echo $?
```

笔者这里用 GCC 16.2.1、C++23 跑出来，第一行是 `15 0`，后面 `echo $?` 印出来的也是 0。

![百分比从 60 改成 61 生成 15 字节，重复画面生成 0 字节，独立检查的退出码也是 0](../images/terminal/percent.png)

第一次调用 `draw` 是让渲染器记住原来的画面，笔者连它返回的字符串都没往外写。接下来两个数依次是改动一位数字和原样再画一次所得到的字符串长度。您可以顺着 `return` 那一行数一数，定位到第 2 行第 4 列用了 6 字节，设置样式和末尾复位各用 4 字节，中间还有一个 `1`，加起来正好 15。末尾的 `echo $?` 单独查的是这两串内容跟咱们预期的是否一致。

可您打开 [Renderer::draw](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch09-integration/base/paint.hpp) 就知道了，哪怕第二个数是 0，那两层循环也照样走了 30 × 8 个位置。放回真正的[事件循环](../04-events/22-loop.md)，轮到重画时，前面还得请 `view.frame(size)` 交出一整张画布。咱们做的[差量渲染](../03-canvas/15-delta.md)省下的是送出去的字节。没变的部分要不要从头再画到画布上，是另一个可以单独改的地方。

这回咱们换个设备。假如您要把构建进度放到桌上的小液晶屏上，给它接一块单片机，用 LVGL 9.2.2 来画，内存里放不下两张全屏图怎么办？

LVGL 的 `LV_DISPLAY_RENDER_MODE_PARTIAL` 允许绘图缓冲区小于整屏。某块区域的内容过期了，需要重画，框架就可以把要刷新的区域分成放得下的小块。您给显示设备写的 `flush_cb` 会收到这块区域的坐标和像素数据。要是通过 DMA 让硬件把数据搬到屏幕上，用默认的完成通知方式，得等驱动不再使用这块缓冲区，才调用 `lv_display_flush_ready` 告诉 LVGL 可以复用了。刚启动传输就通知它，下一块图可就有机会改掉还没送完的像素。<RefLink :id="6" preview="LVGL 9.2.2 的显示接口说明了局部渲染、分块刷新和绘图缓冲区何时可以复用。" />

您看，同样是一个 `0` 换成 `1`，LVGL 可能重画整块标签区域，咱们也可能为了找出一个格子，把整张画布看一遍。笔者不会因为看到了那 15 字节，就给终端版也添一整套局部重画。真有一天这张表滚起来不跟手，我会分开看看生成画布、比较格子、写到终端各花了多久。要是时间全花在等终端收数据，改半天布局代码，恐怕也帮不上什么忙。

## 我会先改哪儿

回到开头，笔者愿意拿这套框架写个自己用的只读查看器。要把它接到每天都在跑的构建上，我会先给任务补上身份，再让构建进度有地方送进来。您翻一下 `app/loop.hpp`，现在 `poll` 等的只有标准输入。哪怕构建程序在旁边忙得热火朝天，咱们也没有一条事件专门告诉 `Viewer`，链接从 60% 走到 61% 了。

如果构建程序能通过一根管道给出进度，笔者会让循环同时等键盘和那根管道。读到一条完整的进度消息，按任务编号更新数据，请查看器重画。至于 `frame`，还是让它老老实实读手头这张表。把等下一条进度的活儿放在 `frame` 里，万一链接器半天没动静，您连按 `Q` 都得陪它等。

您要给桌面工具做能排序筛选的多张表，我会从 Qt 的模型和视图开始。如果程序本来就有一套逐帧运行的绘制循环，想在旁边挂个能操作的调试窗口，我会试 Dear ImGui。换到要自己管液晶屏刷新和缓冲区的板子上，我会先看 LVGL 的显示驱动能不能用起来。至于远程连到一台 Linux 电脑上敲构建命令的时候，笔者更愿意在原来的终端窗口里翻这几行进度。

还记得咱们在[空文件夹里打印的第一行字](../01-terminal/02-first-line.md)吗？`通道  3/4`。现在把它换成 `任务  1/3`，您倒是得来问问笔者了，这个 1 究竟是说完成了一项，还是我正选着第一项？

得，给它多留两格吧。写 `已完成  1/3`，选的是谁，还是让那个 `>` 去告诉您。

<ReferenceCard title="参考资料">
  <ReferenceItem :id="1" author="The Qt Company" title="Qt 6 · QSortFilterProxyModel" url="https://doc.qt.io/qt-6/qsortfilterproxymodel.html" />
  <ReferenceItem :id="2" author="The Qt Company" title="Qt 6 · QPersistentModelIndex" url="https://doc.qt.io/qt-6/qpersistentmodelindex.html" />
  <ReferenceItem :id="3" author="The Qt Company" title="Qt 6 · QAbstractItemModel::beginMoveRows" url="https://doc.qt.io/qt-6/qabstractitemmodel.html#beginMoveRows" />
  <ReferenceItem :id="4" author="Omar Cornut 与 Dear ImGui 贡献者" title="Dear ImGui v1.91.9b · FAQ, About the ID Stack system" url="https://github.com/ocornut/imgui/blob/v1.91.9b/docs/FAQ.md#q-about-the-id-stack-system" />
  <ReferenceItem :id="5" author="cppreference" title="Lifetime · Access outside of lifetime" url="https://en.cppreference.com/w/cpp/language/lifetime.html#Access_outside_of_lifetime" />
  <ReferenceItem :id="6" author="LVGL" title="LVGL v9.2.2 · Display interface" url="https://github.com/lvgl/lvgl/blob/v9.2.2/docs/porting/display.rst" />
</ReferenceCard>
