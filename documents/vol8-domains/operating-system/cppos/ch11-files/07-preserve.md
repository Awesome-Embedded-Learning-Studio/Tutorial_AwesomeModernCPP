---
title: "保存失败不动旧内容，再读还是原来那份"
description: "在同一份 note 上分别试过长写入和越界地址，检查文件长度与每个字节，再把八个位置用尽试一次改写。"
chapter: 11
order: 7
tags: [host, cpp-modern, beginner, 实战]
difficulty: beginner
platform: host
cpp_standard: [23]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 保存失败不动旧内容，再读还是原来那份

咱们把[上一回串口里的几行字](./06-read-only.md)再拿出来看一下：

```text
hello from RAM
write: save failed
hello from RAM
```

要是笔者只给您看这三行，您大概会觉得咱们已经试过了，第二次没写成也照样能读回原来的字。可您打开 `user/diagnostics/parent.cpp` 看看，失败的那次给的是 `hello denied`，两次读的却都是 `note`。咱们试出来的是拿程序的名字去保存会失败，旁边的 `note` 还能读。要是咱们给 `note` 自己写了半截才失败，刚才的程序还真看不出来。

笔者想请您从头到尾只用 `note` 这个名字。在 Ubuntu 里咱们给它存一份中间带零的内容，再让同一个文件的第二次保存失败。等您把 `note` 读回来，长度得跟第一次写入的一样，连零后面的字母也不能变。回到自己的内核里，咱们就用 `write` 已经存好的 `hello from RAM` 再试一遍。

## 咱们得让哪一句失败

请您回到手写工程，咱们打开 `kernel/fs/ramfs.cpp`。笔者建议您从 `storage_[entry.slot][i]` 这一行倒着找，看看哪些地方还来得及返回 `-1`。咱们是从已经写好一份 `note` 的时候开始看的，所以这次 `index_of` 能找到这个名字，目录项里的 `external` 也是空指针。

```bash
export PATH="/usr/lib/llvm-20/bin:$PATH"
export CPPOS_RV64_CXX_HEADERS="$HOME/cppos-lab/toolchain/usr/riscv64-elf/include/c++/16.2.0"
cd ~/cppos-lab/mine
less kernel/fs/ramfs.cpp
```

您会发现，就算目录已经满了也没法让这次保存失败。咱们改的是已有文件，根本用不到新的位置。用个不合法的名字也不行，那咱们就没在试原来那个名字了。您再往上看 `write` 开头的条件，咱们可以把长度报成比上限还多一个字节，也可以在要求写入一个字节的同时给个空指针。不管您挑哪一种，函数都该在这里返回 `-1` 了。

那咱们干脆拿 `"x"` 当正文，却把传进去的长度写成 513，反正还没读就会返回嘛。笔者可不太愿意这样写测试。要是哪天咱们把检查挪错了，程序真的去读第 513 个字节，那个数组可没这么长。咱们手头又不差这几百字节，索性真的给它准备一份比上限多一个字节的内容。

## 让下一回读把改过的地方显出来

请您按 `q` 回到终端，在咱们的实验目录里新建 `preserve.cpp`。咱们这次只用 `RamFs` 和前面写好的 `Check`，所以不用启动模拟器。下面是完整的 Ubuntu 小程序，咱们用 C++23 编译。

```bash
cd ~/cppos-lab/lab
nano preserve.cpp
```

```cpp
#include <cstdio>
#include <cstring>

#include "kernel/fs/ramfs.hpp"
#include "test/check.hpp"

namespace {
constexpr char kOriginal[] = {'x', '\0', 'y'};

void verify(const RamFs& files)
{
    char out[] = {'!', '!', '!', '!'};
    const int n = files.read("note", out, sizeof(out));
    Check(n == 3);
    Check(std::memcmp(out, kOriginal, sizeof(kOriginal)) == 0);
    Check(out[3] == '!');
    std::printf("note: %d bytes, %c %d %c, next: %c\n", n, out[0], out[1], out[2], out[3]);
}
}

int main()
{
    RamFs files;
    Check(files.write("note", kOriginal, sizeof(kOriginal)) == 3);
    verify(files);
    char large[fs::kFileSize + 1]{};
    large[0] = 'Z';
    Check(files.write("note", large, sizeof(large)) == -1);
    verify(files);
    Check(files.write("note", nullptr, 1) == -1);
    verify(files);
    char small[] = {'!', '!'};
    Check(files.read("note", small, sizeof(small)) == -1);
    Check(small[0] == '!' && small[1] == '!');
    Check(files.write("note", large, fs::kFileSize) == static_cast<int>(fs::kFileSize));
    Check(files.find("note").size == fs::kFileSize);
    std::puts("512 accepted, 513 refused");
}
```

