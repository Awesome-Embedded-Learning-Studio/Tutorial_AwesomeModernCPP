---
title: "父进程启动 cat，按字节把文件念出来"
description: "按 Load 返回的长度输出文件，用串口记录检查中间的零，再在写入以前试读一次 note。"
chapter: 11
order: 5
tags: [host, cpp-modern, beginner, 实战]
difficulty: beginner
platform: host
cpp_standard: [23]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 父进程启动 cat，按字节把文件念出来

[上回咱们多叫了一次 ls](./04-write.md)，在目录末尾看到了 `note`。笔者现在有点不放心，刚才咱们费了那么大劲保留正文里面的空格，假如 `write` 一不小心把 `note` 这几个字母也存进去了，光看 `ls` 的输出可看不出来。咱们得找个程序，除了文件名，什么也不告诉它，让它自己去取里面的内容。

您在 Ubuntu 里大概早就用过 `cat` 了。平常咱们让它把文件的内容送到标准输出，您还可以一口气列出好几个文件。咱们这里也借用这个名字，不过这回只读一个文件，读出来的内容直接往串口写。为了让后面的诊断消息别紧跟在正文后面，笔者还会视情况多打一个换行。您用 Ubuntu 的 `cat` 时可别指望它替您补这个换行。<RefLink :id="1" preview="GNU cat 将给定的文件内容送到标准输出。" />

## 这样一段程序行不行

请您回到 WSL 的 Ubuntu 终端。咱们继续用 C++23，请您在 `mine` 下面新建 `user/commands/cat.cpp`。您别急着把下面的例子写进去，笔者想请您找一下，咱们前面好几站都用得挺好的 `Print`，放在这里有什么不合适的地方。

```bash
export PATH="/usr/lib/llvm-20/bin:$PATH"
export CPPOS_RV64_CXX_HEADERS="$HOME/cppos-lab/toolchain/usr/riscv64-elf/include/c++/16.2.0"
cd ~/cppos-lab/mine
nano user/commands/cat.cpp
```

```cpp
// 这一段只用来讨论，请别放进工程。
char data[fs::kFileSize]{};
if (Load("note", data) >= 0) {
    Print(data);
}
```

假如咱们读到的确实是 `hello from RAM`，您兴许还看不出哪里不对。笔者特意把整个数组都初始化成了零，前面 14 个字节让 `Load` 改了，可下标 14 的位置还留着一个零。您猜 `Print` 往后读到哪儿才停？恰好就停在了这里。

现在请您把文件换成 512 个 `a`。咱们的文件最多就是这么大，所以能读进来，数组里每一个位置也都用上了，原来那些零还剩几个？一个都没剩。您翻一下 `user/runtime/runtime.cpp`，`Print` 最外面的循环还要看 `*text` 是不是零，咱们可没给它准备第 513 个位置。

那笔者再加一个位置，单独留给结尾的零，行不行？咱们得小心，您要是直接把 513 个位置的数组交给 `Load`，上一回写的 `TransferFile` 一看容量大于 512 就拒绝了。那假如您给 `Load` 的时候只交前 512 个位置，又在最后亲手添上了零，咱们再换一份文件试试。

这回咱们往 `A` 和 `B` 中间放一个零，文件的长度一共才 3 个字节。您让 `Print` 来念，它读到第二个位置就停了。咱们想让程序把末尾的 `B` 也送到串口，还是得回到 `Load` 刚才告诉咱们的那个数上来。

## 这次把长度也带上

您把下面的完整程序写进刚才打开的 `cat.cpp`。咱们把能够正常打印的固定消息交给 `Print`，文件里面的字节则交给第六站写好的 `Write`。

```cpp
/** @brief Display one file by byte count, without assuming a trailing NUL. */
#include "kernel/fs/fs_config.h"
#include "user/runtime/line.hpp"
#include "user/runtime/runtime.hpp"

int Main(const char* args) {
    Command file{};
    if (!file.parse(args) || file.empty() || file.args_size() != 0) {
        Print("usage: cat NAME\n");
        return 1;
    }
    char       data[fs::kFileSize];
    const long kSize = Load(file.name(), data);
    if (kSize < 0) {
        Print("cat: read failed\n");
        return 1;
    }
    if (kSize > 0 && Write(data, kSize) != kSize) {
        return 1;
    }
    if (kSize == 0 || data[kSize - 1] != '\n') {
        Print("\n");
    }
    return 0;
}
```

