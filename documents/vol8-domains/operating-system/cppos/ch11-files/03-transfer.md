---
title: "Save 和 Load 把字节搬进搬出"
description: "约定文件系统调用的参数，用调用进程的页表检查名字与内容，再从用户态试一次越过栈顶的读取。"
chapter: 11
order: 3
tags: [host, cpp-modern, beginner, 实战]
difficulty: beginner
platform: host
cpp_standard: [23]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# Save 和 Load 把字节搬进搬出

咱们[在 Ubuntu 上试过读写](./02-storage.md)以后，笔者想把那个试验程序里的 `files.write("note", text, 3)` 搬到用户进程里来。您试着把这句写进 `parent` 就会发现，连开头的 `files` 都找不到。咱们要是在 `parent` 里补一句 `RamFs files;`，倒是有了一个对象，可等 `cat` 自己也补上这么一句，您说它俩读写的是哪一个目录呀？

咱们得请内核去用 `Kernel` 里的 `files_`。上回咱们让内核往串口写字，得告诉它从哪个地址开始取、要取多少字节。这次咱们再把文件名交过去，内核就知道该把这些字节存到哪个文件里了。那读文件的时候呢？地址和字节数咱们还得给，不过这回给的是用来接收内容的数组。等内核办完了，咱们再问它实际读到了几个字节。

## 咱们再占两个调用号

请您回到 WSL 的 Ubuntu 终端。咱们还用前面配置好的 C++23 工程，您如果换了一个窗口，别忘了把下面的环境变量也设回来。

```bash
export PATH="/usr/lib/llvm-20/bin:$PATH"
export CPPOS_RV64_CXX_HEADERS="$HOME/cppos-lab/toolchain/usr/riscv64-elf/include/c++/16.2.0"
cd ~/cppos-lab/mine
nano kernel/abi/syscall.hpp
```

咱们在 `Call` 的 `kList` 和 `kInvalid` 中间插入下面两行。第 0 号的 `kWrite` 得给原来的串口输出留着，过两篇您会看到，咱们要在同一个程序里既读文件又写串口。

```cpp
    kLoad    = 9,
    kSave    = 10,
```

假如咱们要保存 `abc`，用户程序里的写法就是 `Save("note", "abc", 3)`。这里 `note` 是以零结尾的名字，咱们没另外传名字的长度。可后面的数据就按 3 个字节算，您给 `a` 和 `c` 中间塞上一个零也一样。等您要读回来，咱们就写 `char out[8];`，把准备好的数组交给 `Load("note", out)`。笔者把同一组寄存器在两次调用里装的东西写在一起，您对着看一下。

| 进入内核时 | 保存文件 | 读取文件 |
| --- | --- | --- |
| `a7`，也就是 `args.call` | `kSave`，10 | `kLoad`，9 |
| `a0`，也就是 `args.first` | 名字的用户地址 | 名字的用户地址 |
| `a1`，也就是 `args.second` | 数据从哪里来 | 数据放到哪里去 |
| `a2`，也就是 `args.third` | 要保存的长度 3 | 接收数组的容量 8 |

您看最后这一行就知道，咱们不能总把第三个参数原样返回去。刚才只写了 3 个字节，您拿了一个能装 8 个字节的数组来，读完以后拿到的也应该是 3。要是内核给您回了个 8，后面那 5 个位置到底是什么内容，写文件的人可不知道。

## 让用户程序能这样调用

您打开 `user/runtime/runtime.hpp`，在 `#include <stdint.h>` 的后面另起一组加上 `#include <span>`。咱们把读写文件用的声明加在 `List()` 的声明后面：

```cpp
long              Load(const char* name, std::span<char> output);
long              Save(const char* name, const char* data, size_t size);
```

咱们还要做个地址越界的小实验，所以请您在原来的 `WriteAddress` 声明后面再加上一行。它接收的是地址的数值，做实验的时候咱们就不用拿一段本来就不存在的对象去凑一个数组了。

```cpp
long LoadAddress(const char* name, uintptr_t address, size_t capacity);
```

接下来请您打开 `user/runtime/runtime.cpp`。咱们也要在这里用到 `span`，请您找到原来包含 `stdint.h` 的那一行。咱们空一行再添上 `span`：

```cpp
#include <stdint.h>

#include <span>
```

您再往下找到 `List` 末尾的右花括号。咱们就在这个右花括号和下一个函数 `Yield` 之间写入下面的代码。

```cpp
long LoadAddress(const char* name, uintptr_t address, size_t capacity) {
    return rv64::Invoke(Call::kLoad, reinterpret_cast<uintptr_t>(name), address, capacity);
}

long Load(const char* name, std::span<char> output) {
    return LoadAddress(name, reinterpret_cast<uintptr_t>(output.data()), output.size());
}

long Save(const char* name, const char* data, size_t size) {
    return rv64::Invoke(Call::kSave, reinterpret_cast<uintptr_t>(name),
                        reinterpret_cast<uintptr_t>(data), size);
}
```

