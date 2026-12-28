---
title: "分三次读到一个“中”字"
chapter: 4
order: 19
description: "CppTUI 第 19 课：写一个跨读取的解码器，把分三次到达的 UTF-8 字节攒成“中”，再用短超时区分单独的 Esc 和方向键序列。"
tags: [host, cpp-modern, intermediate, 实战]
difficulty: intermediate
platform: host
cpp_standard: [23]
prerequisites: ["退出程序后，谁来恢复终端？"]
related: ["鼠标点的是画布上哪一格？"]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 分三次读到一个“中”字

[上一课咱们恢复了终端](18-session.md)，把会话装进了对象，程序进原始模式以后能一个字节一个字节地收到按键了。这一课解决随之而来的新麻烦：咱们敲下一个“中”，终端送来的是 `E4 B8 AD` 三个字节，而一次读取可能只收到头一个。咱们按一下方向键，终端送来的是 `Esc [ A` 三个字节，这里咱们拿上方向键作样例，别的方向键只是结尾字符不一样。可咱们单独按 Esc 时，送来的又只有 `1b` 一个字节。咱们光看手里这几个字节，判断不出它们自己是不是完整的键，所以需要一个跨读取的缓冲区，攒到能确认了再往外交，攒不齐咱们就等着。这一课咱们就写这个解码器。

## 为什么需要这个抽象

第 7 课咱们在 `base/utf8.hpp` 里写过 `tui::decode`，它接收的是一段字节，给咱们返回 `Rune{value, bytes}`，其中的 `value` 是码点，白话讲就是一个字符在 Unicode 表里的编号，而 `bytes` 是这段字节实际占了几个字节。而 UTF-8 把一个码点装进一到四个字节，“中”占的正是三个。不过 `decode` 有个前提，咱们喂给它的字节得是完整的，咱们喂半个字进去，它报出来的也只是坏字符。可终端是不管这套的，它想把发来的三个字节分成几次送到咱们手里。所以咱们得自己留着没交完的尾巴，等下一批字节到了再试。方向键那边是另一个局面：`Esc [` 开头的序列叫 CSI（Control Sequence Introducer），方向键、改颜色这类指令用的都是它，序列的末尾落在一个字符上，落在 `A` 上就代表方向键里的上。麻烦在于这串的头一个字节，跟咱们单独按 Esc 时送来的一模一样，咱们没法只凭它判断，所以得靠一个短超时来区分。等了一小会儿还没等到后续，咱们就把手里的字节当成单独的 Esc，而这一小段时间就是咱们说的超时。

## 新增 terminal/decoder.hpp

这一课咱们还在 `~/my-tui` 里动手，第 18 课新增的 `session.hpp`、既有的两个测试（第 7 课的 `status_test` 与第 10 课的 `text_test`）和 CMake 目标咱们都留着不动，主程序目标还是原来的 `tui`。头文件咱们照旧放进子目录：

```bash
mkdir -p terminal
```

咱们把 `terminal/decoder.hpp` 的全文写在下面：

```cpp
#pragma once
#include "../base/utf8.hpp"
#include <optional>
#include <string>

namespace tui {
class Decoder {
    std::string bytes_;

public:
    void push(std::string_view input) { bytes_.append(input); }
    bool pending() const { return !bytes_.empty(); }

    std::optional<std::string> pop(bool expired = false) {
        if (bytes_.empty()) return {};
        auto take = [&](std::size_t n) {
            auto part = bytes_.substr(0, n);
            bytes_.erase(0, n);
            return part;
        };
        auto first = static_cast<unsigned char>(bytes_[0]);
        if (first == 27) {
            if (bytes_.size() == 1 && !expired) return {};
            if (bytes_.size() > 1 && bytes_[1] == '[') {
                for (std::size_t i = 2; i < bytes_.size(); ++i) {
                    if (bytes_[i] < ' ') return take(i);
                    if (bytes_[i] >= '@' && bytes_[i] <= '~') return take(i + 1);
                }
                if (!expired && bytes_.size() < 40) return {};
                return take(bytes_.size());
            }
            return take(1);
        }
        std::size_t need = first < 0xc2 || first > 0xf4 ? 1
                           : first < 0xe0               ? 2
                           : first < 0xf0               ? 3
                                                        : 4;
        if (bytes_.size() < need && !expired) {
            std::size_t i = 1;
            while (i < bytes_.size() && (bytes_[i] & 0xc0) == 0x80) ++i;
            if (i == bytes_.size()) return {};
        }
        auto rune = decode(bytes_);
        auto part = take(rune.bytes);
        return rune.value == 0xfffd ? "\ufffd" : part;
    }
};
}  // namespace tui
```

