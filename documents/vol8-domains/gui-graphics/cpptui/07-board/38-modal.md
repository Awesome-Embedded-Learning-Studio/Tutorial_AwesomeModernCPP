---
title: "确认框外的按钮，为什么点不动？"
chapter: 7
order: 38
description: "两个浮窗画法一样，脾气差得远：确认框开着时底下点不动，记录窗底下照常接点击，模态差在事件分给谁。"
tags: [host, cpp-modern, intermediate, 实战]
difficulty: intermediate
platform: host
cpp_standard: [23]
prerequisites: ["列表滚远了，选中的那一行还在吗？"]
related: ["移动和缩放窗口时，谁处理 Esc？"]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 确认框外的按钮，为什么点不动？

这一课咱们接着上一课的表单走（见[列表滚远了，选中的那一行还在吗？](37-scrolling.md)），上一课咱们把滚动和选中分了家，这一课咱们给表单接上两个动作入口，预览把当前的配置送进确认框，记录开的则是一个小窗，咱们拿它翻翻历史。两个浮窗咱们画得是一样的，脾气却差得远了，所以这一课咱们就把差在哪里讲明白。

## 按钮放在哪，怎么接

您打开程序就会看到屏幕左边是设置表单，您用鼠标点按钮点得上，而 Tab 把焦点挪到按钮上之后再按 Enter 也走得通。按钮本身倒是不做事的，咱们按下时改的是 `layer`，预览入口还有一句准备要做：咱们用 `settings()` 把芯片、频率这些选项拼成一行字，把它存进了 `pending`，等着咱们画进确认框。

## 事件分给谁，模态就差在这

您不管开着的是哪扇窗，按 Esc 的时候它的活只有一件，就是把浮窗收起来了，而事件到它这里就为止了，函数也直接给您返回 `true`。

咱们开着确认框的时候，update 函数会在 `layer == confirm` 这里把 Enter 以外的事件一律吞掉，连鼠标事件也一并给吞掉了，所以底下的表单什么都收不到。咱们说的模态，讲的就是这套分事件的办法，`accepted` 此刻只是咱们留的一个标记，咱们既没有画进度条，也没有把任何的东西写进文件里，而真正把配置记录下来、正式应用是后面课的事。

记录窗的脾气又是另一副，它开着的时候咱们要分辨的只有两种点击，点在窗内的，咱们就把它吞掉，免得它穿透到下面的底层，而窗外按一下的，咱们就顺手把窗关上，其余的事件呢，咱们就让它们照常落到底层，所以底层照旧点得动。其实模态不模态，分的就是这些事件给了谁，而画法决定不了。

## 画在列表上头

画的时候咱们把浮窗那块矩形用空格擦一遍，咱们接着再写标题、内容和提示行，右下角咱们画一个 `+` 当角标，它是给下一课拖角缩放提前留的记号，咱们这一课只是画上了它，还不接任何的行为。擦矩形这一步咱们不能省，因为不擦的话，整个浮窗就成了几行字叠在旧画面上的样子，底下的内容还会从缝里露出来。

## 动手做个实验

咱们做个对照实验给您看：您把 `update` 里 `layer == confirm` 的处理整段注释掉之后再编译，这时确认框还是开着的，底下却点得动了，您拨芯片、点按钮都有反应，确认框只是叠在画面上的一层画。等您把处理放回去重新编译之后，窗开着的时候底下就纹丝不动了。咱们这么一删一装，其实比把代码读上十遍都有数。

## 编译与运行

咱们这回在工程里不添新目标。您照下面的第一段代码新建 `dialogs.hpp`，再用第二段替换上一课的 `main.cpp`。

```cpp
// dialogs.hpp
#pragma once
#include "list_form.hpp"

struct Dialogs : ListForm {
    enum Layer { none, confirm, history } layer = none;
    tui::Rect window{18, 5, 36, 8};
    bool accepted = false;
    std::string pending, saved = "暂无记录";

    std::string settings() const {
        return std::format("{} {} {}Hz {}{}", name, chips[chip], rate.value + 1,
                           uart ? "UART " : "", spi ? "SPI" : "");
    }
    bool update(const tui::Event& e, tui::Size s) {
        using namespace tui;
        accepted = false;
        if (e.kind == Event::resize) {
            layer = none;
            return ListForm::update(e, s);
        }
        if (!fits(s)) return ListForm::update(e, s);
        auto m = e.mouse;
        bool press = e.kind == Event::pointer && m.action == Pointer::down;
        if (layer != none && e.text == "\x1b") {
            layer = none;
            return true;
        }
        if (layer == confirm) {
            if (e.text == "\r") {
                accepted = true;
                layer = none;
            }
            return true;
        }
        if (layer == history && e.kind == Event::pointer) {
            if (window.contains(m.x, m.y)) return true;
            if (press) layer = none;
        }
        if (press && Rect{2, 17, 6, 1}.contains(m.x, m.y)) focus = preview;
        if (press && Rect{16, 17, 6, 1}.contains(m.x, m.y)) focus = records;
        bool button = press && m.y == 17 && ((m.x >= 2 && m.x < 8) || (m.x >= 16 && m.x < 22));
        if ((button || e.text == "\r") && (focus == preview || focus == records)) {
            layer = focus == preview ? confirm : history;
            if (layer == confirm) pending = settings();
            return true;
        }
        return ListForm::update(e, s);
    }
    tui::Canvas frame(tui::Size s) const {
        auto c = ListForm::frame(s);
        if (!fits(s) || layer == none) return c;
        auto [x, y, w, h] = window;
        for (int i = 0; i < h; ++i) c.put(x, y + i, std::string(w, ' '));
        c.put(x, y, layer == confirm ? "确认配置" : "查看记录", 7);
        c.put(x + 1, y + 2, layer == confirm ? pending : saved, 0, w - 2);
        c.put(x + 1, y + h - 2, layer == confirm ? "Enter 应用  Esc 取消" : "Esc 关闭", 0, w - 2);
        c.put(x + w - 1, y + h - 1, "+");
        return c;
    }
};
```

