---
title: "按名字找程序，给第一个进程发 1 号"
description: "把名字和启动参数分别传给进程，试一次装载失败，再从两个相同的用户栈地址读出不同的字母。"
chapter: 7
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

# 按名字找程序，给第一个进程发 1 号

咱们[写好进程表](./01-process-table.md)以后，手头倒是有八个空位了。可是您再瞧一眼第六站的 `kPrograms[0]`，这不已经有一张表了吗？要是咱们把 `hello` 放在第一个位置，再让 `worker` 排在它的后面，给它俩一人发一个编号不就完了吗？

笔者想请您试个稍微麻烦一点的情形。这回咱们偏偏不用 `hello` 跟 `worker` 各跑一次，咱们就想让 `worker` 跑两回。`kPrograms` 里该写几次 `worker` 呢？

## 咱们手里已经有了 hello

您看咱们手里不是还有个 `hello` 吗？`worker` 的事倒不忙。您在 WSL 的 Ubuntu 里进入上回的工程，暂时沿用第六站的构建配置。咱们另开一个构建目录，只让 CMake 帮咱们编译用户程序，顺便看看它替咱们写了什么汇编。

要是您上回手动指定了 OpenSBI 固件，这回换了 `build-07`，CMake 可不会去读旧目录里的配置。请您在下面 `cmake -S` 那行末尾再加上 `-DCPPOS_SBI=`，等号后面接原来固件文件的绝对路径。您一直用的是 `default`，就不用改命令了。

```bash
cd ~/cppos-lab/mine
export CPPOS_RV64_CXX_HEADERS="$HOME/cppos-lab/toolchain/usr/riscv64-elf/include/c++/16.2.0"
cmake -S . -B build-07 -G Ninja -DCPPOS_RV64_CXX_HEADERS="$CPPOS_RV64_CXX_HEADERS"
cmake --build build-07 --target kernel_app_hello
cat build-07/kernel-programs/images.in
```

咱们看 `images.in`，因为 CMake 在配置工程的时候就把它生成好了。您只编译 `hello`，不一定已经有了给内核汇编的 `images.S`。

要是您连配置这一步都没过去，咱们看看 `cmake/rv64.cmake` 里报错的这一句：

```cmake
message(FATAL_ERROR "Check CPPOS_RV64_CXX_HEADERS: ${CPPOS_RV64_CXX_HEADERS}")
```

请您到报错里冒号后面给出的目录里找 `memory`。咱们还得往下找到 `rv64imac/lp64`，看看里面的 `bits/c++config.h` 在不在。您改好导出的目录以后，再带上刚才的 `-D` 参数配置一次，免得 CMake 继续用上回缓存的路径。

您在 `images.in` 的末尾可以找到这几行。咱们还用着第六站的配置，所以 `hello` 后面就没别的程序了：

```asm
kPrograms:
.quad name_hello, data_hello, end_hello - data_hello
.quad 0, 0, 0
```

您沿着 `name_hello` 往前找，看到的是以零结尾的字符串。`data_hello` 所在的位置开始放着编译好的 ELF，两个标号相减就知道它有多大了。咱们把这些东西编进内核，开机的时候就能从内存里找到它们，用不着等咱们写完文件系统。可您要找头一回停在哪儿，下一回又用了哪块栈，表里有哪一项告诉咱们了？

所以咱们让 `kPrograms` 仍然只管有哪些程序可以装载。等会儿您从里面找到想运行的程序，拿着同一份映像调用两次 `spawn` 就好了。两次运行以后各自到了哪儿，咱们另有 `Processes` 记着。

## 您要找的是 hello 还是 hell？

您敲下面两行，咱们把原来挤在启动入口里的工作挪一部分出来。这里说的 `Kernel` 是咱们自己写的一个 C++ 类，进程表就是它的成员 `tasks_`。等咱们从一个进程换到另一个进程，管着进程表的对象得一直活着。

```bash
mkdir -p kernel/core
nano kernel/core/dispatch.hpp
```

```cpp
#pragma once

#include "kernel/process/process.hpp"

/** @brief One single-hart kernel owns all process slots. */
class Kernel {
public:
    /** @brief Start the initial program and run until every process has exited. */
    void run(const char* initial);

private:
    void system_call(Process& caller);
    void run_slice(Process& current);

    Processes tasks_;
};
```

您保存后新建 `kernel/core/dispatch.cpp`。笔者把后面几回要用的头文件一块儿列在这里了，您写到匿名命名空间的右花括号就可以停了。咱们声明 `kPrograms` 时还得带上 `extern "C"`，好跟刚才汇编里的那个名字对上。