咱们这里用的是 C++23。`std::span<char>` 从 C++20 就有了，您可以把它看成一段连续字符的起点和个数。刚才咱们直接传 `out`，它从数组得到了 8 这个数。要是您把数组传给一个只收 `char*` 的函数，等进了函数才想起要算容量，拿 `sizeof` 去量那个指针就晚了。咱们在还知道数组大小的地方把范围交过去，进了 `Load` 直接取 `data()` 和 `size()` 就行。<RefLink :id="1" preview="std::span 引用一段连续的元素，size 返回元素个数。" />

您可能觉得笔者写得不太对称。读文件的时候咱们用了 `span`，怎么写的时候又分开传了？因为待会儿咱们写 `write` 的时候，要从一段参数里挑出文件的正文。既然已经算出了正文的起点和长度，咱们顺手交给 `Save` 就可以了。哪怕您把两边都改用 `span`，到了 `ecall` 以前，咱们还是得把地址和长度分别交给 `Invoke`。

如果您想看寄存器究竟是怎么放的，就看看 `kernel/device/rv64/cpu.hpp` 里的 `Invoke`。咱们写调用的时候把调用号放在最前面，`Invoke` 转交给 `EnvironmentCall` 的时候却把它挪到了第四个参数。您再看同目录下的 `cpu.S`，那句 `mv a7, a3` 就把它放到了上表里的位置。咱们上次留下的三个参数位置这回刚好用完，所以一行汇编也不用补。

## 内核怎么取到文件名

请您打开 `kernel/fs/files.hpp`，在文件末尾的 `ListFiles` 声明后面加上这一行。上回已经包含了进程和目录的头文件，咱们用得上 `Process`。

```cpp
long TransferFile(RamFs& files, const Process& caller);
```

请您打开 `kernel/fs/files.cpp`。这回咱们要用到调用号，请您在原来包含串口头文件的那一行上面添上 `syscall.hpp`：

```cpp
#include "kernel/abi/syscall.hpp"
#include "kernel/drivers/console.hpp"
```

咱们把下面的函数接到文件末尾。笔者故意把两个方向写在了一起，您从 `if (args.call == Call::kSave)` 往上下看，看看咱们要到哪一步才动文件。

```cpp
long TransferFile(RamFs& files, const Process& caller) {
    char         name[fs::kNameSize];
    char         data[fs::kFileSize];
    const auto&  args  = caller.context.args;
    const size_t kSize = args.third;
    if (kSize > sizeof(data) || !caller.space.string(name, args.first, sizeof(name))) {
        return -1;
    }
    if (args.call == Call::kSave) {
        return caller.space.read(data, args.second, kSize) ? files.write(name, data, kSize) : -1;
    }
    const int kRead = files.read(name, data, kSize);
    return kRead >= 0 && caller.space.write(args.second, data, kRead) ? kRead : -1;
}
```

请您拿 `Save("note", "abc", 3)` 走一下。咱们给内核准备的临时数组只有 512 字节，所以咱们得看 `args.third` 有没有超过这个数。再请当前进程的 `space.string` 到用户的地址上去取名字。咱们还是一个字节一个字节地取，看到结尾的零就停。咱们给的是整个 `name` 的大小 16，到了第 16 个字节还没找到零，这次请求就失败了。

那么一个只有空格的名字呢？您去 `Space::string` 里找不到拒绝空格的代码，因为咱们刚才只是在确认，能不能从这个进程的内存里读到一串有结尾的字符。等到了 `RamFs::write`，咱们才按目录的要求检查名字。即使用户程序自己已经检查了一遍，内核也不能指望每个来调用的人都写过同样的检查。

到了正文，咱们可不能再用 `string` 了。假如您交的是 `a`、零、`c`，读到零就停的 `string` 还能读到 `c` 吗？咱们让 `space.read` 从用户那里取足 3 个字节，放到内核的 `data` 里。您看问号右边的 `files.write`，只有前面的 3 个字节都取到了，咱们才会调用它。临时数组放在这次函数调用里就够了，因为上一回咱们已经让目录自己复制内容了。

反过来读文件的时候，咱们让 `files.read` 填内核的临时数组。刚才查到的长度是 3，接下来交给 `space.write` 的也是 3，跟您传进来的 8 已经没关系了。那要是没找到文件呢？这回 `kRead` 里存的是负数，咱们得在它变成无符号的长度以前停住。您顺着 `&&` 往右看，只有左边的 `kRead >= 0` 成立，咱们才去动用户的内存。

::: warning
您要是把 `space.read` 和 `space.write` 的方向记混了，就问自己现在要动的是谁的内存。咱们保存文件时要读用户的内存，取回文件时反倒要写用户的内存。别把用户给的数字转成内核指针直接读写，哪怕两边的地址打印出来一样也不行。
:::

## 偏偏最后一个字节放不下

请您到 `kernel/memory/space.cpp` 里看一下以前写的 `Space::check`。咱们从 `address` 开始一直检查到这次要用的范围结束。碰到跨页的情形，查完头一页的权限还不够，咱们得接着查下一页。每一页咱们都得看它的页表项是否允许用户访问，内核往回写的时候还得检查这一页的可写位。如果您忘了这些位的意思，可以对着 MIT 课上的页表图再看一下。<RefLink :id="2" preview="RISC-V 页表项中的用户访问位和读写权限。" />