咱们来编译一下。要是您看到编译器报错说找不到 `test/check.hpp`，不妨看看自己是不是还在上回的 `lab/readonly` 里面。只有回到了 `lab`，`-I../mine` 指的才是跟 `lab` 并排的手写工程。

```bash
cd ~/cppos-lab/lab
clang++ -std=c++23 -I../mine preserve.cpp ../mine/kernel/fs/ramfs.cpp -o preserve
./preserve
```

笔者这里有三行长得一模一样，分别是写完原件以后、交了 513 字节以后和交了空指针以后读到的结果：

```text
note: 3 bytes, x 0 y, next: !
note: 3 bytes, x 0 y, next: !
note: 3 bytes, x 0 y, next: !
512 accepted, 513 refused
```

您看 `verify` 里面，咱们每回都重新拿一个填了感叹号的数组去接。假如您一直用上回装过原件的数组，下一次 `read` 光把长度报对了，一个字节都没复制会怎么样？数组里留着的恰好就是正确答案，咱们拿它去比当然也能通过。换成感叹号的数组以后，哪怕只漏掉了一个字母，咱们也能看出来。

那咱们明明只想读三个字节，怎么还留了第四个位置？您要是写 `read` 的时候顺手替调用的人补了一个零，前三个字节是正确的，返回的也可以是 3，可第四个位置的感叹号就没了。笔者想把多写一个字节的错误也试出来。咱们给的是够大的数组，所以就算程序真多写了一个字节，也还在测试准备的范围内。

您再看看为什么这里用 `std::memcmp`。假如咱们把零后面的 `y` 换成 `z`，拿比较 C 字符串的函数来比，碰到零就结束了。咱们明确给了 `sizeof(kOriginal)`，所以连最后一个字母也得比。笔者在初始化数组的时候逐个写出了三个字符，数组的大小就是 3。您如果改成 `constexpr char kOriginal[] = "x\0y";`，C++23 还会给它加上末尾的零，那 `sizeof` 就是 4 了。<RefLink :id="1" preview="按指定字节数比较内存内容。" /><RefLink :id="2" preview="字符串字面量可以内含零，数组还有末尾的零。" />

咱们在最后特意让同一个 `large` 数组再来了一回，只不过给的是 512。您要是把 `size > fs::kFileSize` 写成了大于等于，前面两次拒绝都能按咱们期望的发生，偏偏到了 512 就过不去了。检查上限的时候，笔者一般会把刚好装得下的那一次也留着，免得连正确的输入也给拒绝了。

## 把长度提前改了会怎么样

光看通过的结果有点没意思，咱们试着让测试失败一次。请您在 Ubuntu 里另复制一份 `ramfs.cpp` 到实验目录，下面编译命令的最后一个源文件也得换成副本。要是您以前做过这个实验，就给副本换个没用过的名字，免得覆盖前面做过的改动。

```bash
cd ~/cppos-lab/lab
cp -i ../mine/kernel/fs/ramfs.cpp early.cpp
nano early.cpp
```

在副本的 `int RamFs::write(...)` 左花括号后面、原来检查参数的第一句以前，您暂时插进下面这几行。笔者只想模拟一个人打算替换旧内容，所以找到了原来的可写文件，还没检查参数就把长度清成了零。后面本来的检查和复制都不要删。

```cpp
    if (valid_name(name)) {
        const auto old = index_of(name);
        if (old != count_ && entries_[old].external == nullptr) {
            entries_[old].size = 0;
        }
    }
```

```bash
clang++ -std=c++23 -I../mine preserve.cpp early.cpp -o early
./early
```

第一回咱们成功写入三个字节，原来的函数在复制以后又把长度改成了 3，所以第一次 `verify` 还能过去。等第二回咱们给了一份太长的内容，函数已经把长度清成了 0，随即发现放不下就返回了 `-1`。您看，检查返回值的那一行还是对的，可紧跟着的 `verify` 里，`Check(n == 3)` 就过不去了。`Check` 报出来的文件和行号指向的是发现问题的地方，咱们刚才改坏的那一句却在另一个文件里。

::: warning
这一次咱们有意让 `Check` 终止程序，您看到 `check failed` 就可以回到原来的 `./preserve` 再跑一遍了。您可别把 `early.cpp` 放回手写工程。哪怕原来的三个字节还留在数组里，长度已经改成了零，调用的人就再也读不到它们了。
:::

## 用户交来的地址也可能有问题

