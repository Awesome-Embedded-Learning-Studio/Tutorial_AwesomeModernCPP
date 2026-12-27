---
title: "选中一个汉字，该替换哪几个字节？"
chapter: 7
order: 36
description: "给工程名装上编辑框，用字素边界定位选区，按列宽画高亮，按字节偏移替换文字"
tags: [host, cpp-modern, intermediate, 实战]
difficulty: intermediate
platform: host
cpp_standard: [23]
prerequisites: ["给 TinyBoard 排出一张配置表单"]
related: ["列表滚远了，选中的那一行还在吗？"]
---

# 选中一个汉字，该替换哪几个字节？

上一课咱们把 TinyBoard 的配置表单铺好了（见[给 TinyBoard 排出一张配置表单](35-form.md)），咱们上次画的工程名 `温度记录仪` 一直画在第 4 行上，怎么按它都不动。这回笔者给它补上编辑框，顺带把汉字带来的老问题正面答一遍：UTF-8 里 `温` 占三个字节，在屏幕上却只占两列而已，光标要是停在半截字节上会怎样？一替换整行就全乱了码。所以咱们这课就围着这件事转。

## 字节还是列

这一课笔者把需求摊开来看：鼠标点进框里要能定位光标，往左右拖出想要的选区，反着拖的话选区也得成立，打字的时候把选区换掉，退格的时候删掉一个整字。所以设计上咱们定了两件事。选区的两个端点 `anchor` 和 `cursor` 都存的是字节偏移，替换的时候按字节区间把字符串剪了再拼回去。剪口对不对得齐字素的边界，看的其实就是两端的偏移从哪儿来，它们得是字素遍历给出来的才行，汉字才不会被切成半截的字节，所以这套保证是有前提的。而画高亮时才换成列，一个字素占几列的宽度，由 `next_glyph` 算出的宽度说了算，它还把重音符号并进前面的字素，做的是有限的分组。列和字节的换算只发生在进框和画框两处，中间的运算咱们全部用字节。

## 拼出 ui/editor.hpp

咱们在 `ui/` 目录新建 `editor.hpp`，把代码分成三段慢慢地写。头一段是咱们要存的成员，而后是两个核心函数的声明：

```cpp
#pragma once
#include "buttons.hpp"

namespace tui {
struct Editor {
    std::size_t anchor = 0, cursor = 0;
    bool dragging = false;

    static std::size_t index(std::string_view s, int col) {
        auto length = s.size();
        while (!s.empty() && col > 0) col -= next_glyph(s).width;
        return length - s.size();
    }

    void replace(std::string& s, std::string_view text) {
        auto first = std::min(cursor, anchor);
        auto last = std::max(cursor, anchor);
        std::string next = s.substr(0, first) + std::string(text) + s.substr(last);
        if (width(next) > 27 || next.size() > 128) return;
        s = std::move(next);
        cursor = anchor = first + text.size();
    }
```

`index` 把列换回字节：咱们从字符串里一个个取字素，拿列数一个一个地把它抵掉，抵完剩下的长度就是那个字素开头的字节位置。`replace` 拿两端点里小的一个当头、大的当尾，把中间的那段剪了再接上新的文本。新串的宽度超过 27 列或者字节超过 128，咱们就整个放弃，这次输入咱们就当它没发生过。27 列是因为框面画了 28 列，最后一列留着给光标的下划线，名字本身能装的显示列就只有 27 列，字节那头的 128 则是存储上的另一道保险。替换成功后两个端点都挪到插入文本的末尾，接着打字就顺下去了。

中间的一段是 `input`，所有的事件都在这里分派，咱们逐段往下看它怎么处理：

