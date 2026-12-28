---
title: "给 TinyBoard 排出一张配置表单"
chapter: 7
order: 35
description: "用单选列表、复选框和滑块给 TinyBoard 排一张 68×24 的配置表单"
tags: [host, cpp-modern, intermediate, 实战]
difficulty: intermediate
platform: host
cpp_standard: [23]
prerequisites: ["松手提交还是按 Esc 撤销？"]
related: ["选中一个汉字，该替换哪几个字节？"]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 给 TinyBoard 排出一张配置表单

上一课咱们给滑块定下了两条路径，一条走了松手提交，另一条走了 Esc 撤销，详见[松手提交还是按 Esc 撤销？](../06-widgets/34-slider.md)。控件本身是能用了，可它一直孤零零地占在左上角，咱们其实早想把它挪个正经位置了。这回笔者想把它搬进 TinyBoard 的配置表单里，TinyBoard 是咱们这一单元要攒出来的那块模拟开发板的配置程序，界面上的型号、外设都是拿模拟数据操作的，所以工程名、目标芯片、外设开关、采样频率，咱们都得让它们在一屏里各就各位。而控件一多，新的问题其实也就跟着来了，焦点会落在谁手上、窗口太小了怎么摆，咱们都得亲手管起来。所以咱们把焦点、表单值和布局计算这几摊事都归进一个 `Form` 结构体，`main.cpp` 只剩几行了，读起来也就轻省了。

## 表单要管哪些事

咱们在动笔之前，把需求摊开来看了一遍。芯片是要从五个型号里挑一个的，所以它是单选，您一次只能选其中的一个。像 `F103C8` 这样的五个字符串，都是 STM32 的型号编号，头四位（像 `F103`）就是它的系列名，所以 `F103` 和 `F407` 其实分属两代。USART 的全称是通用同步/异步收发器，单片机上咱们常用它跟外界收发数据，而 SPI 是一种串行总线，咱们第 5 课讲过了，两个外设是各自都能开能关的，所以它们是复选，您想勾哪个就勾哪个，至于真实板子能不能这么配，咱们不打包票，这课主要还是练表单的排法。采样频率的话，咱们继续交给上一课的滑块来管。工程名这课咱们只画出来占个位，编辑框就留给下一课了。咱们数下来，焦点是有七个位置的，就用枚举把它们都列清楚了：工程名、芯片、两个复选框、滑块、预览和记录两个按钮，咱们拿 `Tab` 让焦点顺着走，而 `Shift+Tab` 就负责让它倒着走。进场的时候焦点就落在芯片上，您一进来就能拿方向键换型号，挺顺手的。

窗口尺寸其实也归这一层管。咱们的表单铺开要 68 列乘 24 行，所以窗口窄于这个数的话，布局就挤成一团了，您还找不到原因。所以咱们定了 `fits`，尺寸不满足的话就只画一行提示，请您把窗口放大了再进来。

## 拼出 form.hpp

咱们在 `main.cpp` 旁边新建 `form.hpp`，分三段把它写完就行了。头一段写的是数据加布局，咱们放了名字、芯片列表、当前选中的下标、两个开关，还有咱们自己的滑块，外加一枚枚举和三个算位置的静态函数。

```cpp
#pragma once
#include "ui/icon.hpp"
#include "ui/painter.hpp"
#include "ui/slider.hpp"

struct Form {
    std::string name = "温度记录仪";
    std::vector<std::string> chips{"F103C8", "F103RB", "F407VE", "F407ZG", "F411CE"};
    int chip = 0;
    bool uart = true, spi = false;
    tui::Slider rate;
    enum Field { project, device, serial, bus, frequency, preview, records };
    int focus = device;
    static bool fits(tui::Size s) { return s.cols >= 68 && s.rows >= 24; }
    static tui::Rect right(tui::Size s) { return {s.cols / 2, 3, s.cols - s.cols / 2 - 2, 13}; }
    static tui::Rect track(tui::Size s) {
        auto r = right(s);
        return {r.x + 2, r.y + 10, r.w - 4, 1};
    }
    std::chrono::milliseconds interval() const { return {}; }
```

布局其实是嵌套着算的，咱们一层推一层。`right` 负责算出右半区的大矩形，咱们让芯片图标和两个复选框都住在里面。而 `track` 再从 `right` 往里推，得到的就是滑块轨道那一行。轨道是跟着窗口宽度走的，所以窗口一放大，轨道也就自动变长了。咱们这样层层推算下来，就不用手调坐标了。

数据加布局都有了，还差的就是谁来应事件，这就轮到中间的那段 `update`，咱们把代码放在下面：

```cpp
    bool update(const tui::Event& e, tui::Size s) {
        using namespace tui;
        if (e.text == "q" || e.text == "Q") return false;
        if (e.kind == Event::resize) rate.input(e, track(s));
        if (!fits(s)) return true;
        if (e.text == "\t") focus = (focus + 1) % 7;
        if (e.text == "\x1b[Z") focus = (focus + 6) % 7;
        if (e.kind == Event::pointer && e.mouse.action == Pointer::down &&
            track(s).contains(e.mouse.x, e.mouse.y))
            focus = frequency;
        if (rate.start || focus == frequency) rate.input(e, track(s));
        if (focus == device && e.text == "\x1b[B") chip = (chip + 1) % int(chips.size());
        if (focus == device && e.text == "\x1b[A")
            chip = (chip + int(chips.size()) - 1) % int(chips.size());
        if (focus == serial && e.text == " ") uart = !uart;
        if (focus == bus && e.text == " ") spi = !spi;
        return true;
    }
```

