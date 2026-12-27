---
title: "父进程启动 write，把参数存成文件"
description: "从子进程收到的参数中取出文件名，保留正文的空格，让父进程等到 write 退出后再列一次目录。"
chapter: 11
order: 4
tags: [host, cpp-modern, beginner, 实战]
difficulty: beginner
platform: host
cpp_standard: [23]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 父进程启动 write，把参数存成文件

咱们[刚刚在实验副本里](./03-transfer.md)调用了一回 `Save`，文件名给的是 `note`，要写的内容是 `abc`。您还记得咱们给用户程序留的入口长什么样吗？您看 `int Main(const char* args)`，留给参数的只有一个指针。笔者现在想让 `write` 把 `hello from RAM` 存到 `note` 里面，那咱们该怎么把名字和内容一起递进去呀？

请您回到 WSL 的 Ubuntu 终端，咱们要改的是自己的工程，别在上回那个做越界实验的目录里接着写。笔者把 `parent` 里打算写的那句调用摆在这里，咱们等子程序写完再加进去。

```bash
export PATH="/usr/lib/llvm-20/bin:$PATH"
export CPPOS_RV64_CXX_HEADERS="$HOME/cppos-lab/toolchain/usr/riscv64-elf/include/c++/16.2.0"
cd ~/cppos-lab/mine
pwd
```

```cpp
run_child("write", "note hello from RAM")
```

您顺着 `user/diagnostics/parent.cpp` 开头那个 `run_child` 往里看。咱们给 `Spawn` 的第一个参数是 `write`，内核要找的程序就叫这个名字。第二个参数才是搬到子进程用户栈上去的那一串字。等 `write` 的 `Main` 开始跑，`args` 指的第一个字母就是 `n`。您如果再跳过一次程序名，跳过去的可就是文件名了。

## 哪几个空格是咱们要存的

咱们换一段稍微麻烦一点的输入。您在纸上写下 `"  note   a  b  "`，两头的引号只用来标出范围。假如您自己来分，文件名当然是 `note`，那正文呢？笔者想把 `a` 和 `b` 中间的两个空格都留下，末尾的两个也得留着。要是咱们碰到空格就把前面的字收起来，等拼回去的时候只放一个空格，内容可就变了。

咱们拿刚才写下的那一行试试。开头的两个普通空格跳过去，咱们读到的头一个单词 `note` 就是名字。再往后数到的三个普通空格都用来隔开名字和正文，所以咱们从 `a` 开始才算正文。那读到 `b` 后面的空格呢？这回咱们一直读到结尾的零才停。您数数看，两个字母加上中间和末尾的四个空格，咱们一共要存 6 个字节。

您说那我偏想让正文开头也有空格呢？咱们这版 `write` 就表达不了。您在 `note` 后面多加几个空格，它也只当是名字和正文之间的分隔符。您写一对引号进去，咱们也不会替您剥掉引号。要存开头带空格的内容，您可以在自己写的用户程序里直接调用 `Save`。受限制的是 `write` 取参数的办法，文件内容里当然能放空格。

咱们这里说的普通空格就是 C++ 里的 `' '`。您如果换成制表符，`write` 可不会把它当作名字的结束。要是制表符混进了文件名，等到了 `valid_name` 就通不过了。第十二站咱们才动手写 Shell，也就是读入命令再去启动程序的命令行解释器。眼下咱们只管把 `parent` 交来的参数分对。

## 能写 512 字节的文件，怎么连 128 个字母都递不进去

请您打开 `kernel/process/process_config.h` 看看，咱们给启动参数留的 `kArgumentSize` 是 128。这块地方连末尾的零都要放进去，所以整串参数最多有 127 个字节。您用 `note` 做文件名，算上后面的一个分隔空格，就用了 5 个位置。您从 127 里减掉 5，留给正文的最多只有 122 字节了。光靠 `Spawn` 的第二个参数，咱们送不进去整整 512 字节的正文。

上回咱们在 `Save` 那里看到的 512，管的是用户程序已经把内容准备好以后，咱们一次最多能保存多少。您完全可以让用户程序自己在数组里填满 512 字节，再把填好的数组交给内核。可是让父进程把同样长的文字塞到启动参数里，还没跑到 `write` 的第一行，内核去取那串参数的时候就会失败。

咱们把这些数从原来的配置里取出来，免得以后改了一个地方，另一个地方又得重新数。您在 `mine` 下新建 `user/runtime/line_config.h`，把下面的内容写进去。这里已经用了 `shell` 这个名字，因为下一站咱们还会拿同一段代码去分程序名和参数。

```cpp
/** @brief Shell input lengths exclude the terminating NUL. */
#pragma once

#include <stddef.h>

#include "kernel/fs/fs_config.h"
#include "kernel/process/process_config.h"

namespace shell {
inline constexpr size_t kNameLimit = fs::kNameSize - 1;
inline constexpr size_t kArgsLimit = process::kArgumentSize - 1;
}
```

