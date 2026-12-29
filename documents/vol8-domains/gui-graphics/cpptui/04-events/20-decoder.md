---
title: "20 · 分三次读到一个“中”字"
chapter: 4
order: 20
description: "一个“中”字能分三次读，按两次键也能一次读完。给解码器几段故意切开的输入，看看它在等什么，又该什么时候放弃等待。"
tags: [host, cpp-modern, intermediate, 实战]
difficulty: intermediate
platform: host
cpp_standard: [23]
prerequisites: ["19 · 退出程序后，谁来恢复终端？"]
related: ["21 · 鼠标点的是画布上哪一格？"]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 20 · 分三次读到一个“中”字

输入法刚刚给程序送了个「中」。按咱们[读一个字节](./18-input-mode.md)的写法，头一回读到 `E4`。这时候把它交给[前面写的 `decode`](../02-text/08-utf8.md)，您还记得会得到什么吗？

`U+FFFD`，替换字符。再把 `B8` 和 `AD` 分两次送进去，又得两个替换字符。怎么回事，明明三个字节都到了，一个也没丢呀！

问题在于，`base/utf8.hpp` 里的 `decode` 当时是拿来读一段现成文字的。交给它的字符串到这里就完了，当然可以说这个字没写全。如今从终端读数据，`read` 结束了，可输入还没结束。就算把缓冲区开大到能装下好几行字，[一次 `read`](https://man7.org/linux/man-pages/man2/read.2.html) 也不保证恰好停在一个字的末尾。

## 有的字节可以等，有的实在猜不着

`E4` 倒是好办，按 UTF-8 的编码方式，它后面还应该有两个 `10xxxxxx` 形状的续字节。先把它放着，收到 `B8` 继续等，等 `AD` 一到再交给 `decode`，这回它就认识了。

笔者给您换一个字节，十六进制的 `1B`。请问用户按了什么键？

答 Esc 没错。可我刚才要是按了上方向键呢？在 xterm 常用的普通光标键模式下，上方向键发来 `1B 5B 41`，也就是 `ESC [ A`。头一个字节既能独立成键，又可能只是个开头。您若坚持等下一个字节，读者按 Esc 想关掉弹窗，就得再敲一下别的键，它才肯关。

这可不是咱们一家遇到的麻烦。[ncurses 的 `wgetch` 手册](https://invisible-island.net/ncurses/man/curs_getch.3x.html)专门讲了辨认功能键时为什么要等一小会儿。等得短，传得慢的方向键容易被认成几个输入。等得久，单按 Esc 就显得迟钝。究竟等多久，笔者想让管理时间的代码去定，解码器只需要知道「还能再等等吗」。

## 读进来多少，拿出去多少

回到 `~/my-tui`。新文件和[会话](./19-session.md)的 `session.hpp` 放在一处，目录已经存在也可以执行：

```bash
mkdir -p terminal
```

在 `terminal/decoder.hpp` 里给解码器留一段跨越多次读取的存储 `bytes_`。每读到一批就 `push` 进去，每想取一项输入就 `pop` 一回。您留意一下，什么时候能从 `bytes_` 里删字节？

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

真正删字节的地方只有 `take(n)`。相反，`return {}` 一点也不动缓冲区，只告诉调用者这回没拿到东西。那是全读完了，还是剩半个字？问一声 `pending()` 就分得清。用 [C++17 的 `std::optional`](https://en.cppreference.com/w/cpp/header/optional.html) 表达暂时没有结果，调用者不用挑一个特殊的字符来表示等待。

请先读下面算 `need` 的部分。一个 UTF-8 码点（Unicode 给字符编的号）占一到四个字节。`E4` 落在三字节那一段。假如第二个字节来的是大写 `A`，现在只收到了两个，难道还要等第三个？不用了，`A` 的最高两位就不对。里头的 `while` 正是在看已有的后续字节是否都像续字节。只要有一个不像，就让 `decode` 处理眼前的输入。

前面写的 `decode` 在这里返回 `Rune{0xfffd, 1}`，表示开头那个字节无效，只用拿走一个。于是下一次 `pop` 还能把 `A` 完好地取出来。正常收到 `E4 B8 AD` 时，`rune.bytes` 是 3，`take` 一次取走三个。这一层到码点为止，您要把重音符号和前一个字母合起来显示，还是交给画布那边的 `next_glyph`。

## 方向键的 A 和我敲的 A

再往上看 `first == 27`，它就是十六进制的 `1B`。如果下一字节是 `[`，这两个字节组成控制序列引导符（CSI）。从下标 2 开始找，遇见 `@` 到 `~` 范围内的终止字节，连它一起取走。所以 `ESC [ A` 里的 `A` 归上方向键，后面再来一个 `A` 才是普通字母。要是中间遇到小于空格的控制字节，就先取出它前面那一段，留它给下一次 `pop`。

孤零零的 Esc 在 `expired` 为假时会等，变成真才肯交出来。请注意 `Decoder` 里连一只钟都没有。等接到[事件循环](./22-loop.md)里，由外面记下等到什么时候，到了时间再传 `true`。今天 `main.cpp` 直接替它做决定，省得您还得想办法把键盘敲得恰到好处。

把 `~/my-tui/main.cpp` 换成下面这段，不用真的打开会话。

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

笔者故意在一个很别扭的地方分了两次 `push`。第一份是 `ESC [`，第二份是 `A ESC`。一份输入只含前半段，下一份却同时装着前一个键的结尾和后一个键的全部。请您顺着最后那个 `if` 看，第一次要取走三个字节，第二次什么也不能取，第三次才轮到单独的 Esc。有一步走错就会返回 1。

## 两次「等待」之间隔了多久

在 `~/my-tui` 里用原来的配置编译，最后一条命令直接把准备好的字节交给解码器：

```bash
cmake -S . -B build
cmake --build build --parallel 2
ctest --test-dir build --output-on-failure
./build/tui
```

<details>
<summary>tui 的构建记录和原有测试的结果</summary>

```text
[ 33%] Building CXX object CMakeFiles/tui.dir/main.cpp.o
[ 66%] Built target tui
```

```text
100% tests passed out of 2
```

</details>

![解码器连续打印两次「等待」，第三次得到「中」，随后识别了 Up 和 Esc](../images/terminal/decoder.png)

您看，程序一口气就跑完了。「等待」是 `value_or` 选来打印的文字，表示此刻还取不出一个完整的码点，程序自己并没有停下来等。有了这个区别，以后即使手里剩半个汉字，界面也能腾出工夫去画下一帧。

::: warning 40 是放弃继续等待的门槛
这段代码先扫描已经收到的 CSI。找不到结尾，未超时且总长不足 40 字节才等，否则把现有的整段交出去。一次 `push` 就能超过 40 字节，所以它没有把序列硬截成 40 字节。它也没覆盖所有 xterm 模式，例如应用光标键模式下的 `ESC O A` 就不会合成一个上方向键。要对照[四个成品程序](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/tree/main/code/volumn_codes/vol8-labs/cpptui/ch10-showcase)时，请留意各自支持的按键和序列。
:::

您可以另建一个 `Decoder`，只放进 `"\xe4\xb8"`。普通 `pop()` 还在等，改成 `pop(true)` 会交出一个替换字符。现在问问 `pending()`，怎么还剩一个字节？回去看一下坏输入时 `rune.bytes` 是多少，您就知道再取一次会得到什么了。

再把主程序里 `"A\x1b"` 换成 `"A\x1b["`，重新构建运行。这回超时交出来的是 `ESC [`，所以原来检查单独 Esc 的地方会失败，看不到 `Up, Esc`。试完请改回来。

完整例子在 [`examples/lesson19.cpp`](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch04-events/examples/lesson19.cpp) 和 [`terminal/decoder.hpp`](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch04-events/terminal/decoder.hpp)。还有一种输入也从 `ESC [` 起头，末尾却跟了个 `M`，中间甚至有好几个数。那是[您刚才在窗口里点了一下鼠标](./21-mouse.md)。

## 参考

- [termios(3) — Linux man page](https://man7.org/linux/man-pages/man3/termios.3.html)
- [poll(2) — Linux man page](https://man7.org/linux/man-pages/man2/poll.2.html)
- [Xterm control sequences](https://invisible-island.net/xterm/ctlseqs/ctlseqs.html)
