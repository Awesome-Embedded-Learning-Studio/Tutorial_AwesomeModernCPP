---
title: "页还了还去读，能不能把那一行找出来？"
description: "让 Linux 上的 AddressSanitizer 认识页池的借还操作，试着读一页已归还的内存，再用 CTest 检查页池耗尽和重新分配。"
chapter: 2
order: 6
tags: [host, cpp-modern, beginner, 实战]
difficulty: beginner
platform: host
cpp_standard: [23]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 页还了还去读，能不能把那一行找出来？

[上回咱们出了花括号](./05-owner.md)，空闲页数从 255 回到了 256。可要是笔者在还页前把地址记在了另一个指针里呢？`unique_ptr` 就算帮着还了页，哪儿知道笔者还把地址抄到了什么地方？那个指针里装的可还是原来的地址。

这回咱们刚还掉一页就去读它的头一个数。请您把这个故意写错的程序放在 `lab`，别放进内核的启动代码。

```bash
cd ~/cppos-lab/mine
nano ../lab/stale.cpp
```

```cpp
#include "kernel/memory/pages.hpp"
int main() {
    auto& pool = Pages::self();
    auto* page = pool.take();
    if (!page || !pool.release(page)) return 1;
    return static_cast<int>(page->words.front());
}
```

咱们用第六行读到的数作为退出状态。前面 `take` 已经把它清成了零，假如程序一路读到了这里，终端收到的反倒是表示成功的 0。可笔者偏偏想让它在这一行报错。

## 页池知道还页了，检查工具知道吗

这回笔者用的是 Linux 上的 AddressSanitizer，后面咱们就叫它 ASan。咱们编译程序时可以让 Clang 在读写内存的地方添上检查。等您把程序跑起来，ASan 就另外用一片内存记下哪些地址能访问。您在报错里看到的 `shadow`，指的就是这片用来做标记的影子内存。<RefLink :id="1" preview="AddressSanitizer 如何编译、链接以及怎样阅读错误报告。" />

可咱们还页时根本没用 `delete`，`frames_` 里的 `Page` 对象也没销毁。您想想刚才那行 `page->words.front()`，读的还是数组里头一个元素，哪里越界了？咱们在旁边把一个 `bool` 改成了 `false`，ASan 怎么知道另外一块地方不能再读了？这就得请您把[当时留出的 `SetAccessible`](./03-pool.md) 换个实现了。

笔者想在检查失败时看到源文件和行号。第一站咱们已经建了 `test` 目录，现在从本地参考工程取一个只给 Linux 用的小工具。您如果做过这一步，`cp -n` 会保留原来的文件，您可以打开原件核对。

```bash
cd ~/cppos-lab/mine
cp -n ~/cppos-lab/source/code/volumn_codes/vol8-labs/cppos/ch02-frames/test/check.hpp test/
nano test/poison.cpp
```

请您把下面这段写进 `test/poison.cpp`。`Check` 来自刚才取回的头文件，它用 C++23 下可用的 `std::source_location` 记录调用它的位置。如果咱们传进去的条件不成立，您会在标准错误输出里看到文件名、行号和函数名，接着程序就终止了。

```cpp
#include <sanitizer/asan_interface.h>

#include "kernel/drivers/console.hpp"
#include "kernel/memory/pages.hpp"
#include "test/check.hpp"

void Require(bool condition, [[maybe_unused]] const char* message) {
    Check(condition);
}

void SetAccessible(const Page& page, bool enabled) {
    if (enabled) {
        __asan_unpoison_memory_region(&page, sizeof(page));
    } else {
        __asan_poison_memory_region(&page, sizeof(page));
    }
}
```

咱们还页的时候传来 `false`，就用 `poison` 把从 `&page` 开始的这一页标成禁止访问。等下回咱们用 `take` 借走它，就轮到 `unpoison` 解除刚才的标记了。您注意一下 `sizeof(page)` 算的是谁的大小。这里的引用指向一个 `Page`，咱们得到的就是 4096 字节。ASan 的接口对标记范围有对齐限制，咱们的页首和页大小都已经按 4096 对齐了。<RefLink :id="2" preview="LLVM 的 asan_interface.h 对标记、解除标记和查询地址的说明。" />

咱们还要把 `kernel/memory/page_access.cpp` 里的空函数留给内核用。请您把下面的命令和前几篇比一比，笔者把最后一份源文件换成了 `test/poison.cpp`。您要是把两个文件都写进去，链接器就会找到两个同名的 `SetAccessible`。

