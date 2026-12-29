---
title: "52 · 让不同系统把按键交给同一份界面代码"
chapter: 9
order: 52
description: "同一个下方向键，终端送来 ESC [ B，Windows 控制台还能报一次松开。咱们让两种输入都只把列表往下挪一行。"
tags: [host, cpp-modern, intermediate, 实战]
difficulty: intermediate
platform: host
cpp_standard: [23]
prerequisites: ["51 · 用伪终端检查退出后的屏幕和输入"]
related: ["53 · 把一次操作变成能反复运行的测试"]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 52 · 让不同系统把按键交给同一份界面代码

笔者给您出个主意，假如您想把 TinyScope 搬到 Windows 上，就在 `Scope::update` 里多加一个判断。原来认 `"\x1b[B"` 的地方，再认一个 `0x28`，咱们就能往下选中 MOSI 了。

要是您已经打开编辑器了，等一下，把 `0x28` 当成一个字节写进字符串，您知道按哪个键也能让光标往下走吗？

左括号 `(`。

您在 Linux 终端里敲 `printf '(' | od -An -tx1` 就能核对。那 `0x28` 从哪儿来的呢？微软的虚拟键码表里，`VK_DOWN` 确实是 `0x28`，`VK_UP` 则是 `0x26`。可人家说的是键盘事件里一个字段的值，咱们刚才却拿它去跟一段文字比了。<RefLink :id="1" preview="Windows 用虚拟键码标识按键，VK_DOWN 的数值是 0x28。" />

## 一次向下，程序可能收到几份东西？

在[前面用的终端](../04-events/20-decoder.md)里，光标键处于普通模式时，按下方向键 `↓`，程序可以读到 `Esc`、`[`、`B` 这三个字节。前两个合在一起是控制序列引入符的一种写法，英文缩写 CSI，所以您也会见到 `CSI B`。要是换成应用光标键模式，xterm 还可以送 `Esc O B`。您看，操作系统都没换，同一个键已经有两种写法了。<RefLink :id="2" preview="XTerm Control Sequences 的 Cursor Keys 表列出了普通模式和应用模式的不同前缀。" />

咱们再换一种读法。您在 Windows 上用 `ReadConsoleInputW` 从控制台读输入记录，碰到键盘事件，就能从 `KEY_EVENT_RECORD` 里取出 `wVirtualKeyCode`。还得顺手看一下旁边的 `bKeyDown`，它告诉您这是按下还是松开。手指按下、抬起，程序有机会见到两次 `0x28`。<RefLink :id="3" preview="KEY_EVENT_RECORD 分开保存按键方向、重复次数、虚拟键码和翻译后的字符。" />

如果两回都让列表往下走，刚刚还停在 SCK，手指一抬就到了 MISO。您分明只按了一次，中间的 MOSI 却让咱们给跳过去了。

笔者想让写列表的人少操心一点。咱们能不能约好，手里拿到字节串的人负责认字节串，拿到控制台记录的人负责认记录。等轮到列表，它只需要知道您想往上、往下，还是根本没打算挪动？

## 在哪儿把按键翻译成动作

请在 `~/my-tui/terminal` 下建一份 `keys.hpp`。这回不用改正在跑的仪表盘，咱们先把四行通道列表挪出来单独试。

```cpp
#pragma once
#include <string_view>

namespace tui {
enum class Arrow { up, down, other };

inline Arrow from_sequence(std::string_view s) {
    if (s == "\x1b[A") return Arrow::up;
    if (s == "\x1b[B") return Arrow::down;
    return Arrow::other;
}

inline Arrow from_virtual_key(unsigned key, bool pressed) {
    if (!pressed) return Arrow::other;
    if (key == 0x26) return Arrow::up;
    if (key == 0x28) return Arrow::down;
    return Arrow::other;
}

inline int select(int row, Arrow key) {
    if (key == Arrow::up) return (row + 3) % 4;
    if (key == Arrow::down) return (row + 1) % 4;
    return row;
}
}  // namespace tui
```

您从最下面的 `select` 往回读。第 0 行往上绕到第 3 行，末行往下绕回第 0 行。这里连 `Esc` 都没有了，可为什么还写着个 4 呢？

因为咱们只把**输入的表示方式**换掉了。列表有几行、能不能绕回去，仍然是写这个界面的人定的。要是把绕回去的逻辑也塞进 `from_virtual_key`，Windows 那一边就得知道您现在是在选通道，还是在[给配置器选芯片](../07-board/39-scrolling.md)。那边可有五块芯片呀。真要把这个头文件给几个程序共用，笔者会把 `select` 移到列表旁边，只留两个翻译函数给平台适配代码。

在带好几个控件的 GUI 里，换个焦点，按键的用处就变了。按 `↓` 时，焦点在通道列表，咱们想选下一行。焦点在一段多行文字里，您多半想把插入光标往下挪。两个控件认得同一个键，各自要做什么，却得等界面把事件送到它们手里才知道。您看 `Arrow::down` 这个名字，笔者就没敢给它取成「选中下一行」。

