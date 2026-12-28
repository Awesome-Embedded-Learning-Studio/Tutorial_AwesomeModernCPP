---
title: "给 TinyScope 换一套配色"
chapter: 5
order: 26
description: "CppTUI 第 26 课：按 T 键在三套 SGR 配色间轮换，颜色按通道角色定，默认色跟着终端走不等于白色。拖分隔线才扩展波形空间，关闭通道不重排。"
tags: [host, cpp-modern, intermediate, 实战]
difficulty: intermediate
platform: host
cpp_standard: [23]
prerequisites: ["拖到一半按 Esc，分隔线回到哪儿？"]
related: ["关掉颜色、放下鼠标，再操作一次逻辑分析仪"]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 给 TinyScope 换一套配色

咱们上一课[拖到一半按 Esc，分隔线回到哪儿？](25-splitter.md)已经把它拖到哪儿，波形区就让到哪儿了，您按一下 Esc 还能退回去。配色上咱们从第 23 课起用的就是写死的一套，四路各自领了固定的颜色，所以咱们看画面就能分清谁是时钟、谁是片选，不过那一套颜色咱们一直没动过。这一课笔者陪您给它加上轮换：您按一下 T 就换一套配色，您连按三下，就又回到起点了。颜色按每一路的角色来定，所以哪路该醒目、哪路该安静，咱们都有说法。顺带咱们把两件事看清楚：只有咱们亲手拖动分隔线，波形的空间才会扩展，而关掉一路，剩下的通道也不会重排占满。

## 颜色按角色定

终端里的颜色靠一类叫 SGR 的控制序列，它的全称是 Select Graphic Rendition，中文的意思是选择图形再现。它其实就是一串以 Esc 开头的字节，其中的编号 30 到 37 是八种普通前景色，90 到 97 是同一批色的加亮版本，而 0 则是恢复默认。咱们往 `TinyScope` 的 `colors` 数组里存的就是这些编号，`Scope` 画标签的时候把它们拼进序列发给终端，您看到的颜色全从这儿来的。

咱们看第一套 `{36, 33, 35, 34}`，它按四路的角色来分：其中的 SCK 是时钟，一路里方波翻得最勤的就是它，咱们给它青色，让它当画面的骨架。MOSI 管的是发送，咱们给它黄色。MISO 管的是接收，咱们给品红，这样就跟发送那路区分开了。CS 片选大部分的时间都趴在低电平不动，咱们给它蓝色，让它安安静静地不抢眼。这一套编号不是本课新挑的，它就是第 23 课起一直住在 `scope.hpp` 里的默认值，咱们拿它当轮换的起点。咱们再看第二套 `{92, 96, 93, 95}`，它换成了另一组加亮色相：SCK 配的是 92 的亮绿，MOSI 配的是 96 的亮青，MISO 配的是 93 的亮黄，CS 配的是 95 的亮品红，全是 90 到 97 里的加亮编号，深色的背景下更醒目，适合底色很暗的终端，不过每个路对应的色相跟第一套并不一一对应，实际显出来是什么颜色还得看您终端的色板。第三套的四个位置全是 0，也就是全部交回终端的默认前景色。这里有个容易误会的点，咱们得说清楚：默认色其实不等于白色。它跟着您的终端主题走，您的终端配米白还是浅灰、偏暖还是偏冷都有可能。第三套的用处是留白，把颜色全收走了，让咱们盯着波形形状本身看。

咱们给这套课程写的精简版只有三套朴素的配色，没有更多花样了，颜色跟着角色走的思路才是您要带走的东西。

## 新建 tiny_scope.hpp，替换 main.cpp

咱们还是在 `~/my-tui` 里接着写工程。上一课的 `ui/splitter.hpp` 和它背后的几个头文件咱们一个字不改接着用，新建的 `tiny_scope.hpp` 把主题状态包在 `DragScope` 外面，然后咱们把主程序换到新视图。

`tiny_scope.hpp` 的全文咱们放在下面：

```cpp
#pragma once
#include "ui/splitter.hpp"

struct TinyScope : DragScope {
    int theme = 0;
    bool update(const tui::Event& e, tui::Size size) {
        if (e.text == "T" || e.text == "t") {
            constexpr std::array<int, 4> styles[] = {
                {36, 33, 35, 34}, {92, 96, 93, 95}, {0, 0, 0, 0}};
            theme = (theme + 1) % 3;
            colors = styles[theme];
            return true;
        }
        return DragScope::update(e, size);
    }
    tui::Canvas frame(tui::Size s) const {
        auto c = Scope::frame(s);
        if (s.cols >= 46 && s.rows >= 14) c.put(27, 13, "←→ 调宽  T 换色");
        return c;
    }
};
```

`main.cpp` 咱们替换成下面这几行：