```bash
cd ~/cppos-lab/mine
clang++ -std=c++23 -I. -g -O1 -fsanitize=address,undefined \
    ../lab/stale.cpp kernel/memory/pages.cpp test/poison.cpp -o ../lab/stale
../lab/stale
```

笔者加了 `-g`，好让调试信息里带上源文件的名字和行号。咱们给 `-fsanitize` 传了 `address`，还带上了第一站用过的 `undefined`，这样编译器也能检查一部分未定义行为了。这里编译和链接用的是同一条 `clang++` 命令，链接时会带上 Linux 的检查运行库。

如果您在 Ubuntu 上缺少 `sanitizer/asan_interface.h`，或者链接器找不到配套的 `libclang_rt.asan`，请您用 `clang++ --version` 看看当前的编译器版本。咱们在 Ubuntu 24.04 上选的是 Clang 20，补装运行库的命令就是 `sudo apt install libclang-rt-20-dev`。您要是新开了终端，还得用 `export PATH="/usr/lib/llvm-20/bin:$PATH"` 选回配套的工具。您如果用的是自己验证过的其他版本，运行库也得跟着编译器的版本选，咱们不能拿裸机的头文件来补。

## 这一回，程序报错才对

笔者从报告里摘出开头两行。您机器上的进程号和地址会不同，看看访问的大小和错误名称就好。

```text
==779131==ERROR: AddressSanitizer: use-after-poison on address 0x633448fd9000 at pc 0x63344864435c bp 0x7ffc9d70d450 sp 0x7ffc9d70d448
READ of size 8 at 0x633448fd9000 thread T0
```

咱们读的是 `uint64_t`，所以这里说读了 8 字节。您再往下翻到 `SUMMARY`。笔者这次在临时目录 `/tmp/cppos-probes-y9x8d96q/ch02-frames` 里编译并运行了 `stale.cpp`，所以报告里的路径跟您放在 `../lab` 里的不一样：

```text
SUMMARY: AddressSanitizer: use-after-poison /tmp/cppos-probes-y9x8d96q/ch02-frames/stale.cpp:6:41 in main
```

请您打开自己的 `stale.cpp`，看看第六行的 `page->words.front()`。咱们刚在上一行把页还了，ASan 就在读这个数的地方报了错。要是您只看到地址而没有文件名，可以用 `command -v llvm-symbolizer` 查一下负责把指令地址换成源码位置的工具。请您把和 Clang 配套的 LLVM 工具目录加回 `PATH`，再运行一次刚才的 `../lab/stale`。

::: warning 这项检查只管标成不能访问的那段时间
咱们刚还页就去读，ASan 能查到地址上还留着禁止访问的标记。可要是别人已经借走了同一页呢？`take` 为了给新借页的人清零，早就用 `unpoison` 解除了标记。这时候您拿新旧两个指针去问 ASan，问到的明明是同一个地址，哪儿分得出是谁借的？

笔者另外做了个对照。在第六行之前又借了一次，核实拿到的地址没变，用新指针把头一个数改成了 23。这回用旧指针居然读到了 23，开头的 `use-after-poison` 也不见了。可这一页已经归别人用了，您不能因为检查没报错就拿旧指针去读写。更别把 Linux 上的检查当成 RV64 上的硬件保护，内核用的 `SetAccessible` 到现在还是空函数。
:::

这个故意用错指针的例子就留在 `lab` 里。请您回到 `mine`，接下来咱们写的才是每次构建都可以跑的检查。

## 把 256 页都借出来

请您用 `nano test/pages.cpp` 新建测试程序。笔者想等页池借空了再一页页还回去，总得记下每次借到的地址吧？所以咱们准备了一个数组 `all`，里面放的是 256 个指针，页本身还在原来的页池里。

```cpp
#include "kernel/memory/pages.hpp"

#include <stdint.h>

#include <sanitizer/asan_interface.h>

#include "kernel/memory/page_config.h"
#include "test/check.hpp"

int main() {
    Page* all[memory::kPageCount];
    for (auto& page : all) {
        page = Pages::self().take();
        Check(page != nullptr && reinterpret_cast<uintptr_t>(page) % memory::kPageSize == 0);
        page->words.back() = 99;
    }
    Check(Pages::self().take() == nullptr && Pages::self().available() == 0);
    Page foreign{};
    Check(!Pages::self().release(&foreign));
    Check(!Pages::self().release(nullptr));
```