```cpp
#include "kernel/core/dispatch.hpp"

#include <stdint.h>

#include "kernel/abi/syscall.hpp"
#include "kernel/device/rv64/cpu.hpp"
#include "kernel/device/rv64/trap.hpp"
#include "kernel/drivers/console.hpp"
#include "kernel/drivers/output.hpp"
#include "kernel/memory/page_config.h"
#include "kernel/memory/pages.hpp"
#include "kernel/process/elf.hpp"
#include "kernel/process/process.hpp"
#include "kernel/process/process_config.h"
#include "kernel/process/program.hpp"

extern "C" const Program kPrograms[];

namespace {
/** @brief The boot image is a terminated table of immutable named programs. */
Image find_image(const char* name) {
    for (const auto* program = kPrograms; program->name; ++program) {
        const char* left  = program->name;
        const char* right = name;
        while (*left != '\0' && *left == *right) {
            ++left;
            ++right;
        }
        if (*left == *right) {
            return program->image;
        }
    }
    return {};
}
}
```

咱们拿手里的 `hello` 试着走一遍。假如您传进来的名字是 `hell`，那么头四个字母都相同，两个指针一齐往前移了四次。这时 `left` 指着的是字母 `o`，`right` 却已经指着结尾的零了。咱们停下来一比才发现两边不相等，所以还得接着看下一条。您要是输入 `hello2`，这回倒过来了，左边到了结尾，右边还多了个 `2`，照样不能把 `hello` 交给您。

等咱们真的传进来 `hello`，两边一起走到了结尾，那句 `if` 才会让咱们把映像带走。您仔细看外面的 `for`，咱们可没告诉它表里有几项。刚才最后一行写的三个零这会儿就派上用场了，走到了名字指针为空的那一项，循环就结束了。要是走到这里还没找到您要的名字，咱们就返回一个空的 `Image`，待会儿交给装载器也装不进去了。

::: warning 这里的名字从哪儿来？
笔者这回在内核里亲手写下 `"worker"`，`find_image` 接到的是内核能直接读到的字符串，所以这里能直接取 `*right`。以后用户程序要是传了个地址过来，您可不能直接拿它当 `right` 用。咱们得用调用者的地址空间把名字读进内核，还得在允许的长度里找得到结尾。
:::

## 装到一半不够用，进程号还发不发？

咱们故意让头一次装载用空映像，第二次才给它真正的 ELF。笔者希望第二回还拿得到 1 号，您也别在表里找到一个只有名字、没有用户栈的进程。要是咱们一找到空位就把名字和编号往里面写，往后不管哪一步出了错，咱们都得回头把它们擦掉。上回写 `LoadUser` 的时候咱们怎么处理来着？

您翻一翻 `kernel/process/load.cpp`，上回咱们拿局部变量 `pending` 试着装，等用户栈也有了，才把装好的地址空间交出去。咱们这回再往外多管一点，连同名字和编号一起准备好了才动进程表。请您新建一个文件：

```bash
nano kernel/process/process.cpp
```

这里笔者用一个临时的 `ProcessBuilder` 准备一个进程，咱们暂时不用把它放到头文件里。

```cpp
#include "kernel/process/process.hpp"

#include <stddef.h>
#include <stdint.h>

#include <limits>
#include <utility>

#include "kernel/process/elf.hpp"
#include "kernel/process/load.hpp"

namespace {
/** @brief Build privately. A failed step never publishes a partially initialized process. */
class ProcessBuilder {
public:
    explicit ProcessBuilder(long pid) : pending_{.pid = pid} {}

    ProcessBuilder& named(const char* name) {
        if (stage_ != Stage::kEmpty || !name || *name == '\0') {
            return reject();
        }
        for (size_t i = 0; i < sizeof(pending_.name); ++i) {
            pending_.name[i] = name[i];
            if (name[i] == '\0') {
                stage_ = Stage::kNamed;
                return *this;
            }
        }
        return reject();
    }
```

您别忙着补类末尾的分号。笔者这里用了两种状态，待会儿您在 `private` 下面能看到另一种的定义。进程表里的 `State` 要回答的是能不能让这个进程运行，`stage_` 只回答咱们手里的临时记录准备到哪一步了。要是填名字的时候就失败了，咱们又何必往下装载呢？

咱们给名字留了 16 个字节。您把 16 个 `x` 填进来，循环跑完也没见到结尾的零，咱们就只能拒绝了。要是您少写一个 `x`，前 15 个位置放的是字母，第十六个位置正好放得下结尾的零。这里笔者按字节来数，您用中文名字做实验时，可别数一数屏幕上的字就以为放得下了。您接着在 `named` 的下面写：