咱们在两个常量里都减去了 1，表示允许您实际填写的字节数。比如文件名写了 15 个字母，用掉的下标就是 0 到 14，咱们还要在下标 15 放一个零。要是您准许第 16 个字母也进来，名字本身倒是刚好填满了数组，结尾那个零也没地方放了。

## 名字得抄一份，正文可以就地取

请您新建 `user/runtime/line.hpp`。咱们把下面这个小类完整写进去。笔者没把它放到 `runtime.cpp` 里面，因为稍后咱们还想在 Ubuntu 上单独试试，没必要为分几个字母把 RISC-V 的 `ecall` 也编进来。

```cpp
/** @file line.hpp
 *  @brief Command argument splitting, independent of system calls. */
#pragma once

#include <stddef.h>

#include "kernel/fs/fs_config.h"
#include "user/runtime/line_config.h"

/** @brief The argument tail borrows storage from the input line. */
class Command {
public:
    /** @brief Preserve internal spaces and reject oversized fields instead of truncating. */
    [[nodiscard]] bool parse(const char* text) {
        while (*text == ' ') {
            ++text;
        }
        size_t size = 0;
        while (*text != '\0' && *text != ' ') {
            if (size == shell::kNameLimit) {
                return false;
            }
            name_[size++] = *text++;
        }
        name_[size] = '\0';
        while (*text == ' ') {
            ++text;
        }
        args_ = text;
        for (args_size_ = 0; args_size_ <= shell::kArgsLimit; ++args_size_) {
            if (text[args_size_] == '\0') {
                return true;
            }
        }
        return false;
    }

    [[nodiscard]] bool matches(const char* word) const {
        size_t index = 0;
        while (name_[index] != '\0' && name_[index] == word[index]) {
            ++index;
        }
        return name_[index] == word[index];
    }

    [[nodiscard]] const char* name() const { return name_; }
    [[nodiscard]] bool        empty() const { return name_[0] == '\0'; }
    [[nodiscard]] const char* args() const { return args_; }
    [[nodiscard]] size_t      args_size() const { return args_size_; }

private:
    char        name_[fs::kNameSize]{};
    const char* args_      = "";
    size_t      args_size_ = 0;
};
```

咱们把光标放在 `name_[size++] = *text++;` 这一行。您拿 `note hello from RAM` 代进去，头一回咱们把 `n` 放到 `name_[0]` 里。等您走到下一轮循环，`size` 已经是 1 了，`text` 也移到了 `o`。遇到 `e` 后面的空格，咱们出了循环，给 `name_` 里已经写好的四个字母添一个零。

那咱们直接把 `n` 的地址交给 `Save` 不就行了？您回头看 `TransferFile` 取名字的地方，您会发现内核读到零才肯停，哪知道您想在空格这里停下来。原来参数里的 `note` 后面紧跟着空格和正文，直到 `RAM` 后面才有咱们要找的零。咱们手里拿的又是 `const char*`，所以笔者干脆把名字另外放一份。

等到取正文的时候，事情反倒简单了。您看 `args_ = text;`，咱们只存下正文的起始地址。接着一路数到结尾的零，长度也就有了。刚才的 `hello from RAM` 算上中间的两个空格正好是 14 字节，咱们没把结尾的零也算进去。C++23 的字符串字面量还有一个隐含的结束字符，所以您要是拿 `sizeof("hello from RAM")` 去比，得到的会是 15。<RefLink :id="1" preview="普通字符串字面量的数组里还包括末尾的空字符。" />

您再看看数长度那句 `<=`。咱们允许正文刚好有 `kArgsLimit` 个字节，这就得让循环再看一眼下标正好等于上限的位置。您在这里读到了零，正文的长度就刚刚好。要是读到的还是字母，咱们才报失败。您别把它跟刚才复制名字以前的判断换着用。刚才咱们要往数组里写字母，这回只想看看输入到这里结束了没有。

::: warning
咱们得给 `parse` 一串能正常读到结尾的字符，所以不能传空指针。等解析成功了，`args()` 还指向原来的输入，您不能把原数组改作别的用途再来取正文。要是 `parse` 返回了 `false`，咱们也别再拿只填了一半的名字去保存文件。
:::

## 咱们在 Ubuntu 上分一分

笔者备了一份专门检查这个类的测试。请您回到手写工程，把新的测试拿过来，再打开测试目录的构建文件。要是您之前已经自己写过同名文件，等 `cp -i` 问起来的时候请选 `n`，咱们对照参考文件把用例补进去就好。

```bash
cd ~/cppos-lab/mine
ref="$HOME/cppos-lab/source/code/volumn_codes/vol8-labs/cppos/ch11-files"
cp -i "$ref/test/line.cpp" test/line.cpp
nano test/CMakeLists.txt
```

您把原来以 `ramfs)` 收尾的那一行换成下面这样，循环里的其他代码都不用改。咱们重新配置一次，让 CMake 加上新的 `host_line` 目标。

```cmake
    foreach(suite IN ITEMS pages space elf process ramfs line)
```

```bash
cmake -S . -B build-11 -G Ninja -DBUILD_TESTING=ON
cmake --build build-11 --target host_line
ctest --test-dir build-11 -R '^host\.line$' --output-on-failure
```