咱们逐个看：`\x1b[Z` 就是 `Shift+Tab` 的转义序列，咱们给它加六再取余，效果其实就是减一，焦点也就倒着转圈了。芯片其实只认上下方向键，而且只有焦点停在 `device` 上它才响应，所以空格按在复选框上，并不会误伤它的。鼠标按在轨道上的时候，焦点倒是会自动跳到滑块上，这一点对鼠标党其实挺友好的。

最后一段管的是画。窗口太小的时候，咱们就直接画一行提示返回。尺寸正常的时候，标题行借前面 32 课的 `Painter` 居中，左半边咱们画工程名和芯片，右半边咱们就画图标、复选框和滑块，而底下还画了一行按键提示。频率显示的是 `rate.value + 1`，咱们把值加了一再上屏，所以滑到头也不会出现 0 Hz，数字看着也就始终正常了。

```cpp
    tui::Canvas frame(tui::Size s) const {
        tui::Canvas c(s.cols, s.rows);
        if (!fits(s)) {
            c.put(0, 0, "Q 退出  请放大到 68x24");
            return c;
        }
        auto r = right(s);
        tui::Painter{c, {0, 0, s.cols, 1}}.centered(0, "TinyBoard  模拟配置", 7);
        c.put(2, 3, "工程名");
        c.put(2, 4, name, focus == project ? 7 : 0, 28);
        c.put(2, 7, "目标芯片");
        c.put(2, 8, chips[chip], focus == device ? 7 : 0);
        tui::icon(c, r.x + 2, r.y, 36);
        c.put(r.x + 2, 8, uart ? "[x] USART" : "[ ] USART", focus == serial ? 7 : 0);
        c.put(r.x + 2, 9, spi ? "[x] SPI" : "[ ] SPI", focus == bus ? 7 : 0);
        c.put(r.x + 2, 12, std::format("采样频率  {} Hz", rate.value + 1),
              focus == frequency ? 7 : 0);
        rate.paint(c, track(s));
        c.put(2, 17, "[预览]", focus == preview ? 7 : 0);
        c.put(16, 17, "[记录]", focus == records ? 7 : 0);
        c.put(2, 22, "Tab 切换   空格勾选   方向键调整   Q 退出");
        return c;
    }
};
```

`main.cpp` 咱们照老样子交差就行，几乎是不用动的：

```cpp
#include "form.hpp"

int main(int argc, char** argv) {
    Form form;
    return tui::run(form, argc, argv);
}
```

## 编译和跑起来

前面几课的 `CMakeLists.txt` 咱们原样保留就好，而 `form.hpp` 是头文件，咱们把它和 `main.cpp` 放在同一层，编译目标其实不用动。咱们在 `~/my-tui` 里执行下面的命令：

```bash
cmake -S . -B build
cmake --build build --parallel 2
./build/tui --plain 68 24
```

`--plain` 模式是不碰真终端的，咱们拿它把一帧画到标准输出，然后就退出了，方便咱们检查（为方便您对照，行尾的填充空格咱们略去了）：

```text
                        TinyBoard  模拟配置

  工程名                             ▄█▄▄█▄
  温度记录仪                        ██▀██▀██
                                     ▀█▀▀█▀

  目标芯片
  F103C8                            [x] USART
                                    [ ] SPI

                                    采样频率  21 Hz
                                    -----#----------------------

  [预览]        [记录]

  Tab 切换   空格勾选   方向键调整   Q 退出

```

您去掉 `--plain` 直接敲 `./build/tui`，就能进交互了。转焦点靠的是 `Tab` 和 `Shift+Tab`，七个位置上的转圈就交给它们俩。调内容的话，焦点停在芯片上的时候，您按上下方向键就能换型号，停在 USART 或 SPI 上的时候，您按空格就能勾选，滑块您既能拿左右方向键一格一格地挪，换成鼠标的话，您也能在轨道上拖着走。想退出的话，您按 `Q` 就行，而 `Ctrl+C` 随时都能退。

## 一次试错

咱们可以拿滑块的调用条件做个实验：咱们把它改成只在焦点等于 `frequency` 时才调用 `input`，然后重新编译了再跑一遍。您拿鼠标按下轨道拖动，您途中按 `Tab` 把焦点切走再松手，滑块的值就停在切走焦点那一刻的位置，之后再按 Esc 也没反应了，撤销也就跟着断了。原因其实不难找：按下时 `Slider::start` 记了值，但是焦点一走，就没人把后续的鼠标事件递给它，拖动就悬在了半空。咱们把条件改回 `rate.start || focus == frequency`，只要拖动已经开始了，就算焦点切走了也继续接管，按 Esc 照样能回到按下前的值。您要是碰上同样的现象，改回这个条件就能对上的。

## 这课的边界

咱们有两处只画着、还不生效，咱们在这里得说清楚才行，免得您误会。工程名 `温度记录仪` 虽然显示在表单上了，但是这一课还没有编辑框，您按什么键它都不变，字符怎么定位、选中怎么替换，就是下一课的正题了。`[预览]` 和 `[记录]` 只是两个能停焦点的占位按钮，您按回车也没反应，要等后面几课咱们把功能填进去。

本课源码：[`form.hpp`](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch07-board/form.hpp)、[`examples/lesson35.cpp`](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch07-board/examples/lesson35.cpp)。