## 没有 Windows 电脑，也能把松手那一回补上

请在 `~/my-tui` 新建 `keys_test.cpp`。`a` 是终端送来一条完整序列以后的行号，`b` 从同一个位置出发，多走了一次松开按键的处理。

```cpp
#include "terminal/keys.hpp"
#include <iostream>

int main() {
    int a = tui::select(0, tui::from_sequence("\x1b[B"));
    int b = tui::select(0, tui::from_virtual_key(0x28, true));
    b = tui::select(b, tui::from_virtual_key(0x28, false));
    if (a != 1 || b != a) return 1;
    if (tui::select(0, tui::from_sequence("\x1b[A")) != 3) return 1;
    if (tui::select(0, tui::from_virtual_key(0x26, true)) != 3) return 1;
    std::cout << "CSI B and VK_DOWN: row " << a << '\n';
}
```

有一处笔者不愿意省，就是 `a != 1`。您要是只问 `b` 等不等于 `a`，把两个翻译函数都改成永远返回 `Arrow::other`，两边都没挪地方，这个比较照样能过。咱们知道 MOSI 在第 1 行，干脆把它也写进去。后面两句则从第 0 行往上走，专门查列表首尾相接的地方。

把这个小程序加到工程根目录的 `CMakeLists.txt` 末尾：

```cmake
add_executable(keys_test keys_test.cpp)
target_link_libraries(keys_test PRIVATE base)
```

```bash
cmake -S . -B build
cmake --build build --target keys_test
./build/keys_test
```

![按键适配测试在 Linux 终端里打印 CSI B and VK_DOWN: row 1，两种模拟输入都选到了下标 1](../images/terminal/keys.png)

现在请您临时注释掉 `from_virtual_key` 里过滤松开的那一行，重新构建并运行 `keys_test`。这回 `b` 在按下时到了 1，松手又挪到了 2，程序走不到打印的地方。紧接着敲 `echo $?`，就能用退出码 1 找到这处差别。记得把判断放回去，重新构建再跑一次。

## 再给它一个真的下方向键

您不妨拿刚才提到的 `"\x1bOB"` 换掉 `a` 那一行的 `"\x1b[B"`。这也是下方向键，咱们的小程序却认不出来。把它加进 `from_sequence`，单独跑这个测试就够了吗？

您再回去看一眼 `terminal/decoder.hpp` 的 `pop`。它发现 `Esc` 后面跟着 `[` 才会往后找这条序列的结尾。要是第二个字节是 `O`，眼下它先交回单独一个 `Esc`。后头的翻译函数写得再仔细，也等不到完整的 `Esc O B`。这就是为什么笔者把这里的实验留在了 `keys_test` 里，没直接宣布仪表盘已经能换系统运行了。试完请恢复原来的输入。

::: warning 松开可以忽略，按住不放呢？
Windows 的一份按键记录还带着 `wRepeatCount`。长按时，几次重复可能分开报告，也可能合在一份记录里。咱们只传了键码和按下标志，没验证长按时两种输入会走过相同的行数。要是您希望按住方向键连续滚动，得先决定重复次数在哪里展开。
:::

您可以把手头的 [keys.hpp](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch09-integration/terminal/keys.hpp) 和 [keys_test.cpp](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch09-integration/keys_test.cpp) 留在原地，再去翻成品的[终端适配代码](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/tree/main/code/volumn_codes/vol8-labs/cpptui/ch10-showcase/libs/terminal/src)。在 `windows.cpp` 里找 `ReadConsoleInputW`，再去 `decoder.cpp` 里找 `Key::kDown`，您能看到普通和应用光标键两种写法都列在那儿。前面的测试只模拟了输入记录中的两个字段，没在 Windows 控制台上运行这些代码。<RefLink :id="4" preview="微软的例子展示了如何从控制台输入缓冲区逐条读出记录，再按事件类型分发。" />

咱们既然能自己造一次松手，能不能把您在 TinyScope 里[按过的那几下也记下来](./53-replay.md)，往后每改一次界面，都让程序自己重按一遍？

<ReferenceCard title="参考资料">
  <ReferenceItem :id="1" author="Microsoft" title="Virtual-Key Codes" url="https://learn.microsoft.com/en-us/windows/win32/inputdev/virtual-key-codes" />
  <ReferenceItem :id="2" author="Thomas E. Dickey" title="XTerm Control Sequences" chapter="Cursor Keys" url="https://invisible-island.net/xterm/ctlseqs/ctlseqs.html" />
  <ReferenceItem :id="3" author="Microsoft" title="KEY_EVENT_RECORD structure" url="https://learn.microsoft.com/en-us/windows/console/key-event-record-str" />
  <ReferenceItem :id="4" author="Microsoft" title="Reading Input Buffer Events" url="https://learn.microsoft.com/en-us/windows/console/reading-input-buffer-events" />
</ReferenceCard>
