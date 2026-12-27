---
title: "进度条还在走，工程名已经改了"
chapter: 7
order: 40
description: "CppTUI 第 40 课：打开预览时把配置存成副本，应用交给进度条慢慢走，期间改工程名也不影响，记录翻开还是预览那一刻的旧名字。"
tags: [host, cpp-modern, intermediate, 实战]
difficulty: intermediate
platform: host
cpp_standard: [23]
prerequisites: ["移动和缩放窗口时，谁处理 Esc？"]
related: ["表单上哪些框线可以去掉？"]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 进度条还在走，工程名已经改了

上一课咱们在 [移动和缩放窗口时，谁处理 Esc？](39-drag-window.md) 里给记录窗装好了拖动和缩放，咱们手里的工程还是 `~/my-tui` 这个目录，所以这一课咱们接着在里面盖房子。笔者点开 `[预览]`，在确认框里按了 Enter，画面看着是应用了，可等笔者再点 `[记录]`，里面躺着的还是“暂无记录”。配置明明应用了，记录里却一个字都没给咱们写进去，这个洞就是本课要补的。补之前有个躲不开的抉择要跟您商量一下：记录里存的，应该是哪一刻的配置呢？

## 存哪一刻，副本在打开预览时就定下来了

笔者的头一个念头是应用完成时拿界面现算一份存进去，这个版本笔者在纸上推了一遍就放下了：进度条要走整整四秒，这四秒里您要是把工程名改了，完成那一刻现算出来的就是新名字，预览时您亲眼看到的配置反而丢了。记录的意义呢，就是把应用那一刻的样子留下来。

其实换个思路想，副本咱们根本就用不着等。第 38 课咱们打开确认框时就写过一句 `pending = settings()`，配置的副本在预览那一刻已经存好了，所以应用完成时只要把副本转正，咱们就把它交给 `saved` 了。预览之后您改工程名，改的是表单，副本其实不受影响，所以记录翻开，咱们看到的就是旧名字。而且记录本身也只活在内存里，程序一退它就没了，咱们也不会把它写到任何文件里去。

## board.hpp：把应用变成一段带进度的过程

新头文件 `board.hpp` 咱们让它继承上一课的 `Windows`，然后咱们再加三个成员：`percent` 管的就是进度百分比，`applying` 存的是正在应用的那个副本，`busy` 告诉咱们应用还在不在跑。

```cpp
// board.hpp
#pragma once
#include "windows.hpp"

struct TinyBoard : Windows {
    int percent = 0;
    std::string applying;
    bool busy = false;

    std::chrono::milliseconds interval() const { return std::chrono::milliseconds(busy ? 200 : 0); }
    bool update(const tui::Event& e, tui::Size s) {
        if (e.kind == tui::Event::tick) {
            if (busy && (percent += 5) == 100) {
                saved = applying;
                busy = false;
                if (focus == preview) focus = records;
            }
            return true;
        }
        bool keep = Windows::update(e, s);
        if (busy && layer == confirm) layer = none;
        if (accepted && !busy) {
            applying = pending;
            busy = true;
            percent = 0;
        }
        return keep;
    }
    tui::Canvas frame(tui::Size s) const {
        auto c = Dialogs::frame(s);
        if (fits(s) && layer == none) {
            int bars = percent / 5;
            c.put(2, 19,
                  std::format("[{}{}] {}%", std::string(bars, '#'), std::string(20 - bars, '-'),
                              percent));
        }
        return c;
    }
};
```

代码咱们分三段看。计时这一段咱们看 `interval()`：忙的时候它给咱们返回 200 毫秒，事件循环就照这个节奏给咱们发 tick 事件，空闲的时候它就返回 0，这其实是告诉框架的，这阵子不用再申请应用的时钟事件，所以 tick 一发都不来。不过底层那圈循环并没有停下来，按键和窗口尺寸的检查它都照旧做，有了动静画面就跟着更新。tick 进来以后咱们接着看，`percent += 5` 加到 100 的那一拍就收尾，咱们用 `saved = applying` 把副本转正，`busy` 也随之放下了。收尾处那个判断值得您多看一眼：焦点还停在预览按钮上，程序才替您翻到 `[记录]`，您要是已经挪去别处打字了，那焦点就一动不动地留在原地。

咱们再看应用这一段，咱们在确认框里按 Enter，第 38 课写下的 `Dialogs::update` 会摆好 `accepted` 标记。咱们在 `Windows::update` 回来之后查它，忙完了才接单，咱们用 `applying = pending` 把副本领走，`busy` 也就立起来了，进度也随之归零了。副本 `pending` 是打开预览那一刻复制下来的，接单用的就是它，所以往后这四秒里您在输入框里改来改去，改的只是表单，这个副本是动不到的。中间那句 `layer == confirm` 的压层是给手快的人准备的，应用还在跑的时候您又点了一次预览，确认框就被直接收掉了，不给二次接单的机会。