请您把 `main` 的右花括号留到下面再写。咱们刚刚试了第 257 次申请，也试了把页池外面的一页和空指针交回去。轮到还页了，笔者这回只问 ASan 这个地址还能不能读，不真的去读它。

```cpp
    for (auto* page : all) {
        Check(Pages::self().release(page));
        Check(__asan_address_is_poisoned(page) != 0);
        Check(!Pages::self().release(page));
    }
    auto* page = Pages::self().take();
    Check(__asan_address_is_poisoned(page) == 0);
    Check(page != nullptr && page->words.back() == 0);
    Check(Pages::self().release(page));
    Check(Pages::self().available() == memory::kPageCount);
}
```

咱们每还掉一页，就用 `__asan_address_is_poisoned` 问问页首是不是已经禁止访问了。跟在后面的 `!Pages::self().release(page)` 又试了一次重复归还。您看这回咱们只问标记，不会像开头的程序那样真的去读一页已经归还的内存。

那 `page->words.back()` 又在查什么呢？笔者在借空页池的时候给每一页的末尾都写了 99。这样咱们最后不管借到了哪一页，末尾的 99 都得清掉。要是只给第一页的开头写了 99，换一页就连清零的代码都不必执行了，咱们照样可能读到 0。现在咱们只清 `front()` 就过不了这一关。不过查末尾也还不能替咱们查遍中间的每一个数，所以[上回数完整页的实验](./04-reuse.md)也得留着。

## 别让 Linux 程序也编成 RISC-V 指令

第一站咱们在顶层 `CMakeLists.txt` 里设置了 `CMAKE_TOOLCHAIN_FILE`，整个工程都是给 RV64 编的。您再看看刚写完的 `test/pages.cpp`，里面的 `main` 只给 Linux 测试用。可咱们写在 `kernel/memory/pages.cpp` 里的页池呢？您在 Ubuntu 里要用它跑测试，咱们在 RV64 内核里也要用它借页。笔者把 CMake 认编译器的办法改回了普通 Linux 工程的写法，只有编内核的时候才加 `--target=riscv64-unknown-elf`。

这回要改的构建文件有些长，笔者把重复的部分放在参考工程里了。请您在替换之前把第一站的构建文件备份到工程外面。咱们每次用 `mktemp -d` 都会新建一个目录，终端会显示它的位置，请您记下来。

```bash
cd ~/cppos-lab/mine
backup=$(mktemp -d "$HOME/cppos-lab/lab/cmake-01.XXXXXX")
printf '%s\n' "$backup"
cp --parents CMakeLists.txt cmake/compiler.cmake cmake/rv64.cmake cmake/qemu.cmake \
    test/CMakeLists.txt "$backup/"
```

请您核实备份里有顶层文件和 `cmake`、`test` 两个子目录，咱们再执行下面的命令。每次 `diff` 显示手写版和参考版的区别，减号开头的是您现在的内容，加号开头的是准备换进去的内容。只要两边的文件有差别，`diff` 返回 1 就是正常的。您每换一个文件都要回答一次 `cp -i` 的询问。如果里面还有您自己加的选项，笔者建议您答 `n`，对着刚才列出的差异用编辑器合并。

```bash
cd ~/cppos-lab/mine
ref="$HOME/cppos-lab/source/code/volumn_codes/vol8-labs/cppos/ch02-frames"
for f in CMakeLists.txt cmake/compiler.cmake cmake/rv64.cmake cmake/qemu.cmake test/CMakeLists.txt
do
    diff -u "$f" "$ref/$f"
    cp -i "$ref/$f" "$f"
done
```

咱们没动 `test/boot.cmake`，它还在等第一站的开机消息。要是合并时改乱了，您从刚才打印的备份目录里按相同的相对路径找回原件就行，手写的 C++ 和汇编都不用换。

请您留意新版顶层文件里的 `PORTABLE_SOURCES`，笔者只填了 `kernel/memory/pages.cpp`。咱们编内核时给它配 `page_access.cpp` 和 `base/bytes.cpp`，裸机的编译参数从 `rv64` 取得。到了 Linux 测试这边，咱们把它和 `poison.cpp` 一起编成 `host_core`，除了 `common` 里的公共选项还加上了 ASan 和未定义行为检查。