现在请您想一下，刚才 513 个字节的例子，咱们如果移到用户程序里去做，能不能试到同一行代码？您打开 `kernel/fs/files.cpp`，`TransferFile` 的开头就有一句 `kSize > sizeof(data)`。这次内核连文件的名字都不用取，就把请求退回去了。咱们在 Ubuntu 上单独试目录，正好能查到被这一层挡在后面的代码。

可咱们要是在 Ubuntu 里直接调 `files.write`，又试不到内核会怎么处理用户给错的地址。所以咱们再弄一份副本，让自己的 `parent` 去交一次长度合适、地址却越过上界的请求。您要是还记得第三篇，咱们在那里试过读文件时往用户的内存里放不下，这回咱们倒过来试试写文件时取不全正文会怎么样。

```bash
cd ~/cppos-lab
mkdir lab/save-again && cp -R mine/{CMakeLists.txt,base,boot,cmake,kernel,scripts,test,user} lab/save-again/
cd ~/cppos-lab/lab/save-again
pwd
nano user/diagnostics/parent.cpp
```

请您确认这是个新建成功的实验目录。咱们在 `parent.cpp` 开头原来的头文件旁边加上下面这几行。笔者要用 `Invoke` 直接传地址的数值，所以把前面用户调用那一小段也包含进来。

```cpp
#include "kernel/abi/syscall.hpp"
#include "kernel/device/rv64/cpu.hpp"
#include "kernel/fs/fs_config.h"
#include "kernel/memory/page_config.h"
```

您找到 `Print("file round-trip ok\n");`，在它和 `return 0;` 之间加上下面的代码。咱们刚才已经让 `write` 写过 `note` 了，这里就拿刚写进去的内容当原件。笔者没有另写一个 `SaveAddress`，因为咱们只在这个实验里需要给一个不能正常读完的地址。

```cpp
    constexpr char kExpected[] = "hello from RAM";
    constexpr char kName[] = "note";
    char large[fs::kFileSize + 1]{};
    char out[fs::kFileSize]{};
    const auto unchanged = [&]() {
        if (Load(kName, out) != static_cast<long>(sizeof(kExpected) - 1)) {
            return false;
        }
        for (size_t i = 0; i < sizeof(kExpected) - 1; ++i) {
            if (out[i] != kExpected[i]) {
                return false;
            }
            out[i] = '!';
        }
        return true;
    };
    if (!unchanged() || Save(kName, large, sizeof(large)) != -1 || !unchanged()) {
        return 1;
    }
    const long result = rv64::Invoke(Call::kSave, reinterpret_cast<uintptr_t>(kName),
                                     memory::kUserTop - 2, 3);
    if (result != -1 || !unchanged() || !run_child("cat", kName)) {
        return 1;
    }
    Print("old note survived both saves\n");
```

您要是还不太熟悉 `[&]()` 这个写法，就把 `unchanged` 看成咱们给这段检查起的名字。您每调用一次 `unchanged()`，就用外面的 `out` 数组再读一遍。咱们比完一个字母顺手把那个位置改成感叹号，这样下回读的时候，接收数组里就没有上一次的正确答案了。`sizeof(kExpected) - 1` 是咱们实际写入的 14 个字节，末尾的零别算进去。

咱们第二回故意送进去的长度只有 3，既没有超出临时数组的大小，名字也顺利取到了。等内核去找正文的时候，才发现从 `kUserTop - 2` 开始已经没有三个字节的地方了。您现在回去看 `TransferFile` 的问号左边，`caller.space.read` 就是在这里返回了 `false`，右边那个改文件的函数压根没有机会跑。

```bash
cmake -S . -B build-11 -G Ninja
cmake --build build-11 --target check
tail -n 4 build-11/kernel.elf.serial.log
```

笔者这里最后几行是：

```text
file round-trip ok
hello from RAM
old note survived both saves
all processes reaped, free pages: 256
```

请您留意，这一次 `hello from RAM` 在 `file round-trip ok` 的后面。要是您看见的只有前面的两回，请您核对自己打开的记录是不是副本里的。要是刚过 `file round-trip ok` 就停了，您可以在 `rv64::Invoke` 以前加一句 `Print("long save checked\n");`，这样就知道是第一回过长的检查没办好，还是取用户地址的那一回出了问题。

## 还有八个位置都用完的时候

咱们回到 `~/cppos-lab/mine`。请您再看一眼 `test/ramfs.cpp` 里的 `check_capacity`。这里用足了八行存储区，每一行都写满了 512 字节，最后一个字节用的是各自名字的第一个字母。咱们回头拿每个名字去查，最后一个字节就能告诉咱们有没有两个文件用到了同一行。要是您给八个文件写的全是零，咱们把行号弄错了说不定都看不出来。

