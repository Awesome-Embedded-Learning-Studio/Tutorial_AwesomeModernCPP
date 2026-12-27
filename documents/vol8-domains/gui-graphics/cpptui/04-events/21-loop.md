---
title: "没人按键时，程序在做什么？"
chapter: 4
order: 21
description: "CppTUI 第 21 课：把等待输入和检查窗口尺寸的循环提取到 app，应用用 update 改状态、用 frame 交画布，poll 带着上限等待，没人按键也每 100 毫秒醒一次查尺寸。"
tags: [host, cpp-modern, intermediate, 实战]
difficulty: intermediate
platform: host
cpp_standard: [23]
prerequisites: ["鼠标点的是画布上哪一格？"]
related: ["把一帧界面保存成纯文本"]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 没人按键时，程序在做什么？

咱们在[上一课《鼠标点的是画布上哪一格？》](20-mouse.md)里把鼠标接进了输入管线，可主循环还是从前的写法：`read(0, &byte, 1)` 死等一个字节的做法没变，没人按键时整个程序就动不了，咱们把窗口拉大拉小它也不知道。这一课咱们就把这个又等输入又该看尺寸的循环提取出来，放进新的 `app` 目录，剩下的代码只回答两个问题：状态怎么改，画面长什么样。

## 为什么需要这个抽象

一个字节一个字节死读的写法有两个毛病，咱们分开看。一个是等待没办法让给别的事：咱们想在没人按键时干点别的，比如走时钟、查当前的窗口尺寸，`read` 就把整个程序摁在那儿了。而序列可能被终端拆成几段送来，第 19 课写的 `Decoder` 靠后续字节攒齐一条，可要是后半截迟迟不来的话，程序就没了退路，咱们只能干等。

Linux 给了一个系统调用叫 poll，poll(2) 的手册页里写得直白：它帮咱们看着几个通道，最多等指定的毫秒数，有动静或者到了点就回来。通道 0 就是咱们的标准输入，等待从此有了上限。窗口尺寸咱们不靠信号拿，用 ioctl 的 `TIOCGWINSZ` 直接问终端要（termios(3) 手册页描述的就是终端这类设备的属性），而循环本来大约每 100 毫秒就要醒一次，顺手查一下尺寸就够了，信号处理在这个规模里只会给咱们添乱。

咱们用 `app` 这一层把醒的时刻和画面的样子分成了两边，应用这边（这一课叫 `Panel`）交出三样东西：`interval()` 给出的是时钟周期，`update(event, size)` 收了事件就改状态，交回 false 的意思是咱们要退出，不过循环只在按键、鼠标和时钟上查这个返回值，尺寸事件的返回值它不看，`frame(size)` 交出这一帧的画布，画上屏的事归 `interact` 里的 `Renderer` 管。事件咱们分成了四种：按键 `key`、鼠标 `pointer`、尺寸变了 `resize`、时钟到点 `tick`。`interval()` 交回 0 就表示咱们不要时钟，而 `interact` 不会往应用发 tick，不过这说的是不发时钟事件，但是循环本身没有睡死：等待的上限是 100 毫秒，程序静置的时候也会定期醒来查尺寸。

循环里的一个计时是留给解码器的：字节一到咱们手里，咱们就把过期线定在 50 毫秒后。序列要是让终端拆成了两截，后一截多半就紧跟着到了，这 50 毫秒就是给不完整输入留的余量。到了点还没等齐，就按第 19 课解码器的做法放行：截断的 UTF-8 会逐字节交回替换符，攒着的字节照这样分流完交给应用，程序就不会被半条序列卡死了。

另一个计时是留给尺寸检查的，用的是 poll 的等待上限：咱们知道 poll 单次最多等 100 毫秒，循环每醒一回的时候，咱们就顺手查一次尺寸。可这 100 毫秒说的是单次等待的上限，并不是准时的节拍，两回检查隔多久还得把重画、分流花掉的时间算进去，所以每 100 毫秒准时查到一遍尺寸，并没有这样的保证。