```cpp
    ProcessBuilder& load(Image image, const char* args) {
        if (stage_ != Stage::kNamed || !LoadUser(pending_.space, pending_.context, image, args)) {
            return reject();
        }
        stage_ = Stage::kLoaded;
        return *this;
    }

    [[nodiscard]] bool publish(Process& slot) {
        if (stage_ != Stage::kLoaded || slot.state != State::kFree) {
            return false;
        }
        slot       = std::move(pending_);
        slot.state = State::kReady;
        stage_     = Stage::kPublished;
        return true;
    }

private:
    enum class Stage : uint8_t {
        kEmpty,
        kNamed,
        kLoaded,
        kPublished,
        kRejected,
    };
    ProcessBuilder& reject() {
        stage_ = Stage::kRejected;
        return *this;
    }
    Process pending_;
    Stage   stage_ = Stage::kEmpty;
};
}
```

您看 `load` 里面那个 `||`，要是刚才填名字的时候失败了，左边就已经成立了，咱们连 `LoadUser` 都不会调用。那 `reject()` 为什么还要返回 `*this` 呢？待会儿咱们会连着调用几个成员函数，后面的调用得到的还是原来的对象。它记得前面出了错，所以 `publish` 也不会把这个进程放进表里。<RefLink :id="1" preview="C++23 内置逻辑或在左操作数为真时不求右操作数的值。" />

还有一句笔者想请您多看一眼，`slot = std::move(pending_)`。咱们在 `Space` 里用 `std::unique_ptr` 管着根页表。假如根页表的所有权能复制给两个对象，同一页岂不是得还两次？这里 `std::move` 让咱们能选到移动赋值，真正把页表接过去的是赋值过程中 `Space` 里面的那个智能指针。等临时对象销毁了，刚装好的这棵树还归表里的 `slot` 管。<RefLink :id="2" preview="std::move 本身做的是类型转换，具体如何转移资源由接收方的操作决定。" />

咱们出了匿名命名空间再写 `spawn`。您注意 `next_pid_` 后面的两个加号放在哪儿了：

```cpp
long Processes::spawn(Image image, const char* name, const char* args) {
    if (next_pid_ == std::numeric_limits<long>::max()) {
        return -1;
    }
    for (auto& slot : slots_) {
        if (slot.state == State::kFree) {
            const bool kPublished =
                ProcessBuilder{next_pid_}.named(name).load(image, args).publish(slot);
            return kPublished ? next_pid_++ : -1;
        }
    }
    return -1;
}
```

头一次成功的时候，咱们返回的是加之前的 1，留给下一回的才是 2。要是表里没位置了，或者准备名字和映像的时候就出了错，您拿到的都是 `-1`。咱们还在开头拦住了 `long` 的最大值。您在这套小实验里当然跑不到那么多次，不过总不能真的等到有符号整数加过了头，再来指望它替咱们绕回一个可用的编号。

## 问两个进程要同一个地址上的字节

咱们新建一个 Ubuntu 上的 C++23 程序：

```bash
nano ~/cppos-lab/lab/twins.cpp
```

笔者这里让它从命令行接收 ELF 的路径，再把整个文件的内容按字节读到 `bytes` 里。留意 `bytes` 得在咱们装载的时候还活着，因为 `Image` 里只存了数据的地址和长度。

```cpp
#include "kernel/process/process.hpp"
#include <cstdio>
#include <fstream>
#include <iterator>
#include <vector>
int main(int argc, char** argv) {
    if (argc != 2) return 1;
    std::ifstream in(argv[1], std::ios::binary);
    std::vector<unsigned char> bytes(std::istreambuf_iterator<char>{in}, {});
    if (bytes.empty()) return 2;
    Image image{.data = bytes.data(), .size = bytes.size()};
    Processes tasks;
    std::printf("bad: %ld\n", tasks.spawn({}, "hello", ""));
    if (tasks.spawn(image, "hello", "A") != 1) return 3;
    if (tasks.spawn(image, "hello", "B") != 2) return 4;
    const auto& first = tasks.entries()[0];
    std::printf("pc=%#lx sp=%#lx free=%zu\n", first.context.pc, first.context.sp,
                Pages::self().available());
    for (const auto& p : tasks.entries()) {
        if (p.state != State::kReady) continue;
        char arg[2]{};
        if (!p.space.string(arg, p.context.sp, sizeof(arg))) return 5;
        std::printf("%ld %s %s\n", p.pid, p.name, arg);
    }
    const auto& a = tasks.entries()[0];
    const auto& b = tasks.entries()[1];
    std::printf("same sp: %d, same satp: %d\n", a.context.sp == b.context.sp,
                a.space.satp() == b.space.satp());
}
```