这时您给它一个新名字 `overflow`，`write` 返回的就该是 `-1`。紧接着咱们还得用 `find` 看这个名字有没有留在目录里。要是您在检查空位以前就调用 `append`，此时连目录项都已经用光了，咱们就会写到目录数组的外面去。可您再拿 `ok` 去改第一份文件试试，咱们照样能读回刚写进去的两个字节。明明一个空位都没有了，为什么还能写？因为咱们改的是已有文件，用的还是头一次写入时分给它的那一行。

现在请您在手写工程里把整站跑一遍。笔者用来核对下面输出的是 WSL2 里的 Arch Linux，编译和链接用的是 Clang 和 LLD 23.1.7，构建用的 CMake 是 4.5.2。笔者这里还用了 QEMU 11.2.0 和 OpenSBI 1.8.1。您在 Ubuntu 24.04 里继续用第一站装好的 LLVM 20 就行，程序编号和耗时不用照着笔者的数去调。

```bash
cd ~/cppos-lab/mine
cmake -S . -B build-11 -G Ninja -DBUILD_TESTING=ON
cmake --build build-11 --target check
tail -n 6 build-11/kernel.elf.serial.log
```

笔者这里 `host.ramfs` 和 `host.line` 都跑到了，后面还有两份内核的启动测试，CTest 报的是：

```text
100% tests passed out of 8
```

您在 Ubuntu 24.04 用 CTest 3.28.3 时，末行的统计可能写成 `100% tests passed, 0 tests failed out of 8`。咱们只看是不是八项都过了，不必让标点也跟上面的输出一样。

如果您只跑到了七项，咱们用 `ctest --test-dir build-11 -N` 列一下名字，看看是不是少了后来加进去的 `host.line`。如果您看见了八项，偏偏两份内核都在找同一句旧的目录内容，请您检查 `mine/test/boot.cmake` 有没有把 `cat` 和 `write` 加进程序名那一行。您也得核对一下第二次读文件的消息有没有漏写。

咱们这里能保住旧内容，有个很实际的条件。您顺着保存文件的代码往下看，凡是能向调用者报告失败的检查，都在动原文件以前做完了。后面就是把准备好的字节写进固定数组，再记下写进去的长度。您要是换成写硬盘，设备偏偏写到一半才报错，咱们就得另想办法了。咱们也没有在这里试多个处理器同时修改同一个文件，更没有断电以后恢复文件的本事。

## 下一站从哪一份工程接着写

您现在要留的是 `~/cppos-lab/mine`。请您打开 `user/diagnostics/parent.cpp`，看看 `directory ok` 以后是不是依次启动了 `write`、`cat`、试写 `hello` 的 `write` 和再读 `note` 的 `cat`。等 `file round-trip ok` 打完了，咱们就该 `return 0;` 了。如果您临时试过两个空格，请您把正文恢复成 `hello from RAM`。额外列目录的那回 `ls` 也已经换成了 `cat`，别删掉 `directory ok` 以前原有的那回 `ls`。

咱们在 `lab` 下面做的改动都留在那里。您要是一直按副本做的实验，手写工程里的代码就用不着再恢复。请您把扩充过的 `test/ramfs.cpp` 和新加的 `test/line.cpp` 都留下，也别漏了测试名单里的 `ramfs` 和 `line`。下回咱们从串口拿到一整行文字，就要用上刚才分文件名的 `Command`，原来检查空格的测试还得接着跑。

您再看一眼 `test/boot.cmake`，里面应该还能找到夹在两次 `hello from RAM` 中间的 `write: save failed`。前面为了看零字节让 `cat` 在写入以前读文件，您应该只在 `lab/cat-bytes` 的实验记录里看到那次 `cat: read failed`。等下一站咱们写好了接收输入的代码，再去换原来的启动程序和串口测试。

现在您想把 `hello from RAM` 换成自己随手写的一句话，还得打开 `parent.cpp` 改掉传给 `write` 的参数，改完了还得再编一回内核。笔者也嫌麻烦了。下一站咱们[写一个自己的 Shell](../ch12-shell/index.md)，让程序等您从串口把这句话敲进去。

<ReferenceCard title="参考文献">
<ReferenceItem :id="1" author="cppreference" title="std::memcmp" url="https://en.cppreference.com/w/cpp/string/byte/memcmp.html" />
<ReferenceItem :id="2" author="cppreference" title="String literal" url="https://en.cppreference.com/w/cpp/language/string_literal.html" />
</ReferenceCard>