```cpp

    bool input(std::string& s, const Event& e) {
        if (e.kind == Event::resize) dragging = false;
        if (e.kind == Event::pointer) {
            auto m = e.mouse;
            if (m.action == Pointer::down && Rect{2, 4, 28, 1}.contains(m.x, m.y)) {
                anchor = index(s, m.x - 2);
                dragging = true;
            }
            if (!dragging) return false;
            cursor = index(s, m.x - 2);
            if (m.action == Pointer::up) dragging = false;
            return true;
        }
        if (e.kind != Event::key) return false;
        if (e.text == "\x7f" || e.text == "\b") {
            if (cursor == anchor && cursor > 0) {
                auto before = std::string_view(s).substr(0, cursor);
                while (!before.empty()) {
                    anchor = cursor - before.size();
                    next_glyph(before);
                }
            }
            replace(s, "");
        } else if (e.text == "\x1b[H") cursor = anchor = 0;
        else if (e.text == "\x1b[F") cursor = anchor = s.size();
        else if (e.text == "\x01") { anchor = 0; cursor = s.size(); }
        else if (!e.text.empty() && static_cast<unsigned char>(e.text[0]) >= 32)
            replace(s, e.text);
        else return false;
        return true;
    }
```

鼠标按下时咱们算出按下点的字节位置记进 `anchor`，拖动的期间 `cursor` 跟着鼠标走，松手的话再把 `dragging` 收掉。退格是最讲究的，光标和选区重合的时候不能无脑减一，所以咱们往前逐字素走，找到上一个字素的起点，把 `anchor` 挪过去再整字删了，`温` 字一退就没了，不会剩下半个字节等下一次按退格的时候炸出乱码。`Home`、`End` 和 `Ctrl+A` 各认一个自己的控制序列，可见的字符走 `replace`，其余的按键返回假交还给表单，这样 `Tab` 才能照常地把焦点切走。

最后的一段管画，咱们把它接着写完：

```cpp

    void paint(Canvas& c, std::string_view s) const {
        c.put(2, 4, std::string(28, ' '));
        int x = 2;
        auto length = s.size();
        while (!s.empty()) {
            auto i = length - s.size();
            bool on = cursor == anchor ? i == cursor :
                      i >= std::min(anchor, cursor) && i < std::max(anchor, cursor);
            auto g = next_glyph(s);
            c.put(x, 4, g.text, on ? 7 : 0);
            x += g.width;
        }
        if (cursor == anchor && cursor == length) c.put(x, 4, "_", 7);
    }
};
}  // namespace tui
```

`paint` 每帧把 28 列都清空了，而后逐字素地画。判断高亮时咱们拿两个字节偏移比大小，循环里算出的正好是每个字素开头的字节位置，所以直接可比。选区和光标重合时只亮光标所在的格子，挪到串尾的话就画一条下划线当光标使。

## 拼出 edit_form.hpp

表单这边咱们新建 `edit_form.hpp`，继承上一课的 `Form`：

```cpp
#pragma once
#include "form.hpp"
#include "ui/editor.hpp"

struct EditForm : Form {
    tui::Editor editor;
    bool update(const tui::Event& e, tui::Size s) {
        if (e.kind == tui::Event::resize) editor.dragging = false;
        if (fits(s)) {
            if (e.kind == tui::Event::pointer && e.mouse.action == tui::Pointer::down
                && tui::Rect{2, 4, 28, 1}.contains(e.mouse.x, e.mouse.y)) focus = project;
            if (focus == project && editor.input(name, e)) return true;
        }
        return Form::update(e, s);
    }
    tui::Canvas frame(tui::Size s) const {
        auto c = Form::frame(s);
        if (fits(s) && focus == project) editor.paint(c, name);
        return c;
    }
};
```

鼠标按在工程名的格子里（第 4 行、第 2 列起的 28 列），咱们就把焦点拨到 `project`，而同一个按下事件接着交给编辑框，光标的落点一步就到位。`Shift+Tab` 从芯片倒退一格的话也能进去，可进场的时候默认还是停在芯片上。焦点在 `project` 上的时候事件交给 `editor.input`，它吃掉了就到此为止，`q` 也就落进名字里了，也就不再触发退出了。画的时候咱们同样只在焦点对上时把编辑框叠到名字那一行。`main.cpp` 咱们只换个头文件、换个类型，其余的都不动：

```cpp
#include "edit_form.hpp"

int main(int argc, char** argv) {
    EditForm form;
    return tui::run(form, argc, argv);
}
```

## 编译和跑起来