您可以暂时把 `std::istreambuf_iterator` 那行当作读文件的写法。咱们这里关心的是，第二回和第三回传给 `spawn` 的 `image` 连 `data` 指针都一样，到底哪一次把字母写进了栈？咱们来跑一遍：

```bash
cd ~/cppos-lab/mine
clang++ -std=c++23 -I. -fsanitize=address,undefined \
  ~/cppos-lab/lab/twins.cpp kernel/memory/{pages,space}.cpp test/poison.cpp \
  kernel/process/{process,load,elf}.cpp -o ~/cppos-lab/lab/twins
~/cppos-lab/lab/twins build-07/kernel-programs/hello.elf
```

```text
bad: -1
pc=0x10000 sp=0x7fff80 free=236
1 hello A
2 hello B
same sp: 1, same satp: 0
```

咱们明明还没写 `next()`，怎么就有了 A 和 B？因为上面这几行是 Ubuntu 上的小程序自己打的。您甚至没调用过 `RunUser`。咱们只做了装载，`LoadUser` 里面的 `map_stack` 就已经把参数连同结尾的零复制到了新栈上，顺手还把这个地址同时填进了 `sp` 和准备交给用户的 `a0`。

您看最后一行，两个栈指针的确相等。笔者这次读到的是 `0x7fff80`，它离用户地址上界 `0x800000` 正好差了预留的 128 字节。可您在上面读字符串时用的是 `p.space.string`，这一回的 `p` 和下一回的 `p` 管着不同的页表。所以咱们拿同一个数字去问，头一个给了 `A`，第二个却给了 `B`。

您要是想亲手把这件事弄错一回，就在循环里找到调用 `p.space.string` 的那一行。咱们把这一整行换掉，偏要拿头一个进程的页表去读两回：

```cpp
if (!tasks.entries()[0].space.string(arg, p.context.sp, sizeof(arg))) return 5;
```

别的地方都不用动，咱们重新编译运行一次。等您看见第二行名字后面也跟着 `A`，可别忘了把调用改回 `p.space.string`。

笔者这回两个进程都还在表里时有 236 个空闲页，您换了 ELF，段的大小变了，剩下的页数也可能跟着变。所以咱们不用 236 当测试条件。要是连第一行都没有就回到了终端，请您紧接着敲 `echo $?`，要是返回了 2，您就查查 `hello.elf` 的路径。咱们在读不到字节的时候就返回了，内核的装载代码根本还没用上。

## 找到了映像，进程名字还能改吗？

笔者刚才在 `find_image` 里对名字挑得这么仔细，您要是把 `twins.cpp` 里创建 A 的名字改成 `hello2`，它是不是就装不成了呢？咱们干脆连 `hello` 这几个字母都不要了。请您把 `twins.cpp` 从打印 `bad:` 那一行开始，连同创建 A 的那一行换成下面三句，创建 B 的那句别动。

```cpp
std::printf("name: %ld\n", tasks.spawn(image, "1234567890123456", "A"));
std::printf("args: %ld\n", tasks.spawn(image, "hello", nullptr));
if (tasks.spawn(image, "123456789012345", "A") != 1) return 3;
```

您用刚才的命令重编，笔者摘了开头两行，以及后面从用户栈读出来的两行：

```text
name: -1
args: -1
```

```text
1 123456789012345 A
2 hello B
```

头一回名字多了一个字节，咱们前面写的 `named` 就把它拒绝了。第二回名字倒是没问题，轮到 `LoadUser` 却发现咱们连个参数字符串的地址都没给。您可别拿 `nullptr` 表示一个空字符串，要传空串的话就写 `""`，这样咱们还有个表示结尾的零可以读。到了第三回，名字里的十五个数字放得下，给它的参数也能复制，咱们居然装成了。

您往前翻到从文件读出 `bytes` 的地方，刚才咱们直接把映像交给 `spawn`，中间根本没叫 `find_image` 替咱们查名字。进程表记的是调用者给的名字，而映像得由调用者自己找来。等咱们从内核启动进程的时候，才会把查映像时用的名字也传给 `spawn`。您试完把这几行改回去，免得下次读到的又是一串数字，还以为自己拿错了 ELF。

## 页还多着呢，为什么第九回装不进去了？

咱们创建失败只返回 `-1`，刚才递给它空映像的时候，您当然知道错在哪儿。要是同一份映像头几回都装进去了，到了后面某一次才不行了，您会不会下意识地去看页池还剩几页？