```cpp
// main.cpp
#include "dialogs.hpp"

int main(int argc, char** argv) {
    Dialogs form;
    return tui::run(form, argc, argv);
}
```

咱们在 WSL2 的 Arch Linux 上拿 GCC 16.2.1 编译：

```console
$ cmake -S . -B build
$ cmake --build build --parallel 2
$ ./build/tui --plain 68 24
                        TinyBoard  模拟配置


  工程名                             ▄█▄▄█▄
  温度记录仪                        ██▀██▀██
                                     ▀█▀▀█▀

  目标芯片
  > F103C8                          [x] USART
    F103RB                          [ ] SPI
    F407VE

  已选 F103C8                       采样频率  21 Hz
                                    -----#----------------------



  [预览]        [记录]




  Tab 切换   空格勾选   方向键调整   Q 退出

```

命令和画面隔开是为了方便您对照，画面行尾的填充空格咱们也略去了。真正点按钮、开窗、按 Enter 和 Esc 这些交互得您去掉参数敲 `./build/tui` 进交互里亲手试，咱们用的键盘鼠标是 Linux 伪终端回放的，您试完用 Ctrl+C 退出就行。WSL 和 Windows 终端的别的组合咱们没测过，实际效果得以您的终端为准，有问题的话欢迎您来说。

交互起来的样子咱们给您说一说：确认框开起来是屏幕中部一块 36 列 8 行的浮窗，标题呢写的是 `frame` 画出的 `确认配置`，底部的那一行提示写着 `Enter 应用  Esc 取消`。您按 Enter 就是接受预览，窗也就关掉了，按 Esc 的话是撤销，窗也就跟着关掉了。窗开着的时候您拨芯片、拖采样率、点外面的按钮，界面就全都没反应了，而事件根本就没传到底层，而且确认框开着的时候 Ctrl+C 仍然能帮您退出去。

您工程里从前面课就留下的 `status.line` 和 `text.width` 两条 CTest 测试也照旧全部通过，咱们跑一遍给您看：

```console
$ ctest --test-dir build --output-on-failure
100% tests passed out of 2
```

## 练习：别让确认框外的点击传到底层

练习库里给本课配了一道选做题 CP16，练的就是别让确认框外的点击传到底层，它住在[实验工程](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/README.md)的练习关里，您自己的 `~/my-tui` 里没有它。导出得从参考工程的根目录做起，您跟着 README 里的导出说明走，用 `cmake -DSTEP=16 -DOUT="$HOME/cpptui-cp16" -P checkpoints/export.cmake` 把这一关的练习版和参考答案单独导出来。

导出来的目录底下还有 `cp16-modal` 这一级，您要改的文件就在 `cp16-modal/practice/libs/ui/src/desktop.cpp`，其中的 `Desktop::layer_at` 负责的是决定一次点击会落给哪个窗口，按从前到后的顺序逐个查窗口。那边的起点版本本身就是能当场复现问题的试验环境：您打开“画布设置”的确认框，接着点窗外的“切换主题”，下层竟然收到了点击。您要做的就是在查找的时候遇到模态窗口就停止向下查找。

改完之后您进到练习版 `cp16-modal/practice` 里，您按参考工程的说明分别执行 `cmake -S . -B build` 和 `cmake --build build`，然后咱们拿 `ctest --test-dir build --output-on-failure` 来跑一遍，里面有一条叫 `ui.desktop` 的测试，起点只有它是失败的，改完了再重跑就该全过。验的时候您点一下“恢复默认主题”，接着再点窗外的“切换主题”，界面保持不变咱们才算过关。至于您按 Esc 关掉确认框之后设置窗口还能不能移动和缩放，练习版里窗口的拖动和缩放本来就是现成的，您当场就能把这一验做掉。您手写的工程才要等学完第 39 课的拖动和缩放，到那时候您再回来补这一验。做完的话您可以琢磨一句：普通浮窗和模态窗口的边框看起来相近，到底是什么条件决定能否点到背后呢？

下一课咱们给窗口加拖动和缩放，标题栏让您拖着窗口走，角上让您拽着改大小。再按一下才关窗的次序呢，咱们也留到那时再讲。咱们走到这里，模态和普通浮窗的差别您已经亲手点过一遍了。

您可以对照[本课新增的 `dialogs.hpp` 和改动的 `main.cpp`](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/tree/main/code/volumn_codes/vol8-labs/cpptui/course/38)，列表用的 `list_form.hpp` 等文件咱们沿用上一课的版本。