还有一对容易混的东西要分清：poll 交回 0 是等够了没人来，咱们管它叫等待超时，程序照常接着转就是了。poll 说有输入、`read` 却交回了 0，那是标准输入关了，比如终端那头退出了，这时程序才真的结束。您把程序跑起来之后也可以自己验一把：静置一会儿再按个键，查的就是它有没有把超时误当成输入结束。

## 新增 app/loop.hpp

咱们还在 `~/my-tui` 里动手，`terminal` 目录、`base` 目录、已有的测试文件和 CMake 目标都留着不动，默认的主程序目标还是 `tui`。咱们建个目录：

```bash
mkdir -p app
```

`app/loop.hpp` 是比较长的一份，咱们分两段给，第一段和第二段是接在一起的，其实是同一个文件：

```cpp
#pragma once
#include "../base/paint.hpp"
#include "../terminal/decoder.hpp"
#include "../terminal/pointer.hpp"
#include "../terminal/session.hpp"
#include <algorithm>
#include <chrono>
#include <poll.h>
#include <sys/ioctl.h>

namespace tui {
struct Size {
    int cols, rows;
    bool operator==(const Size&) const = default;
};

inline Size screen() {
    winsize w{};
    if (ioctl(1, TIOCGWINSZ, &w) != 0) return {1, 1};
    return {std::clamp<int>(w.ws_col, 1, 512), std::clamp<int>(w.ws_row, 1, 512)};
}

struct Event {
    enum Kind { key, pointer, tick, resize } kind;
    std::string text{};
    Pointer mouse{};
};
```

咱们在这一段定下三样东西。`Size` 装的是行列数，`operator==` 用 `default` 让编译器生成逐成员的比较，后面咱们判断尺寸变没变全靠它。`screen()` 是拿 `TIOCGWINSZ` 向标准输出问尺寸的，问不到咱们就给 1 乘 1，行列都夹在 1 到 512 的范围里，免得某些环境交回 0 咱们把画布做小了。咱们用 `Event` 把四种事件装进一个结构，分流的工作交给 `kind`，按键和坏序列时 `text` 里带的是字节，鼠标事件 `mouse` 里装的是坐标。

```cpp
template <class View>
int interact(View& view) {
    using Clock = std::chrono::steady_clock;
    using namespace std::chrono_literals;
    auto session = Session::open();
    if (!session) {
        std::cerr << session.error() << '\n';
        return 1;
    }
    MouseMode mouse;
    Decoder decoder;
    Renderer renderer;
    Size size = screen();
    auto period = view.interval();
    auto due = Clock::now() + period;
    auto expire = Clock::time_point::max();
    bool dirty = true;
    for (;;) {
        if (dirty) {
            std::cout << renderer.draw(view.frame(size)) << std::flush;
            if (!std::cout) return 1;
            dirty = false;
        }
        if (period != view.interval()) {
            period = view.interval();
            due = Clock::now() + period;
        }
        auto wake = std::min(Clock::now() + 100ms, expire);
        if (period > 0ms) wake = std::min(wake, due);
        int ms = std::max(
            0, int(std::chrono::ceil<std::chrono::milliseconds>(wake - Clock::now()).count()));
        pollfd input{0, POLLIN, 0};
        int ready = poll(&input, 1, ms);
        if (ready < 0 && errno == EINTR) continue;
        if (ready < 0) return 1;
        if (ready > 0) {
            char buf[256];
            auto count = read(0, buf, sizeof buf);
            if (count <= 0) return count < 0 ? 1 : 0;
            decoder.push({buf, static_cast<std::size_t>(count)});
            expire = Clock::now() + 50ms;
        }
        if (auto next = screen(); next != size) {
            size = next;
            view.update(Event{Event::resize}, size);
            dirty = true;
        }
        while (auto part = decoder.pop(Clock::now() >= expire)) {
            if (*part == "\x03") return 0;
            auto p = pointer(*part);
            Event e = p ? Event{Event::pointer, {}, *p} : Event{Event::key, *part};
            if (!view.update(e, size)) return 0;
            dirty = true;
        }
        if (!decoder.pending()) expire = Clock::time_point::max();
        if (period > 0ms && period == view.interval() && Clock::now() >= due) {
            if (!view.update(Event{Event::tick}, size)) return 0;
            due = Clock::now() + period;
            dirty = true;
        }
    }
}
}  // namespace tui
```