您打开 `test/line.cpp` 看一下，怎么头一个例子连程序名 `write` 也写进去了？因为咱们试的是下一站才会输入的一整行命令，头一次取到的名字自然是 `write`，剩下的 `"note a  b  "` 才是参数。等 `write` 自己又调了一次 `parse`，取到的才是文件名 `note`。要是您在这里看见 `check failed`，就看看自己有没有把正文末尾的两个空格也略过去了。

咱们还在同一个对象上接着试了一串全是空格的输入。您会看到 `parse` 成功了，`empty()` 返回的居然也是 `true`。您看，咱们分得出这行什么都没写，至于能不能什么都不写，得交给用它的程序决定。后面的 `matches` 还会比较双方停下来的那个字符，免得您写个 `writ` 也能跟 `write` 对上。

## 把正文交给 Save

现在请您在 `user/commands` 下面新建 `write.cpp`。假如保存失败了，您是连文件名和正文都没分出来，还是把它们交给了内核却没存进去？咱们让 `write` 分别打印不同的提示。

```cpp
/** @brief Store the argument tail as file data without its terminator. */
#include "user/runtime/line.hpp"
#include "user/runtime/runtime.hpp"

int Main(const char* args) {
    Command file{};
    if (!file.parse(args) || file.empty() || file.args_size() == 0) {
        Print("usage: write NAME TEXT\n");
        return 1;
    }
    if (Save(file.name(), file.args(), file.args_size()) != static_cast<long>(file.args_size())) {
        Print("write: save failed\n");
        return 1;
    }
    return 0;
}
```

您要是只给一个 `note`，或者只在它后面加了一串普通空格，咱们就会看到 `usage: write NAME TEXT`。前面咱们在 Ubuntu 上试过写空文件，明明是可以的呀？这是笔者特意给 `write` 加的限制，怕您少写了正文，一回车就把原来的内容清空了。直接用 `Save` 写空文件的本事咱们还留着。

咱们把 `Save` 的结果跟准备交出去的长度比。您别只检查它是不是 0，成功写入 `hello from RAM` 的时候应该得到 14。等 `Main` 自己返回的时候，咱们才用 0 告诉父进程文件存好了。`Save` 的返回值和子进程的退出状态，您可得分清楚。

## 让父进程再叫一次 ls

您打开 `cmake/rv64.cmake`，找到 `cppos_image` 里列出用户程序的 `foreach`，把原来的最后一行 `user/diagnostics/worker.cpp)` 改成下面两行。咱们把结束的右括号也往后挪一行。

```cmake
            user/diagnostics/worker.cpp
            user/commands/write.cpp)
```

请您打开 `user/diagnostics/parent.cpp`，找到打印目录检查结果的那句 `Print("directory ok\n");`。咱们在它下面暂时加上这段代码，原来的 `return 0;` 还留在最后。笔者还没让 `write` 成功的时候打印任何消息，所以咱们再请 `ls` 出来一回，看看新名字进了目录没有。

```cpp
    if (!run_child("write", "note hello from RAM") || !run_child("ls")) {
        return 1;
    }
```

咱们用 `run` 来看串口。这会儿启动测试还在找上回那串完整的程序名，下一篇咱们还得再往中间添一个 `cat`，等名字都到齐了再改启动测试。

```bash
cd ~/cppos-lab/mine
cmake --build build-11 --target run
```

笔者在 `directory ok` 后面看到了第二回列出来的目录：

```text
busy hello ls mark mem parent ps test worker write note
```

您往上翻，第一回列目录的时候，排在最后的应该是 `write`。第二回多出来的 `note` 跑到了 `write` 后面，咱们并没有给目录重新排序。您再看父进程里的 `||`，左边的 `run_child` 等到 `write` 退出才返回，右边的 `ls` 却还能找到它刚写下的文件名。

要是第一回列目录的时候还没有 `write`，咱们就去 `build-11/kernel-programs` 里找找 `write.elf`，再看看 `images.S` 里生成的 `data_write` 在不在。目录里明明列出了 `write`，您在 `directory ok` 后面却见不着用法，最后等来的只有 `panic: initial process failed`，咱们不妨回头查一查 `run_child` 的实参。第一个参数里放的只能是 `write` 这个名字，您把 `note hello from RAM` 整句都塞进去，复制名字的时候十六字节就装不下了，咱们连 `write` 都没跑起来，更别说用法了。名字要是短一些又掺了空格，复制倒是过得去，可目录里登记的程序没有这样的名字，咱们照样等不来用法。真打印了 `usage: write NAME TEXT`，咱们才回去查第二个参数，看它是空的，还是只给了文件名没给正文。

有名字了，里面究竟存了什么，`ls` 可没告诉咱们。下一篇请您把刚才加进去的那回 `ls` [换成自己写的 cat](./05-cat.md)，让另一个进程把刚才存进去的字读出来。

<ReferenceCard title="参考文献">
<ReferenceItem :id="1" author="cppreference" title="String literal" url="https://en.cppreference.com/w/cpp/language/string_literal.html" />
</ReferenceCard>