咱们逐段看。`bytes_` 就是那个跨读取的缓冲区，咱们用 `push` 把每次读到的字节追加进去，`pending` 则报告还有没有没交完的存货。`pop` 的参数 `expired` 表示“等够了没有”。默认的 false 意思是后头可能还有字节在路上，交不出完整的东西咱们就返回空。true 意思是咱们已经等过超时那段，手里有什么就按现状交什么。

咱们接着看 `first == 27` 管的这些 Esc 开头字节。手里的字节只有 `1b` 一个、又没超时的话，咱们就返回空，等后续的字节来了再说，这是方向键和 Esc 共用前缀付出的代价，而只有超时能裁决。第二个字节是 `[` 咱们就往 CSI 走，从第三个字节起咱们开始扫描，落在 `@` 到 `~` 之间的是结尾字符，咱们把整条序列交出去。遇到的是比空格还小的控制字节，说明序列断了，咱们交到它前面的部分，断掉的字节留给下一轮。要是扫到了头也没有结尾，没超时且不到 40 字节咱们就接着等，超时了就把攒的全部交出，别让一条坏序列把咱们的缓冲区撑死。孤零零的 Esc 走到 `return take(1)`，咱们把它当一个键交出。

剩下的半管是普通字符，咱们用头一个字节落在哪个区间，来算出这个码点要占的字节数。攒的字节不够时还有一步：咱们要检查后头是不是都是 `10xxxxxx` 形状的续字节，要是头一个字节后面跟的不是续字节的形状，等下去也是等不齐的，咱们不如立刻交出去。要是省了这步、攒不够就一律返回空，咱们喂进一条坏序列之后，后面的字就得一直等到超时才走得动。所以咱们改成确认后续还像续字节才等。最后这一步是交给 `decode` 裁决的，咱们按 `rune.bytes` 取走，坏码点交出的是替换字符 `U+FFFD`，屏幕上显示的多半是个问号方块，具体长什么样得看您的字体，而坏字节也被消费掉了，后面的字不受堵。

## 等待和超时什么时候发生

咱们要注意，这个类自己是不计时的，它只认 `expired` 告诉它的现状。真正跑起来的时候，主循环用带超时的等待（比如 `poll(2)`）守着终端：有字节咱们就 `push` 进去再 `pop`，`poll` 超时的时候返回 0，说明这一小段时间没有新字节到了，那一刻咱们才调 `pop(true)`，把 Esc 或者坏序列按手里的现状交出。本课的 `main.cpp` 不接终端，咱们拿手工喂字节把两条路都走一遍，循环里的计时怎么写，咱们留到接事件循环的课再写。

## 替换 main.cpp

```cpp
#include "terminal/decoder.hpp"
#include <iostream>

int main() {
    tui::Decoder input;
    for (auto part : {"\xe4", "\xb8", "\xad"}) {
        input.push(part);
        std::cout << input.pop().value_or("等待") << '\n';
    }
    input.push("\x1b[");
    if (input.pop()) return 1;
    input.push("A\x1b");
    if (input.pop() != "\x1b[A" || input.pop() || input.pop(true) != "\x1b") return 1;
    std::cout << "Up, Esc\n";
}
```