前面几课的 `CMakeLists.txt` 原样保留，咱们把 `editor.hpp` 放进 `ui/`，`edit_form.hpp` 和 `main.cpp` 放在顶层的目录里。然后咱们在 `~/my-tui` 里执行：

```bash
cmake -S . -B build
cmake --build build --parallel 2
./build/tui --plain 68 24
```

`--plain` 模式是给咱们自动化用的，它把一帧画到了标准输出就退，不碰您手上的真终端，下面贴的是咱们实测的输出：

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

画面跟上一课的一个样，名字还没被咱们动过。您去掉 `--plain` 敲 `./build/tui` 进交互，然后您按一下 `Shift+Tab`，焦点也就从芯片拨到工程名了，框里亮起了光标。

进了框以后您直接打字，字就往里进了，`q` 也写进名字里了，所以退出得换个路子，您拿 `Tab` 把焦点挪走了再按 `Q` 就退了，`Ctrl+C` 随时都是能退的。

选区您就拿名字来练，您把名字改成 `海风路` 之后，再拿您的鼠标在 `风` 字那儿按下往右拖，高亮就把它整个罩住了，您再打个 `滨` 字进去，名字也就成了 `海滨路`，而从 `路` 那头往回拖选中同一个字，替换出来的结果也得一样。`Home` 和 `End` 是跳到行头行尾的，`Ctrl+A` 是一次全选的，退格的话您按一次就删掉一个整字。

## 排序漏了会怎样

这个问题您把 `replace` 的头两行改回去就能亲眼看到：去掉 `std::min` 和 `std::max`，简单地拿 `cursor` 当头、`anchor` 当尾去剪字符串。正向从左往右选中的时候 `cursor` 比 `anchor` 大，剪出来的是 `cursor` 之前那段接上新字再接上 `anchor` 之后的尾巴，选中的 `风` 没被换掉，新的 `滨` 倒插在了它前面，名字成了 `海风滨风路`。反向从右往左拖的时候 `cursor` 比 `anchor` 小，头尾正好是排好的，替换出来反而是对的 `海滨路`。咱们把两个方向各拿小例子跑过一遍，输出的跟上面说的也是同一回事，所以这个错只在正向拖选时冒出来。改回现在这版的话，`std::min` 和 `std::max` 把两个端点排好序了再剪，正向和反向替换出来的结果就完全一致。

## 学有余力的话，去做 CP17

练习库里给本课配了一道选做题 CP17，练的就是用字素边界替换中英文选区，这道题住在[实验工程](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/README.md)（参考工程）的练习关里。您跟着 README 里的导出说明走，在参考工程的根目录下用 `cmake -DSTEP=17 -DOUT="$HOME/cpptui-cp17" -P checkpoints/export.cmake` 就能把这一关的练习版和参考答案单独导出来，要改的是导出目录里 `cp17-editor/practice/libs/ui/src/text_field.cpp` 的 `TextField::replace_selection`，题目卡也就住在您导出来的这同一个 `cp17-editor` 目录里。那边的起点版本拖选后输入只往里插新字，旧的原样留着，所以您要做的跟本课的 `replace` 是同一件事，把选区的两端按大小排好了序，再从 `slots_` 里取出对应的字节起止位置去剪。验收就拿站牌上的 `海风路` 来试，您把 `风` 字拖选后换成 `滨`，站牌就得变成您要的 `海滨路`，反向拖选和退格的替换也得生效，您输入 `q` 的时候它不退出，退出得靠您按 `Ctrl+C`。做完您还可以想想练习页留的那句追问，要是您拿字素下标直接当 UTF-8 字节偏移，前面已有汉字的选区会被算到哪儿去？

## 这课的边界

这个框是单行的，咱们给框面画了 28 列，您往名字里装的显示列最多 27 列，最后一列留给光标的下划线，字节数那头咱们还封了 128，哪一头超了输入就整个丢弃，而换行和多行编辑都没做。选区只在框内有它的意义，您把焦点一挪走，编辑框也就跟着收起来了，名字回到普通的显示。

咱们把本课的完整源码放在这里：[第 36 课的 course/36 目录](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/tree/main/code/volumn_codes/vol8-labs/cpptui/course/36)。