您要是开着测试从头构建整个工程，光是页池咱们就会编出三份目标文件。咱们明明只给两种平台编译，怎么还多了一份？您还记得第一站的普通内核 `kernel` 和带检查的 `kernel_ubsan` 吗？除了给 `host_core` 编的一份，咱们还得给两个内核各编一份。下面咱们只构建 Linux 的测试程序，就用不着编两份内核了。

## 只跑 host.pages

请您新开一个构建目录 `build-02`。第一站的 `build` 里面已经记下过交叉编译的配置，您如果接着用它，CMake 可能以为咱们还在交叉编译，连 Linux 的测试目标都不会建。下面的命令可以在新开的 WSL 窗口里执行。您如果用的不是 Ubuntu 的 LLVM 20，设置 `PATH` 的一行请换成您自己的工具目录。

要是您已经用旧编译器配置过 `build-02`，咱们把下面和下一篇用到的 `build-02` 都换成没用过的 `build-02-llvm20`。您不必删掉旧的编译结果，也不用改 `mine` 里写好的代码。

```bash
cd ~/cppos-lab/mine
export PATH="/usr/lib/llvm-20/bin:$PATH"
clang++ --version
ld.lld --version
export CPPOS_RV64_CXX_HEADERS="$HOME/cppos-lab/toolchain/usr/riscv64-elf/include/c++/16.2.0"
cmake -S . -B build-02 -G Ninja
cmake --build build-02 --target host_pages
ctest --test-dir build-02 -R '^host\.pages$' --output-on-failure
```

咱们用下划线的 `host_pages` 指定编译哪个程序，用带点号的 `host.pages` 指定 CTest 跑哪项检查。`-R` 后面是匹配测试名的表达式，开头和结尾都限定好了。笔者这次的输出里只有这一项。

```text
    Start 1: host.pages
1/1 Test #1: host.pages .......................   Passed    0.01 sec

100% tests passed out of 1
```

如果您第一次配置时忘了导出头文件路径，后来才在终端里补了 `export`，CMake 缓存里仍然可能是原来的值。请您在 `mine` 里用下面的命令明确改掉缓存，再重跑上面的构建和测试。<RefLink :id="3" preview="CMake 用 -D 创建或更新缓存条目。" />

```bash
cmake -S . -B build-02 -G Ninja \
    -DCPPOS_RV64_CXX_HEADERS="$HOME/cppos-lab/toolchain/usr/riscv64-elf/include/c++/16.2.0"
```

要是您遇到 CTest 找不到测试的提示，可以敲 `ctest --test-dir build-02 -N` 看看注册的名字。要是列出来的名字里连 `host.pages` 都没有，就请检查自己是不是还在用第一站的工具链文件，或者把 `BUILD_TESTING` 关了。咱们把顶层文件换成新版以后，用空的构建目录重新配置，请您给配置命令加上 `-DBUILD_TESTING=ON`。

您再看一眼 CTest 打印的 `host.pages` 那一行。开头的 `1/1` 是 CTest 给咱们报的进度。咱们这回只跑一项，哪怕测试失败了，您在开头看到的也还是 `1/1`。咱们顺着这一行往右看，看到 `Passed` 才是通过了，要是看到 `***Failed` 就是失败了。

可咱们怎么没看到 256 呢？您回头看 `test/pages.cpp` 末尾的 `Check`。最后一页还回去了，`available()` 算出来的空闲页数是不是又回到了 256？咱们让 Linux 上的测试程序核对了这个数，可没让它打印呀。

那咱们能不能让 QEMU 里的内核把空闲页数打印出来呢？眼下咱们留在 `boot/kernel.cpp` 里的 `KernelMain` 还只会打第一站那句招呼。[下一篇请您把借还页的代码放进去](./07-boot-pages.md)，咱们听听内核自己报出来的数。

<ReferenceCard title="参考文献">
  <ReferenceItem :id="1" author="LLVM" title="AddressSanitizer" url="https://clang.llvm.org/docs/AddressSanitizer.html" />
  <ReferenceItem :id="2" author="LLVM compiler-rt" title="AddressSanitizer public interface" url="https://github.com/llvm/llvm-project/blob/main/compiler-rt/include/sanitizer/asan_interface.h" />
  <ReferenceItem :id="3" author="CMake" title="cmake: Generate a Project Buildsystem" url="https://cmake.org/cmake/help/latest/manual/cmake.1.html" />
</ReferenceCard>