您把入口的判断跟 `write` 放在一起看，挺有意思的地方就在最后一个条件。`write` 看到正文是空的就请您再写一遍，可您给 `cat` 的文件名后面要是还带着正文，它反倒嫌您给多了。那 `"note   "` 也算多给吗？因为解析名字时略过了后面的空格，咱们仍然认。您要是传进来 `"note other"`，`args_size()` 就不再是零了。

接下来咱们让 `Load` 把内容放进 `data`。笔者这回连数组后面的 `{}` 都省了，因为不管原来那块地方放着什么，咱们都只读 `Load` 确认已经写进去的部分。您注意 `kSize` 的类型，咱们得给 `-1` 留个位置，所以笔者用了 `long` 来存返回值，确认它不是负数了才可以拿它当长度。

咱们也可以顺着 `Write` 再看一回。用户这边的 `Write` 把起点和长度送给 `kWrite`，内核的 `WriteConsole` 把数据从用户空间取回来，再逐个字节地调用 `Put`。您去 `kernel/drivers/output.cpp` 里看，循环判断的是 `i < size`，跟 `text[i]` 的值没有关系。哪怕咱们刚送出去的是个零，只要没到给定的长度就还会取下一个字节。

您再打开 `kernel/drivers/console_config.h` 看看，咱们以前给串口定的 `kConsoleChunk` 也是 512。所以哪怕一个文件写满了，咱们也能一次把它交给串口，这才有了 `Write(data, kSize) != kSize` 这个判断。要是以后您把文件容量加到了 1024，别光顾着把 `cat` 的接收数组跟着加大。那时候咱们还得分几回交给串口，或者另改串口写入的限制。

## 咱们该不该多打一行

笔者在这儿有点小心思。咱们传进去的是 `note hello from RAM`，末尾并没有咱们平时写的换行符。要是 `cat` 只打文件里的 14 个字节，内核接下来打印的 `all processes reaped` 就会跟 `RAM` 连在一起。那就补一个换行吧，可万一文件本来就带换行呢？

所以咱们在写完以后看一眼最后一个字节。您数一下下标，刚才的长度是 14，最后一个字节的下标就是 13。可要是文件是空的，就算您给数组留了 512 个位置，也找不出一个叫作最后一个字节的东西。咱们把 `kSize == 0` 放在 `||` 左边，左边成立了就不再去看右边。这是 C++23 内建逻辑或的短路求值，您换一下左右两边的顺序，空文件就会让咱们去读 `data[-1]`。<RefLink :id="2" preview="内建逻辑或在左操作数为真时不再求右操作数。" />

::: warning
咱们补的换行只出现在串口里，文件的长度并没有变。您要把一份文件原封不动交给另一个程序，请用 `Load` 给出的字节数，别从终端上多出来的那一行反推文件长度。
:::

## 这回只告诉它名字

请您打开 `cmake/rv64.cmake`，找到列程序的 `foreach`。您看 `busy.cpp` 后面紧接着的就是 `hello.cpp`，咱们把 `cat.cpp` 加在它俩中间。上一回加在 `worker.cpp` 后面的 `write.cpp` 也留着。

```cmake
            user/diagnostics/busy.cpp
            user/commands/cat.cpp
            user/commands/hello.cpp
```

然后请您打开 `user/diagnostics/parent.cpp`，把 `directory ok` 后面那段临时叫 `ls` 的 `if` 整段换成下面这样。

```cpp
    if (!run_child("write", "note hello from RAM") || !run_child("cat", "note")) {
        return 1;
    }
```

您可别把前面本来就有的那回 `ls` 也换掉，那是上一站用来检查目录的。咱们还得改 `test/boot.cmake` 里的预期结果。请您把原来 `busy hello ls` 开头的那一整行换成下面这一行，程序的次序跟您刚才编辑的 `foreach` 一致。

```cmake
    "busy cat hello ls mark mem parent ps test worker write"
```

然后您找到 `"directory ok"`，在它的下一行加上 `"hello from RAM"`，后面接原来带 `all processes reaped` 的那一行。咱们让启动测试跑起来，这样 `build-11` 里就会有可以反复查看的串口记录了。

```bash
cd ~/cppos-lab/mine
cmake --build build-11 --target check
tail -n 3 build-11/kernel.elf.serial.log
```

这一步您要看到的是：

```text
directory ok
hello from RAM
all processes reaped, free pages: 256
```