`interact` 是个写好的模板，`View` 就是咱们说的应用这边，`Panel` 马上就要照这个形状来写了。时钟咱们选 `steady_clock`，而它只会往前走，量间隔咱们不怕系统把时间改回去，cppreference 上对它跟系统时钟的差别有说明。每圈循环从头到尾是这么走的：进圈看画面脏不脏，脏了就调 `Renderer::draw` 重画，这是第 14 课的老朋友，它自己记下了上一帧，只发变过的格子。接着咱们重新问一次 `interval()`，应用中途改了周期也接得住，想要动画就在这里把下一次的时钟事件约定好。然后就轮到咱们让 poll 带着上限等待，咱们等它回来之后，要是看到它报了标准输入有动静，就让 `read` 替咱们把字节收进来交给 `Decoder` 攒着。输入那边没动静的时候，咱们照样问一次终端的尺寸，要是变了就给应用发 resize，咱们就把画面标记成要重画。再往后是 `Decoder` 把攒齐的序列倒出来，咱们逐条分流成按键和鼠标事件交给应用，有时钟的话，到点了也补一个 tick。poll 等的毫秒数是从三个候选醒来时刻里取最近算出来的：一个是 100 毫秒后的尺寸检查，一个是解码器的 50 毫秒过期线，有时钟的话还有一个是到点时刻。

倒完序列咱们要是手里没攒着字节，就把过期线放回无穷远的位置，免得每圈都白醒了一趟。

## 新增 panel.hpp 和替换 main.cpp

咱们把 `panel.hpp` 放在项目根目录，`main.cpp` 的邻居就是它：

```cpp
#pragma once
#include "app/loop.hpp"

struct Panel {
    unsigned count = 0;
    std::chrono::milliseconds interval() const { return {}; }
    bool update(const tui::Event& e, tui::Size) {
        if (e.text == "\r") ++count;
        return e.text != "q" && e.text != "Q";
    }
    tui::Canvas frame(tui::Size size) const {
        tui::Canvas c(size.cols, size.rows);
        c.put(0, 0, std::format("{}x{} Enter={} Q 退出", size.cols, size.rows, count));
        return c;
    }
};
```

`Panel` 只记一个回车的次数，Enter 在原始模式下交来的字节是 `\r`。`interval()` 交回的是 0（写成 `{}`），咱们这一课不要时钟。咱们在 `update` 里加计数，认出了 `q` 或者 `Q` 就交回 false 让程序退，Ctrl+C 的 `\x03` 轮不到应用管，`interact` 在里头就替咱们拦下了。`frame` 拿当前的尺寸建画布，咱们把尺寸和计数从左上角第一格起沿第一行写成一行文字，后面的格子连同下面的行都空着。后面的回放里您能看到，计数的数字正落在第一行第 13 列。画布的下标从 0 数起，这个数字占的正是下标 12。

咱们把 `main.cpp` 整个换掉：

```cpp
#include "panel.hpp"

int main() {
    Panel panel;
    return tui::interact(panel);
}
```

咱们在 `main` 里建好一个 `Panel`，然后咱们把面板整个交给 `interact` 去驱动，应用和循环就这么分了家。以后咱们想换个界面，写一个新的 View 换进 `interact` 就行，等待和重画的那套一个字都不用动。

## 实测

咱们在 `~/my-tui` 目录下构建：

```bash
cmake -S . -B build
cmake --build build --parallel 2
```

目标还是 CMake 里定好的那几个，咱们这回连旧目标一起重新编了一遍，摘两行给您看：

```text
[ 66%] Building CXX object CMakeFiles/text_test.dir/text_test.cpp.o
[100%] Built target tui
```

