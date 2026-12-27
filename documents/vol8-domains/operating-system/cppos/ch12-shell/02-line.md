---
title: "敲错了一个字母，能退回去吗？"
description: "在 Ubuntu 上逐个字节试写行编辑器，把退格、回车换行和整行过长的处理放进 Line，跟原来的 Command 配合。"
chapter: 12
order: 2
tags: [host, cpp-modern, beginner, 实战]
difficulty: beginner
platform: host
cpp_standard: [23]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 敲错了一个字母，能退回去吗？

笔者本来想敲 `hello`，敲着敲着却敲成了 `hex`。您平常在终端里敲错了字，大概已经按了一次退格，接着把 `llo` 补上了。可咱们[上回写的 Read](./01-read.md) 每次只交回来一个字节。等您读到退格的时候，前面那个 `x` 早就读过去了，咱们上哪儿去找它呢？

咱们得找个地方把敲进去的字存起来。只要您还没按回车，咱们就能接着往后写，也能退回去改掉刚才的错字。等您真的按了回车，咱们才把整行交给上回写 `write` 时用过的 `Command` 去分出名字和参数。

您看光标往回挪了一格，能看出终端送来的退格是哪个数吗？按一下回车又能收到几个字节呢？笔者打算在 Ubuntu 里给编辑器喂一串咱们自己选的字节，让它每读完一个就告诉咱们准备干什么。

## 咱们给一行字留多长的地方？

请您回到 `mine`，上回用 `K` 做实验的 `one-key` 副本就留在原处。咱们只用 Ubuntu 上的 C++23 编译器就能试行编辑，连 QEMU 都不用开了。

```bash
cd ~/cppos-lab/mine
export PATH="/usr/lib/llvm-20/bin:$PATH"
export CPPOS_RV64_CXX_HEADERS="$HOME/cppos-lab/toolchain/usr/riscv64-elf/include/c++/16.2.0"
nano user/runtime/line_config.h
```

您看 `namespace shell` 里已经有 `kNameLimit` 和 `kArgsLimit` 了。咱们在它们下面添两行，把命令名和参数之间的一个空格也算上。原来的头文件都保留，您改完对照一下整个命名空间。

```cpp
namespace shell {
inline constexpr size_t kNameLimit = fs::kNameSize - 1;
inline constexpr size_t kArgsLimit = process::kArgumentSize - 1;
inline constexpr size_t kLineLimit = kNameLimit + 1 + kArgsLimit;
inline constexpr char   kDelete    = '\x7f';
}
```

请您打开 `kernel/fs/fs_config.h`，记下 `kNameSize` 的值，咱们给名字留了 16 个字节。您再到 `kernel/process/process_config.h` 里找 `kArgumentSize`，咱们给参数留了 128 个字节。两边都得给字符串末尾的零让出一个位置，所以名字能占 15 个字节，而参数能占 127 个字节。加上中间的一个空格，咱们就按 143 个字节来收一行。

要是您喜欢在名字前面多敲几个空格呢？分名字的时候咱们会跳过去，可眼下还得实实在在地读进来。要是名字和参数都用到了上限，您在开头只多敲一个空格就超长了。那整行够短就一定没问题吗？您不妨连敲十六个字母就按回车。才用了十六个字节，可中间没有分隔用的空格，光名字就比上限长了一个字节。

笔者把名字过长和整行过长分开处理，因为按回车之前您还来得及把十六个字母退成十五个。可要是整行都装不下了，后面的字就已经丢了。咱们宁可等您按了回车再请您重输，也不能让刚好存下来的半截碰巧凑成一条能执行的命令。

## 收到退格，谁管数组，谁管光标？

请您打开 `user/runtime/line.hpp`，在原来包含 `<stddef.h>` 的地方往下加一句 `#include <stdint.h>`。上一站写的 `Command` 原样留下，咱们在它的 `};` 后面添个枚举。

```cpp
enum class Edit : uint8_t {
    kNone,
    kEcho,
    kErase,
    kReady,
    kOverflow,
};
```