您看，`parent` 给 `cat` 的第二个参数明明只有 `note`。父进程也没有拿上一个子进程的返回值去装那句正文，咱们等到的退出状态只有 0。您要是想再确认一下，可以把 `write` 的参数改成 `"note red  blue"`，笔者在两个单词中间特意留了两个空格。您用 `cmake --build build-11 --target run` 看看 `cat` 会不会跟着变。做完请您把参数还原，免得后面的测试还在找原来那几个字。

如果您在串口里看到了 `usage: cat NAME`，那咱们还没走到读文件的地方，您看看有没有把 `write` 的整串参数又给了 `cat`。看到了 `cat: read failed` 才说明 `Load` 没办成，这时您可以暂时在两次调用中间加上一次 `run_child("ls")`，核对一下目录里的文件名，尤其看看您给的大小写对不对。

## 终端没画出来的零

可咱们到现在为止也只看到了几个字母。笔者还想试试前面说的 `A`、零、`B`。咱们不能从 `write` 的启动参数里送这个零进去，取参数的时候就会停。所以请您另开一份实验副本，这回咱们让 `parent` 自己调用 `Save`。您还记得第一篇留下的问题吗？趁 `parent` 还没调过一次 `Save` 的时候，咱们请 `cat` 来找一次 `note`。

```bash
cd ~/cppos-lab
mkdir lab/cat-bytes && cp -R mine/{CMakeLists.txt,base,boot,cmake,kernel,scripts,test,user} lab/cat-bytes/
cd ~/cppos-lab/lab/cat-bytes
pwd
nano user/diagnostics/parent.cpp
```

如果您以前建过同名目录，请您换一个新名字重做复制，免得改了旧副本。您确认所在位置是实验目录以后，把刚才那段依次运行 `write` 和 `cat` 的 `if` 换成下面这一段。父进程原来最后的 `return 0;` 还是留着。

```cpp
    const char bytes[] = {'A', '\0', 'B'};
    if (!run_child("cat", "note", 1) || Save("note", bytes, sizeof(bytes)) != 3 ||
        !run_child("cat", "note")) {
        return 1;
    }
```

这回您看见的第三个参数 `1`，是告诉 `run_child` 咱们预期第一回 `cat` 读不到文件，所以它的退出状态应该是 1。您要是把它去掉，咱们就会在第一次失败的时候直接退出，后面的保存根本不会发生。咱们让 `run` 把输出重定向到单独的文件里，就不用让启动测试把中间有零的内容当普通文本找了。您别改副本里的 `test/boot.cmake`，这次咱们自己看原始字节。

```bash
cmake -S . -B build-11 -G Ninja
cmake --build build-11 --target run > build-11/bytes.log
tail -c 96 build-11/bytes.log | od -An -tx1 -v
```

咱们用 `tail -c` 取出记录末尾的 96 个字节，再用 `od` 一个字节一个字节地按十六进制显示。您找一下连在一起的 `41 00 42`，中间可能正好碰上 `od` 的换行。笔者这里在代表 `A` 的 `41` 和代表 `B` 的 `42` 之间，确实读到了一个 `00`。要是您只看见了 `41`，后面紧跟的就是换行，就去看看是不是又用了 `Print(data)`。

现在请您再跑一次带 `--target run` 的命令，然后照刚才的办法看字节。您也可以敲 `grep -a -F 'cat: read failed' build-11/bytes.log`，用 `-a` 让 `grep` 在有零字节的记录里也把找到的那一行打印出来。上回关机的时候，咱们明明已经让 `cat` 读到了 `41 00 42`。可您再看第二回开机的输出，写入以前跑的 `cat` 依然读不到 `note`。要是文件真从上一回留了下来，`cat` 的退出状态就会是 0，父进程连第一项检查都过不去了。咱们把读文件的时间往前挪了一点，终于排除了每回开机都重新写一遍的影响。

您做完实验敲 `cd ~/cppos-lab/mine` 回到手写工程。咱们已经能给一个新名字存东西了，下一篇笔者要稍微捣一下乱，[拿现成的程序名 hello 来写文件](./06-read-only.md)。

<ReferenceCard title="参考文献">
<ReferenceItem :id="1" author="GNU coreutils" title="cat(1)" url="https://man7.org/linux/man-pages/man1/cat.1.html" />
<ReferenceItem :id="2" author="cppreference" title="Logical operators" url="https://en.cppreference.com/w/cpp/language/operator_logical.html" />
</ReferenceCard>
