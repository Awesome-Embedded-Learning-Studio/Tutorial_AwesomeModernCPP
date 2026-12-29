---
title: "22 · 没人按键时，程序在做什么？"
chapter: 4
order: 22
description: "拖动窗口时一个键也没按，程序怎么知道该重画了？从半个方向键和一个回车计数器出发，给事件循环安排等待时间和处理次序。"
tags: [host, cpp-modern, intermediate, 实战]
difficulty: intermediate
platform: host
cpp_standard: [23]
prerequisites: ["21 · 鼠标点的是画布上哪一格？"]
related: ["23 · 把一帧界面保存成纯文本"]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 22 · 没人按键时，程序在做什么？

上回咱们[拿鼠标在终端里画加号](./21-mouse.md)。笔者想在左上角再添一行字，告诉您这个窗口有多少列、多少行。窗口拉宽一点，这行字里的数字也跟着变。您觉得把查尺寸的代码放在哪儿合适？

放在 `read(0, &byte, 1)` 后面？麻烦您把手从键盘上拿开，只拖动终端窗口的外框。您拖的是窗口，没在终端的文字区里画加号，谁给这个 `read` 送一个字节呢？

那放到 `read` 前面？头一回确实能画对，只可惜下一回还是得等您按键。

还有位老朋友也在等。[解码器](./20-decoder.md)手里攥着一个 `1B`，本想给方向键后面那几个字节留点时间。要是下一次 `read` 一直不回来，单独按下的 Esc 也就一直交不出去。

## 不等了，挨个问一遍行不行？