拿咱们刚才敲错的 `hex` 来试。您按一次退格，数组里要留下的就只有 `he`，可屏幕上的 `x` 还在。笔者要是让编辑器直接调 `Write` 去擦掉它，等会儿咱们在 Ubuntu 里试这个类，就得替它准备一个能用的系统调用。这里让编辑器回个 `kErase` 就够了。它已经从这一行里退掉了一个字，至于屏幕上的字怎么擦，放到写提示符的时候再做。

您往数组里添了一个能显示的字，编辑器就用 `kEcho` 请外面的程序原样显示它。可要是您在空行上按退格呢？数组里已经没有能退的字了，您也不希望光标退到 `cppos>` 里面去，所以编辑器只回 `kNone`。等到了行尾，咱们才用 `kReady` 表示有一行可以取了，或者用 `kOverflow` 告诉外面的程序整行都作废了。

下面就是咱们要接在枚举后面的整个类。您可以从末尾的 `private` 往上读。除了装字的数组，还有哪些值是下回调 `push` 时要用的？

```cpp
class Line {
public:
    Edit push(char byte) {
        const bool kSkip = after_cr_ && byte == '\n';
        after_cr_        = byte == '\r';
        if (kSkip) {
            return Edit::kNone;
        }
        if (byte == '\r' || byte == '\n') {
            const Edit kResult = overflow_ ? Edit::kOverflow : Edit::kReady;
            text_[size_]       = '\0';
            size_              = 0;
            overflow_          = false;
            return kResult;
        }
        if (overflow_) {
            return Edit::kNone;
        }
        if ((byte == '\b' || byte == shell::kDelete) && size_ > 0) {
            --size_;
            return Edit::kErase;
        }
        if (byte < ' ' || byte > '~') {
            return Edit::kNone;
        }
        if (size_ == shell::kLineLimit) {
            overflow_ = true;
            return Edit::kNone;
        }
        text_[size_++] = byte;
        return Edit::kEcho;
    }

    [[nodiscard]] const char* text() const { return text_; }

private:
    char   text_[shell::kLineLimit + 1]{};
    size_t size_     = 0;
    bool   overflow_ = false;
    bool   after_cr_ = false;
};
```

咱们照着开头的例子走一遍。敲完 `hex` 的时候，`size_` 已经到了 3，数组里从下标 0 开始放了 `h`、`e` 和 `x`。这时无论您送来的是 `\b` 还是 `0x7f`，咱们都能从大于零的 `size_` 里减掉一。可您再往下找，哪一句把原来的 `x` 清成了零？

咱们根本没动数组里的 `x`。现在记下的长度是 2，所以您接着敲的 `l` 正好写到下标 2 去，把 `x` 盖掉了。要是您退了一次就按回车，咱们就会在下标 2 补一个 `\0`。这样 `Command` 读到 `he` 就到头了，后面还留着什么都无关紧要。

空行上按退格又怎么走？请您把 `size_` 代成零试试。减一的条件不成立，而 `\b` 比空格小，`0x7f` 又超出了 `~`，所以两者都在检查可打印字符时返回 `kNone`。除了单独处理的退格、回车和换行，咱们只收从空格到 `~` 的可打印 ASCII 字节。您以后想支持中文，就不能把删除一个字简单地写成减一个字节了。<RefLink :id="1" preview="C++23 的字符转义写法，可对照退格、回车、换行和十六进制转义。" />

## 按了一次回车，怎么收到了两回行尾？

请您再看 `push` 的开头。这里的 `\r` 是回车（CR），`\n` 就是咱们平常用的换行（LF）。您的终端可能只送一个 `\r`，脚本送来的可能只有一个 `\n`，还有把两个字节连在一起送的 `\r\n`（CRLF）。无论收到的是哪一种，咱们都只想交出去一行。

要是笔者每逢 `\r` 就等下一个字节来配对，碰上只送一个 `\r` 的终端可就麻烦了。您敲完 `hello` 按了回车，接着当然要等结果，咱们却在等您再敲一个字。两边谁都不肯动了。所以见到 `\r` 当场就得交出这一行，只把刚刚见过回车的事记下来。

请您顺着 `\r\n\n` 走一遍。咱们收到 `\r` 就把 `after_cr_` 改成 `true`，当场把 `kReady` 交给了调用者。紧接着的 `\n` 进来时，`kSkip` 用的还是上一次留下的 `true`，所以这个换行得略过。不过您再往下读，返回以前咱们已经把 `after_cr_` 改成了 `false`。再来一个 `\n` 就要交出新的空行了。