笔者想请您特别看一下那个减法。咱们已经排除了起点大于等于 `kUserTop` 的情形，再拿剩下的 `kUserTop - address` 去跟长度比。假如您从 `kUserTop - 2` 开始写，您只剩下两个位置，第三个字节就出去了。咱们拿剩下的位置跟长度比，免得把一个特别大的长度和地址加起来，得到一个绕回去的小数。

您再看 `Space::write`，咱们查完了整段才去按页复制。所以哪怕文件有 3 个字节，您只在上界前给它留了两个位置，咱们也不会写了两个才报错。那要是您把容量报成 513 呢？就算文件里的内容只有 3 个字节，咱们也进不了 `files.read`。您回到 `TransferFile` 开头看一眼，咱们还没查文件就拿容量跟临时数组的大小比过了。底下的 `RamFs::read` 本身可没有给接收数组定这么个上限。

## 让分派函数找到咱们

请您在 `kernel/core/dispatch.cpp` 里找到 `Kernel::system_call`，在 `case Call::kInvalid:` 之前插入下面的代码。上面的 `kList` 已经有了自己的 `return`，您别把新代码写到那个 `return` 前面去。

```cpp
    case Call::kLoad:
    case Call::kSave:
        args.first = TransferFile(files_, caller);
        return;
```

咱们给两个调用号用了同一段处理代码。您别在 `kLoad` 后面又添一个 `break`，要不然它就走到 `switch` 后面报失败去了。这里还有个时机的问题，`args.first` 进来的时候装着文件名的地址，咱们得等 `TransferFile` 用完它，才能把返回值写回原来的位置。

现在您可以编译了。咱们还没加新的程序，上一站的启动检查应该仍然能用。要是编译器说找不到 `Call` 里的 `kSave`，您看看自己有没有改到参考工程里的同名头文件。要是到了链接时还找不到 `TransferFile`，咱们就核对声明和定义里的 `const Process&`，再看定义有没有写到别的函数里去。

```bash
cd ~/cppos-lab/mine
cmake --build build-11 --target check
```

## 让一个用户程序真的调一回

原来的测试里没人调用 `Save` 和 `Load`，咱们还得试一回。笔者把实验留在副本里，免得 `parent` 提前写好了 `note`，影响咱们观察第一次写入。您在 Ubuntu 里按下面的命令复制自己的源码，别带上已有的构建目录。要是 `mkdir` 报目录已经有了，请您给副本换个新名字，下面的路径也跟着换。

```bash
cd ~/cppos-lab
mkdir lab/transfer && cp -R mine/{CMakeLists.txt,base,boot,cmake,kernel,scripts,test,user} lab/transfer/
cd ~/cppos-lab/lab/transfer
pwd
nano user/diagnostics/parent.cpp
```

请您确认 `pwd` 打印的路径末尾是 `lab/transfer`。咱们要在副本的 `parent.cpp` 里用到 `memory::kUserTop`，请您在文件开头包含 `runtime.hpp` 的那一行上面添上这一行：

```cpp
#include "kernel/memory/page_config.h"
```

请您再到 `Main` 末尾找一下 `Print("directory ok\n");`。咱们把下面这段代码插在这句打印和原来的 `return 0;` 之间。

```cpp
    char out[8]{};
    if (Save("note", "abc", 3) != 3 || Load("note", out) != 3 ||
        out[0] != 'a' || out[1] != 'b' || out[2] != 'c') {
        return 1;
    }
    if (LoadAddress("note", memory::kUserTop - 2, 3) != -1) {
        return 1;
    }
    Print("transfer and range ok\n");
```

咱们这回故意把容量说成 3。要是您给的是 2，`files.read` 发现整份文件放不下就直接返回了，根本轮不到检查那个地址。您看，为了试到后面那句 `space.write`，连给前一个函数的数字都得挑一下。

```bash
cmake -S . -B build-11 -G Ninja
cmake --build build-11 --target run
```

笔者这里在串口末尾看见了：

```text
directory ok
transfer and range ok
all processes reaped, free pages: 256
```

要是您看到 `panic: initial process failed`，咱们就在两段 `if` 中间放上一条 `Print("read back ok\n");`。等您重新编译运行以后，如果串口上连刚加的这行字都没有，咱们就分别查保存和正常读取的返回值。看见了这行字才失败，您再去核对地址上界和最后一次读取的长度。

实验做完请您敲 `cd ~/cppos-lab/mine`。下一篇咱们[让父进程启动 write](./04-write.md)，不再让 `parent` 自己包办保存和读取了。

<ReferenceCard title="参考文献">
<ReferenceItem :id="1" author="cppreference" title="std::span" url="https://en.cppreference.com/w/cpp/container/span.html" />
<ReferenceItem :id="2" author="MIT 6.1810" title="Virtual memory" url="https://pdos.csail.mit.edu/6.1810/2024/lec/l-usingvm.pdf" />
</ReferenceCard>