前半段咱们把“中”的三个字节一次喂一个，头两次 `pop` 交出的都是空，程序也就打出了等待两个字，第三次才交出咱们要的“中”。后半段咱们验的是 Esc 开头的那段逻辑：咱们只喂 `Esc [` 的时候交不出，咱们补上 `A` 之后，`pop` 交出的才是整条 `\x1b[A`，末尾的那个孤字节要走 `pop(true)` 才肯交出 `\x1b`，咱们正好把没超时就等、超时了按现状交的两条路都断言到了。哪条断言不成立的话，程序就用非零的退出码报出来。

## 实测

构建之前咱们确认一下还在 `~/my-tui` 目录里，然后咱们构建：

```bash
cmake -S . -B build
```

```bash
cmake --build build --parallel 2
```

旧的几个目标照常编译，咱们从日志里摘两行（配置和其余目标的行就略过了）：

```text
[ 33%] Building CXX object CMakeFiles/tui.dir/main.cpp.o
[ 66%] Built target tui
```

构建过了，咱们再跑测试：

```bash
ctest --test-dir build --output-on-failure
```

```text
100% tests passed out of 2
```

测试绿了，咱们接着跑主程序：

```bash
./build/tui
```

```text
等待
等待
中
Up, Esc
```

四行输出跟咱们前面的推演一一对应，旧测试也照旧通过了。这个主程序是单独调用 `Decoder` 的离线测试，所以它不接终端，按键怎么分包的那部分，咱们是拿手工喂进来的字节一个一个验过去的。

::: warning 这个解码器的边界
CSI 这部分咱们只认最常见的形状，序列的开头是 `Esc [`，结尾落在 `@` 到 `~` 之间的字符上，长度到了 40 字节就封顶。xterm 还有别的引子和更长的序列，遇到的时候它会按超时整条交出，咱们当普通输入处理，方向键是不受影响的，那类键本课就不单独支持了。课上咱们只演示了上键，GitHub 上的[参考工程](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/tree/main/code/volumn_codes/vol8-labs/cpptui/ch10-showcase)里有四个成品程序，咱们课上跟着写的是它们的教学精简版，成品里上、下、左、右四个方向键的按键处理跟这里的课程版有差异，您往成品走的时候记得对一对。
:::

## 动手试一把

请您再试一次不完整的输入：把半个“中”的字节（也就是 `"\xe4\xb8"`）喂了进去，再调 `pop(true)` 的时候，看看它交出来的是什么。答案是它交出的是替换字符 `U+FFFD`，屏幕上显示的多半是个问号方块，具体长什么样得看您的字体。这正说明咱们的输入框要等齐一个码点再收，咱们宁可在解码器里多等一轮，也别把半个字放进咱们的文本里。您还可以把 `"A\x1b"` 改成 `"A\x1b["` 再跑一遍，看看没超时的 `pop` 对攒着的半个序列怎么处理。

## 本课小结与下一步

本课咱们给按键装上了解码器：普通字符是攒齐一个码点才交一个，Esc 开头的序列靠结尾字符裁边界，分不清的就交给超时，坏掉的字节换成替换字符 `U+FFFD`，后面的字不再被堵住。不过方向键和 Esc 前缀重叠，也把按键到底从哪来的问题暴露得更清楚了，咱们看到终端送来的本就是字节流，鼠标点击送来的也是一样的。下一课咱们解码鼠标报告，把点击时收到的坐标逐个换算成画布上的格子，离线对照里打印换算后的两个画布坐标 `0,0` 与 `87,25`，您在画布上交互的时候，咱们就在对应格子上画一个加号。

本课源码咱们也放出来，跟着敲的时候可以对照：

本课源码：[`examples/lesson19.cpp`](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch04-events/examples/lesson19.cpp)、[`terminal/decoder.hpp`](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch04-events/terminal/decoder.hpp)。

## 参考

- [termios(3) — Linux man page](https://man7.org/linux/man-pages/man3/termios.3.html)
- [poll(2) — Linux man page](https://man7.org/linux/man-pages/man2/poll.2.html)
- [Xterm control sequences](https://invisible-island.net/xterm/ctlseqs/ctlseqs.html)