要是您把头两句颠倒，刚收到的 `\n` 和 `\r` 当然不相等，上回留下的 `true` 马上就没了。这么一来终端每送一回 CRLF，咱们就会多交出一个空行。以后您写命令循环时得一直用同一个 `Line`。如果您每交一行就重新造一个对象，刚才记下来的 `after_cr_` 也跟着没了。

## 让 Ubuntu 替咱们敲几个不好敲的字节

请您在 `~/cppos-lab/lab/` 里新建 `edit-line.cpp`。下面的 `std::printf` 和 `std::string_view` 咱们只在 Ubuntu 上用，别把这个小程序放进给 RISC-V 编译的清单里。

```bash
cd ~/cppos-lab/lab
nano edit-line.cpp
```

```cpp
#include "user/runtime/line.hpp"
#include <cstdio>
#include <string_view>

int main() {
    Line line;
    for (char byte : std::string_view{"hex\bllo\r\n\nx\x7fZ\n"}) {
        switch (line.push(byte)) {
        case Edit::kEcho: std::printf("echo %c\n", byte); break;
        case Edit::kErase: std::puts("erase"); break;
        case Edit::kNone: std::puts("ignore"); break;
        case Edit::kReady: std::printf("ready [%s]\n", line.text()); break;
        case Edit::kOverflow: std::puts("overflow"); break;
        }
    }
}
```

```bash
clang++ -std=c++23 -I../mine edit-line.cpp -o edit-line
./edit-line
```

```text
echo h
echo e
echo x
erase
echo l
echo l
echo o
ready [hello]
ignore
ready []
echo x
erase
echo Z
ready [Z]
```

笔者最想请您看的是 `ready [hello]` 下边的 `ignore`。回车已经把行交出去了，跟过来的换行只打印了 `ignore`，再来一个换行咱们才看见 `ready []`。末尾的 `x` 后面跟着的是 `\x7f`，它跟开头的 `\b` 一样，都让咱们退掉了一个字。

::: warning
请您等 `kReady` 回来再取 `text()`，在下一次调用 `push` 之前就把它的内容用完。咱们把 `size_` 清零是为了下次从头写，可没替您另存一份数组。您要是光留了个指针，等下一行都读完了再去解析，看到的很可能已经是下一行的内容了。
:::

## 正好装满还能退，超了一个字就得重来

咱们回到 `mine`，给上回的 `host.line` 加上编辑器的测试。新版 `test/line.cpp` 保留了原来的 `check_fields`，另加了 `check_editing` 和 `check_limits`。您要是自己补过测试，咱们就照着 `diff` 的结果合并，别让后面的 `cp` 盖掉了。要是您没另外改过，就只取新版的行编辑测试。

```bash
cd ~/cppos-lab/mine
ref="$HOME/cppos-lab/source/code/volumn_codes/vol8-labs/cppos/ch12-shell"
diff -u test/line.cpp "$ref/test/line.cpp"
cp -i "$ref/test/line.cpp" test/line.cpp
cmake -S . -B build-12 -G Ninja -DBUILD_TESTING=ON
cmake --build build-12 --target host_line
ctest --test-dir build-12 -R '^host\.line$' --output-on-failure
```

两份文件有差别时 `diff` 的退出码是 1，您对完改动再决定要不要复制。如果您已经自己合并过了，碰到 `cp -i` 询问是否覆盖就答 `n` 好了。笔者特地只编了 `host_line`，因为咱们直接在 Ubuntu 上把字节交给 `push` 就能试，用不着另外编读串口的用户程序。

> 如果您拿的是早些时候的工程，明明编过了 `host_line`，CTest 却报了 `Not Run`，请您在 `mine` 里对照一下两份测试配置：
>
> ```bash
> diff -u test/CMakeLists.txt "$ref/test/CMakeLists.txt"
> ```
>
> 请您找到 `foreach(suite IN ITEMS ...)` 那段循环。从第七站起咱们只给 `host.process` 传 `hello.elf`，别的测试用 `add_test(NAME host.${suite} COMMAND host_${suite})` 就够了。您要是还在给每项测试都传这个文件，就按新版合并注册测试的那段代码，再跑一遍上面的配置、构建和单项测试。