咱们不改进程表，就拿刚才的 `hello` 试试。请您在 Ubuntu 终端里敲：

```bash
nano ~/cppos-lab/lab/full.cpp
```

开头读 ELF 的几行照旧，咱们故意让九次装载连名字和参数都一样，连刚才那次试错的空映像也不用了。您留下这个文件，到最后一篇笔者还想用上它。

```cpp
#include "kernel/process/process.hpp"
#include <cstdio>
#include <fstream>
#include <iterator>
#include <vector>
int main(int argc, char** argv) {
    if (argc != 2) return 1;
    std::ifstream in(argv[1], std::ios::binary);
    std::vector<unsigned char> bytes(std::istreambuf_iterator<char>{in}, {});
    if (bytes.empty()) return 2;
    Image image{.data = bytes.data(), .size = bytes.size()};
    Processes tasks;
    for (int i = 0; i < 9; ++i) {
        const long pid = tasks.spawn(image, "hello", "A");
        std::printf("pid=%ld free=%zu\n", pid, Pages::self().available());
    }
}
```

```bash
cd ~/cppos-lab/mine
clang++ -std=c++23 -I. -fsanitize=address,undefined \
  ~/cppos-lab/lab/full.cpp kernel/memory/{pages,space}.cpp test/poison.cpp \
  kernel/process/{process,load,elf}.cpp -o ~/cppos-lab/lab/full
~/cppos-lab/lab/full build-07/kernel-programs/hello.elf
```

```text
pid=1 free=246
pid=2 free=236
pid=3 free=226
pid=4 free=216
pid=5 free=206
pid=6 free=196
pid=7 free=186
pid=8 free=176
pid=-1 free=176
```

您看前八行的 `pid`，咱们每回都能把同一个名字放进表里。连传进去的参数都是同一个 `A`，也没谁拦住咱们说名字重了。这下要是笔者跟您说，把那个叫 `hello` 的进程找来，您上哪儿知道我要的是哪一个？咱们给每次成功创建发的独立编号，到这儿就派上用场了。

最后两行的 176，请您拿笔圈起来。咱们这回再读 `spawn`，您从 `ProcessBuilder` 往上找一找，看看包着它的 `if` 查的是什么：

```cpp
if (slot.state == State::kFree) {
```

前八条记录里的进程都在等着运行，咱们挨个检查了一遍，哪一条也不是空的。咱们根本没走到构造临时进程的那行，更谈不上找页池拿页了。等循环结束了才走到函数最下面的 `return -1`，您手里这才有了第九行的负数。

您也可以让这个小试验总比表里的位置多试一次。咱们把 `full.cpp` 里循环的开头换成这样：

```cpp
for (int i = 0; i < process::kProcessCount + 1; ++i) {
```

往后您给表添了足够多的位置，没准真是页不够用了。到底是表满了，还是找到了空位却没装成？咱们可以在循环结束以后再遍历 `tasks.entries()`，数一数状态仍然是 `kFree` 的记录。笔者这里数出来应当是零，您把传给 `spawn` 的名字换成空字符串，再试一回会剩几条？

这回您连 1 号都拿不到了。因为 `named` 一看名字是空的就拒绝了，所以九次创建都返回了 `-1`，表里的八条记录还全空着。试完请您把名字改回 `"hello"`，把循环也恢复成原来试九次的写法。咱们还要在[回收试验](./06-reap.md)里拿走 1 号，您用上面的命令重编运行一次 `full.cpp`，确认前八行的编号从 1 排到 8，到了第九行才出现 `pid=-1`。咱们要留下来的是这个版本。

这会儿咱们还没写退出，您也许担心，借出去的八十页就这么不管了？这个试验里 `tasks` 是 `main` 的局部对象，等咱们从 `main` 正常返回，进程表里的 `Space` 会跟着销毁。可咱们真正启动内核以后，总不能为了还第一个进程的页就让另外七个也跟着结束吧？等写到了回收，咱们再来找这个挤满了的数组，只腾出其中的一个位置。

现在咱们连编号都发下去了，可 A 和 B 都还停在各自的入口。等 A 开始跑了，咱们怎么让它主动把处理器让给 B 呢？咱们给它[添一个叫 Yield 的系统调用](./03-yield.md)。

<ReferenceCard title="参考文献">
<ReferenceItem :id="1" author="cppreference" title="Logical operators" url="https://en.cppreference.com/w/cpp/language/operator_logical.html" />
<ReferenceItem :id="2" author="cppreference" title="std::move" url="https://en.cppreference.com/w/cpp/utility/move.html" />
</ReferenceCard>