```cpp
#include "tiny_scope.hpp"

int main(int argc, char** argv) {
    TinyScope scope;
    return tui::run(scope, argc, argv);
}
```

咱们逐段看。`TinyScope : DragScope` 接的是上一课的子类，拖动、名称区开关、方向键挪线的判断都原样继承。`theme` 记咱们停在第几套配色，它是从 0 起步的。`update` 里新插了一个拦 T 键的分支，`e.text == "T" || e.text == "t"`，其实是想让大小写都认，这样谁也不想按 Shift 还得挑时候了。`styles` 数组把三套编号排好了，`constexpr` 让它在编译的阶段就把值定下来，不占运行时的功夫。`theme = (theme + 1) % 3` 咱们拿它往后轮，转到头就绕回了第一套。`colors = styles[theme]` 把整套编号交给继承来的颜色数组，`colors` 是住在 `Scope` 里的，一直是画标签时真正读到的数组，下一帧就换上新色了，函数返回了真，画面就重画了。剩下的键落回原来的 `DragScope::update`，拖动的活一件不少。

咱们看 `frame`。咱们在这里调 `Scope::frame(s)`，把底图画完了，咱们再在底栏补一句提示。条件 `s.cols >= 46 && s.rows >= 14` 跟窗口的尺寸挂钩，画面够大的话，咱们才把提示放上去，窗口缩得太小就不放了，免得把版面给挤乱了。底栏原有那一句从画布的开头一直占到了第 24 列（列号从 0 起算），咱们的新提示画在第 27 列、13 行，跟前面的提示中间空出了两列，所以两个提示并排一行，咱们看着留出来的空当，就不觉得它们挤在一处了。

## 实测

咱们在 `~/my-tui` 目录下构建：

```bash
cmake -S . -B build
```

```bash
cmake --build build --parallel 2
```

接着咱们跑测试：

```bash
ctest --test-dir build --output-on-failure
```

```text
100% tests passed out of 2
```

然后咱们用纯文本预览确认画面：

```bash
./build/tui --plain 48 14
```

![按 48 列 14 行的预览逐格重绘，四条通道均已打开，焦点在 SCK，分隔线右侧显示波形](../images/lesson26-themes.svg)

纯文本预览里颜色是显不出来的，所以交互的部分笔者在伪终端里回放了：48 列 14 行的画面里笔者连按三下 T，配色依次换过了暗色系、加亮系和默认色，走了一圈回到起点，每按一下画面当场就换了色。咱们把分隔线往左拖，波形的空间就撑开了，往右拖的话名称区变宽，波形区反而收窄了。窗口缩窄之后波形区的列数不够，标签就从右边裁掉了一截。咱们按空格关掉一路，剩下的三路各占各的行，谁也不会挪去补空位的，关掉的行就那么空着了。

## 动手试一把

咱们来做个能亲眼看到后果的实验。把第三套的 `{0, 0, 0, 0}` 改成 `{37, 37, 37, 37}`，重新编译了再跑，您按 T 切到第三套。37 指的是调色板里的白，至于您屏幕上显出来的是不是纯白，得看您的终端主题。咱们拿它跟 0 那套对比着看，默认色是跟着主题走的，一般的主题下要柔和些，37 这套的亮度高，四路的颜色又全是一个色，看久了累不累，您切过去自己感受最准。试完了记得改回 `{0, 0, 0, 0}`，画面就回到安静了。

## 本课小结与下一步

这一课咱们给 TinyScope 装上了轮换配色的 T 键，您每按一下，咱们看到的配色就换到下一套，您转到第三套之后再按一下，咱们就又绕回了起点。三套颜色咱们是按通道的角色定的：时钟的 SCK、发送的 MOSI、接收的 MISO、片选的 CS 各领各的色，第三套咱们拿它把颜色全交回终端，而咱们说的默认色是跟着您的主题走的，咱们不能把它跟白色画上等号。咱们还对着代码和实测看清了一个差别：只有咱们亲手拖动分隔线，波形的空间才会扩展，您也不会看到剩下的通道重排去占满空位，空下来的行就那么空着了。

请您按 ↓、空格、↑，看看焦点回到 SCK 后，MOSI 是否仍然关闭。再按一次空格，这次应该只有 SCK 改变状态。

下一课咱们要解决鼠标的依赖，咱们给每个鼠标动作都配上对应的键，您全程不碰鼠标也能走完 TinyScope。那您切到默认色那套之后，焦点会落在哪儿、您还分不分得清各路的开与关呢？颜色不该是咱们唯一的信息载体，对比度咱们得按角色查，这些咱们留到下一课一起看。

本课源码：[`main.cpp`](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch05-scope/main.cpp)、[`tiny_scope.hpp`](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch05-scope/tiny_scope.hpp)。