画进度条的地方咱们看 `frame()`。等 `Dialogs::frame` 画好了表单，窗口够大又没开浮窗的时候，咱们就在按钮下面补一行进度条。每走 5% 就把一格的短横换成 `#`，到了 20% 您看到的就是 `[####----------------] 20%`。

## 动手做个实验

收尾的这个焦点判断，咱们可以亲手做一组对照实验：把 `if (focus == preview)` 这个条件去掉，改成无条件的 `focus = records;`，咱们重新编译再跑一遍。您点 `[预览]`，在确认框里按了 Enter，紧接着点进工程名的框里，用 Ctrl+A 改了名，字打到一半进度到了头，您就会看到焦点猛地跳去 `[记录]` 按钮，接着敲的那个字母没进编辑框，落在了全局快捷键上，敲的是 q 的话程序当场就退了。改回带条件的判断再试一遍，焦点只在您没离开预览按钮时才翻页，手上的字它一个也不抢。

## 编译与运行

咱们沿用前面的 `CMakeLists.txt`，不给工程添新的目标。您把上面新建的 `board.hpp` 放在 `windows.hpp` 旁边，再用下面的代码替换上一课的 `main.cpp`。原来的头文件咱们都留着。

```cpp
// main.cpp
#include "board.hpp"

int main(int argc, char** argv) {
    TinyBoard board;
    return tui::run(board, argc, argv);
}
```

咱们在 Linux 上拿 GCC 16.2.1 编译并跑起来。这块画面是按字符对齐的，行尾本来垫了一串空格，为方便您对照，填充空格咱们略去了，行数和行首的位置都没动：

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

  [--------------------] 0%


  Tab 切换   空格勾选   方向键调整   Q 退出

```

您去掉参数跑 `./build/tui`，点开 `[预览]` 后在弹出的确认框里按回车。趁按钮下面的进度条还没走完，点进工程名的编辑框，用 Ctrl+A 选中原来的名字再输入 `A`。等进度到了 100%，您再敲个 `q`，看看框里的名字是不是 `Aq`，然后点开 `[记录]` 对照一下预览时的旧名字。试完了按 Ctrl+C 退出。

笔者在 WSL2 里的 Arch Linux 上用伪终端回放了键鼠操作：点了 `[预览]` 并按回车确认，接着点进工程名的编辑框，敲了 `q`。这时框里显示的是 `q温度记录仪`，进度才走到 5% 就按了 Ctrl+C 退出。桌面上的手动操作和原生 Windows 这回都没测。

那进度走完了呢？咱们另写了个小程序，直接调用 `TinyBoard::update` 来模拟输入和时钟的动作。确认预览后咱们把焦点放到工程名的编辑框里，用 Ctrl+A 和字母 `A` 替换了原来的名字，再送了 20 次 `tick`。进度到了 100%，编辑框的焦点还在。咱们这时再送一个 `q`，程序打印出来的记录仍是 `温度记录仪 F103C8 21Hz UART`，工程名却已经是 `Aq` 了。

咱们再跑一遍前几课留下的 `status.line` 和 `text.width`，两条测试也都通过了：

```console
$ ctest --test-dir build --output-on-failure
100% tests passed out of 2
```

## 练习：进度收尾时别抢正在打字的焦点

实验工程里的 `user/board/board.cpp` 还有一个更大的 `BoardStudio` 例子，它的 `advance()` 负责在应用完成之后做收尾。这道选做题（CP20）要去[实验工程](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/README.md)的练习关里导出，您跟着 README 里的导出说明走，在实验工程的根目录下用 `cmake -DSTEP=20 -DOUT="$HOME/cpptui-cp20" -P checkpoints/export.cmake` 把这一关的练习版和参考答案单独导出来。

题面和操作的次序写在导出目录下的 `cp20-board/TASK.md` 上，咱们在这儿给的目标和它是一致的。咱们给这道题留的目标是：应用配置的时候，用户往往已经点进了 `项目名称` 那个输入框去改名字，完成回调却把光标抢走了，所以您要做的就是在收尾的时候看看焦点还在不在原来的 `预览配置` 按钮上，您要是看到焦点还在那儿，您才把它转到 `查看记录` 那边去。

验这道题得到导出工程 `BoardStudio` 的界面里做，按 `TASK.md` 给的次序按 Enter、Tab、Enter，进度没走满的时候点进 `项目名称` 的框里，等完成之后您输入 q，这个 q 应该写进文本框才对呀，记录里保留的也得是确认那一刻的配置。课堂这边的手写版您也可以对照着感受一遍，不过 TinyBoard 的守卫这一课已经写好了，操作是点了 `[预览]` 再按回车，输入框叫的是 `工程名`，所以它本来就守得住，不用再改什么。您再跑一遍，期间别的控件都不要碰，完成之后您直接按 Enter，能打开记录吗？琢磨一下两种情形的差别到底出在哪儿。

下一课咱们保持内容和顺序不变，咱们把粗框换成细线，再去掉组内的线，改用空白来分组就可以了。

您可以对照[本课新增的 `board.hpp` 和改动的 `main.cpp`](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/tree/main/code/volumn_codes/vol8-labs/cpptui/course/40)。