咱们接着跑测试：

```bash
ctest --test-dir build --output-on-failure
```

```text
100% tests passed out of 2
```

`Session::open` 进不了原始模式的话就报错退出。咱们把标准输入重定向到 `/dev/null` 再跑，让程序在非终端的环境下启动，这样就能看到咱们说的报错：

```bash
./build/tui </dev/null
```

```text
需要交互终端
```

您在自己的终端里不带参数直接跑，程序是能正常进交互界面的，下面伪终端回放演示的就是它。

笔者在 WSL2 里的 Arch Linux 上用 GCC 16.2.1 按 C++23 编译了程序，交互用的是伪终端。窗口一开始的尺寸是 88×26，按了两次回车，左上角的计数就从 0 加到了 2。接着笔者把窗口缩到了 60×12，又放大到了 92×28，画面重画了两次，左上角的计数一直是 2。咱们要看的正是接下来这一下：静置了 13 秒再按回车，计数就到了 3。程序要是把等待超时当成了输入结束，早就退出了。按了 `q` 退出后，终端的设置也恢复了原样。Windows Terminal 那边笔者没亲测。

::: warning 周期为零与尺寸检查
`interval()` 交回 0 的时候应用收不到 tick，咱们别把它读成系统从此不醒了：poll 的上限 100 毫秒还在，程序静置的时候也会定期醒来查尺寸。尺寸咱们一律靠主动查询来拿，这一课咱们不装 SIGWINCH，信号跟多线程和缓冲区搅在一起的时候很麻烦，在咱们这个课程规模里代价大于收益。
:::

## 动手试一把

您从[实验工程](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/README.md)导出选做题 CP08，改的是 `cp08-session/practice/user/lesson/main.cpp` 里的 `keep_running`。这回咱们让程序收到 Tick 或回车时继续等，按了 Ctrl+C 或者输入结束了才退出。您在 `cp08-session/practice` 里构建好练习后，跑 `ctest --test-dir build` 就能检查改得对不对了。想看每次的判断，您就跑 `./build/lesson --plain`，看四行的结果是不是依次为继续、继续、退出、退出。

课堂这边咱们另有一路扩展可以接着走，您注意它跟 CP08 不是一回事。您让 `Panel::interval()` 交回 `std::chrono::milliseconds(500)`，再在 `update` 里认出了 `Event::tick`，您就让计数自己往上走，静置的时候您看界面还在动，时钟在您手里就算接通了。您还可以把 `interact` 里的 `100ms` 改成 `1000ms`，再把窗口的边框拖一拖，您看看重绘迟钝了多少，这就是尺寸检查周期对操作手感的影响。

## 本课小结与下一步

这一课咱们把等待和查尺寸的循环提取进了 `app`：应用交 `interval`、`update`、`frame` 三样，`interact` 管 poll 等待、50 毫秒的解码器余量、100 毫秒的尺寸检查，还把等待超时跟输入结束分了家。不过画面仍然是当场画到终端上的，您想把它存下来看看，或者重定向到文件的话，还有麻烦等着咱们。下一课咱们[把一帧界面保存成纯文本](22-preview.md)，交互模式重定向了就直接报错，`--plain 32 3` 出的纯文本一帧就退，`--ansi` 留着序列供咱们预览。

咱们这一课的增量源码放在这里，就是 `app/loop.hpp`、`panel.hpp` 和换掉的 `main.cpp` 这几份，您想在自建工程里对照的话，就去翻[这一课的增量源码（`course/21` 目录）](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/tree/main/code/volumn_codes/vol8-labs/cpptui/course/21)。

## 参考

- [termios(3) — Linux man page](https://man7.org/linux/man-pages/man3/termios.3.html)
- [poll(2) — Linux man page](https://man7.org/linux/man-pages/man2/poll.2.html)
- [Xterm control sequences](https://invisible-island.net/xterm/ctlseqs/ctlseqs.html)
- [std::chrono::steady_clock — cppreference](https://en.cppreference.com/w/cpp/chrono/steady_clock)