行啊。把 [poll](https://man7.org/linux/man-pages/man2/poll.2.html) 的超时设成 0，有没有输入马上就能知道。可假如您把窗口搁在一边去吃饭了，这个循环还得不停地问，键盘有没有动静，窗口变了没有，时间到了没有。明明没事做，处理器也闲不下来。

笔者想偷点懒。假设再过 100 毫秒该查一次窗口，解码器还有 30 毫秒就不肯再等了，而仪表盘要到 200 毫秒以后才取下一份读数。现在您敢放心等多久？

就等最近的那件事，给 `poll` 填 30。要是第 5 毫秒键盘就有了输入，`poll` 可以提前回来。倘若一直没人按键，等到超时回来，手头恰好还有那个 Esc 要处理。换成固定睡 30 毫秒，您中途按下的键也得等睡完，这就是笔者在这里选 `poll` 的原因。

## 窗口刚变窄，按键也到了

一个回车键到了，通知面板给计数加一。窗口的大小变了，也通知面板。以后采样时间到了，还是通知它。像这样把发生的事情当成**事件**，由一段反复运行的代码等候，再交给关心它的对象处理，这段代码就是**事件循环**。您要是写过 Qt 程序，可能见过入口末尾的 `exec()`。[Qt 的事件循环](https://doc.qt.io/qt-6/qeventloop.html#exec)会接收窗口系统送来的事件，分给应用里的控件。这里暂时只有一块面板，倒省了找控件的麻烦。

不过要是一次醒来发现窗口缩了，回车也按了，时钟也到了，您打算画几次？请让下面的演示保持暂停，把这几件事放在同一轮里，逐步往下走。每走一步看两处，面板里记的数和画面上写的数。它们从哪一步起不一样了？

<CppTuiLoop />

笔者让尺寸变化先送到，免得后面的输入还拿旧尺寸算位置。处理完能取出来的输入，再看看时钟还要不要走。每回都允许面板改自己的状态，等下一轮开始才请它画一次。于是您能看见计数已经加了，画面还没来得及变。这个演示把分派和绘图放慢了给您看，没在浏览器里模拟 Linux 的 `poll` 计时。

## 先让应用认得收到的是什么

在 `~/my-tui` 里建一个目录。之前写的 `terminal`、`base` 和 CMake 目标都留着，往后每换一个界面，下面这段等输入的代码都能接着用。

```bash
mkdir -p app
```

新建 `app/loop.hpp`。下面两段代码依次写进这一个文件，前一段还没合上 `namespace tui`。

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

`screen()` 用 [TIOCGWINSZ](https://man7.org/linux/man-pages/man2/TIOCGWINSZ.2const.html) 向标准输出所在的终端问大小。还记得画布不收 0 列，也不收 513 列吧？所以读到的行列数要限制在 1 到 512 之间，查询失败就退到最小的 1×1。`Size` 像 `Cell` 一样用了默认比较，宽高有一个变了就能发现。

您可能注意到了，`Event` 里明明有 `resize`，怎么没有行列数？因为处理按键和鼠标的时候同样需要窗口大小，笔者干脆把 `Size` 单独作为 `update` 的第二个参数。事件本身看 `kind`，按键用 `text` 带着刚解出的字节，鼠标用 `mouse` 带动作和位置。时钟到点（`tick`）只需要报个到。

下面是 `app/loop.hpp` 的后半段。代码有点长，您不妨顺着一个孤零零的 Esc 看，第一次 `read` 读到它，第二次 `poll` 等到超时，它是哪一回才送到 `view.update` 的？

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

## 把 Esc 留给下一轮

假设应用没有申请时钟，`read` 这次只拿到 `1B`。它一进 `decoder`，`expire` 就定在从现在起 50 毫秒以后。只要时间还没到，`pop(false)` 见到单独的 Esc 会让它留在缓冲区里。`pending()` 为真，所以循环末尾不会把 `expire` 改回 `time_point::max()`。

再转一圈，`wake` 从现在起 100 毫秒和刚才的 `expire` 里选较早的。计时用 [C++11 的 `steady_clock`](https://en.cppreference.com/w/cpp/chrono/steady_clock.html)，只关心间隔，不用管桌面上的钟有没有被人拨过。`poll` 收的是整数毫秒，剩下不到一毫秒的部分用 [C++17 的 `chrono::ceil`](https://en.cppreference.com/w/cpp/chrono/duration/ceil.html) 往上取整。已经到点就传 0，别给它负数，负数会让 `poll` 一直等下去。

这回没有别的输入，`poll` 超时返回 0。您往下面找，程序跳过了 `read`，照旧问尺寸，然后才轮到 `pop(true)` 交出 Esc。缓冲区空了，`expire` 放回最远的时刻，下次就不用再为它醒来。假如中途读到了 `[A`，等候时间会从这批新字节到达时重新算，完整的上方向键却可以立刻交出，根本用不着等满 50 毫秒。

::: warning 两个 0 走的是不同的路
`poll` 返回 0 是等待超时，程序还要继续。如果 `poll` 报告描述符有动静，接着 `read` 返回了 0，这版程序就按输入结束退出。`poll` 返回正数也可能是挂断或出错，示例只等一个描述符，直接尝试读，没有逐项检查 `revents`。`poll` 受信号中断会重来，别的等待错误和读取错误则返回 1。
:::

## 敲两次回车，能不能只画一次？

您在同一批输入里给它两个回车。`while` 会取两次，`view.update` 也就执行两次。可它们都只把 `dirty` 设成 `true`。这个标记表示「下次有必要重新看看画面」，一直到下一轮循环开头，`view.frame` 才能看到加过两次的计数。若两次输入分属不同轮次，中间那幅画面就有机会显示出来。

这里其实有两处能省工夫。窗口大小没变，又没有事件送给应用，`dirty` 为假，连画布都不用建。要是按了一个应用根本不关心的键，循环照样把 `dirty` 设为真，应用也照样交回一张画布。好在[渲染器](../03-canvas/15-delta.md)还有上一帧，逐格一比，仍有可能一个字节也不写。

时钟排在输入后面还有个好处。比方说您刚按下暂停，`view.interval()` 已经从正数变成 0，末尾那句 `period == view.interval()` 就不成立，不会按旧周期再多走一次。若周期没变而时间已到，只交一个 `tick`，处理完再从当时起算下次的 `due`。绘图慢了，这里不会把错过的每一拍补回来。要按真实经过的时间算位移，光数 `tick` 就不够了。

## 现在轮到写界面的人了

在工程根目录，也就是 `main.cpp` 旁边新建 `panel.hpp`。这个小面板只关心您敲了几次回车，笔者总算不用在里面写一遍 `poll` 了。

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

这个面板的 `interval()` 返回零毫秒，暂时不需要 `tick`。原始模式下这里用 `\r` 认回车。`update` 只改 `count`，等到 `frame` 拿着窗口尺寸重新画，才把数字写在第一行。您可以拿 `88x26 Enter=0` 数一数，那个 0 就在从左数第 13 列，画布下标是 12。换成个位数的行数，数字还在不在那一列？

`update` 返回 `false` 表示想退出。请您回头找一找，循环在分派按键、鼠标和时钟事件时都查了返回值，唯独 `resize` 那里没查，所以这版不能靠处理尺寸事件退出。`Ctrl+C` 对应的 `\x03` 更早就由循环认了，根本没交给面板。把 `main.cpp` 换成下面几行：

```cpp
#include "panel.hpp"

int main() {
    Panel panel;
    return tui::interact(panel);
}
```

还记得开头讨论把 `read` 放在界面的哪儿吗？现在您看 `main`，它把面板交给 `interact` 之后就一直等着返回。往后换成波形图，只要新界面也能告诉循环多久提醒一次、事件来了怎么处理、要画的时候给它什么画布，同一份循环就能接着用。

## 晾它十三秒

在 `~/my-tui` 里编译：

```bash
cmake -S . -B build
cmake --build build --parallel 2
ctest --test-dir build --output-on-failure
```

<details>
<summary>面板构建完成，原来的两项测试仍能通过</summary>

```text
[ 66%] Building CXX object CMakeFiles/text_test.dir/text_test.cpp.o
[100%] Built target tui
```

```text
100% tests passed out of 2
```

</details>

试一次进不了会话的情形，标准输入换成 `/dev/null`，`Session::open` 读不到终端属性：

```bash
./build/tui </dev/null
```

```text
需要交互终端
```

现在把重定向去掉，运行 `./build/tui`。笔者把窗口缩到 36 列、4 行，连按两次回车。您试的时候也可以先在命令行里敲 `stty size`，不动窗口再启动面板。留意一下，`stty` 是先报行数还是先报列数？

![36 列 4 行的交互窗口，连按两次回车后面板显示 36x4 Enter=2 Q 退出](../images/terminal/event-loop.png)

再换个尺寸，这回在伪终端里回放。您不必把窗口拖到一模一样的大小。

起初窗口是 88×26，敲两次回车，计数从 0 变成 2。缩到 60×12，再放大到 92×28，尺寸改了两回，计数一直是 2。接下来有整整 13 秒没给它一个字节。等再敲一下回车，计数到了 3。要是把前面的 `poll` 超时也当成了输入结束，您这最后一下回车，接到它的就该是 shell 了。按 `q` 退出，终端设置恢复。

您可以把 `interact` 里的 `100ms` 暂时换成 `1000ms`。重新编译运行，别按键，拖动窗口，看看多久才跟上。再一边按回车一边拖，为什么反倒跟得勤了？每次 `poll` 因输入回来也会查尺寸。这里的 100 毫秒只是单次请求等待的上限，调度、处理输入和绘图都要时间，没人保证每隔 100 毫秒准时查到一次。Linux 还会在窗口尺寸改变时通知前台进程组（`SIGWINCH`），笔者为了少引入信号处理，选了主动查询，代价就是空闲时也得定期醒来。

改回 `100ms`，再把 `Panel::interval()` 的返回值换成 `std::chrono::milliseconds(500)`，在 `update` 里补上 `if (e.kind == tui::Event::tick) ++count;`。这回您不用按回车，数字也会自己走了。试完请恢复原来的 `Panel`，接下来还要拿初值为 0 的画面[存一份纯文本](./23-preview.md)。

参考工程把完整的循环放在 [`app/loop.hpp`](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch04-events/app/loop.hpp)，面板和入口分别在 [`panel.hpp`](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch04-events/panel.hpp) 和 [`examples/lesson21.cpp`](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch04-events/examples/lesson21.cpp)。

## 参考

- [termios(3) — Linux man page](https://man7.org/linux/man-pages/man3/termios.3.html)
- [poll(2) — Linux man page](https://man7.org/linux/man-pages/man2/poll.2.html)
- [Xterm control sequences](https://invisible-island.net/xterm/ctlseqs/ctlseqs.html)
- [std::chrono::steady_clock — cppreference](https://en.cppreference.com/w/cpp/chrono/steady_clock)