等您看到 `host.line` 通过了，咱们来看 `check_limits` 末尾的循环。咱们已经添满了 143 个 `a`，此时如果来的是退格，`push` 还没走到检查容量的地方就已经减过一了。可测试偏偏再添一个 `a`，这回 `overflow_` 才变成了 `true`。

您再看后面的退格和 `b`，它们得到的都是 `kNone`。因为咱们已经丢过一个字节，整行就算作废了。到了 `\r`，咱们要回 `kOverflow`，紧跟着的 `\n` 仍然略过。笔者尤其喜欢最后那个 `c`，拿到了 `kReady` 还得再看内容里是不是只有 `c`。要是把判断 `overflow_` 写到了判断行尾的前面，连回车都给略过去了，以后您敲什么都回不来了。

## 让刚才猜的那个错误真发生一回

咱们在 Ubuntu 上就能跑 `host.line`，正好拿它试试刚才调换两行的猜想。笔者不想把故意写错的代码留在原工程里，您可以把上篇的副本放在一边，另外做一份只试行编辑的副本。如果目录已经用过了，请您另外取个名字。

```bash
cd ~/cppos-lab
mkdir lab/line-cr && cp -R mine/{CMakeLists.txt,base,boot,cmake,kernel,scripts,test,user} lab/line-cr/
cd ~/cppos-lab/lab/line-cr
pwd
export PATH="/usr/lib/llvm-20/bin:$PATH"
export CPPOS_RV64_CXX_HEADERS="$HOME/cppos-lab/toolchain/usr/riscv64-elf/include/c++/16.2.0"
nano user/runtime/line.hpp
```

请您把 `push` 开头的两句改成这样，后面的 `if (kSkip)` 还留在原来的位置。只有两次赋值的次序换了，咱们可没改过测试的输入。

```cpp
        after_cr_ = byte == '\r';
        const bool kSkip = after_cr_ && byte == '\n';
```

```bash
cmake -S . -B build-12 -G Ninja -DBUILD_TESTING=ON
cmake --build build-12 --target host_line
ctest --test-dir build-12 -R '^host\.line$' --output-on-failure
```

笔者这次看到 `check failed in void (anonymous namespace)::check_editing()`，报的是 `test/line.cpp` 第 25 行。您要是自己加过检查，报错的行号也许会有些不同。咱们从 `Check(line.push('\n') == Edit::kNone);` 往上看两行。回车交出了整行，交出来的内容也确实只有一个 `a`，偏偏紧跟着的换行出错了。

请您在纸上给 `byte` 填一个 `\n`。现在第一句把 `after_cr_` 改成了 `false`，第二句还怎么可能得到 `true` 呀？要是填的是 `\r`，前半个条件倒是满足了，可它怎么能同时又是换行呢？本来咱们想比的是前后两个字节，现在两次比较却都用上了刚来的字节。

您再看看 `check_limits` 的中间，还有一次故意让 `parse` 失败的输入。咱们在名字 `a` 和 128 个 `b` 之间放了一个空格，算下来整行才用了 130 个字节。编辑器每回都同意了回显，到了行尾也正常交出字符串。可给孩子准备的参数区一共就 128 个字节，放完 `b` 上哪儿补零去呢？咱们要是让 `push` 也管这个检查，就得一边接字一边猜用户还会不会退回来改前面的空格。留给 `parse` 等整行到齐了再分反倒省事。

请您照最初的 `Line` 把两句换回来，重新构建 `host_line` 再跑一次刚才的测试。确认通过了，咱们敲 `cd ~/cppos-lab/mine` 回原工程。可 QEMU 里面开机运行的还是原来的 `parent`。下一篇请您[把第一个用户程序换成 init](./03-init.md)，咱们让它把将来负责读命令的程序叫起来。

<ReferenceCard title="参考文献">
<ReferenceItem :id="1" author="cppreference" title="Escape sequences" url="https://en.cppreference.com/w/cpp/language/escape.html" />
</ReferenceCard>
