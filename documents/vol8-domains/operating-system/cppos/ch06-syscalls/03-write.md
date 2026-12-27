---
title: "一次 write 最多搬 512 字节"
description: "写出内核的 WriteConsole 和用户侧的 Write、Print，让较长的字符串分几次交给内核。"
chapter: 6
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

# 一次 write 最多搬 512 字节

咱们[刚试过跨页读取](./02-user-address.md)，用户给的两页只要都能读，`Space::read` 就会把要求的字节都复制过来。可要是用户想打一万字节的文字，咱们也在内核的栈上开个一万字节的数组吗？

您打开 `kernel/memory/page_config.h` 算一下，`kKernelStack` 给咱们的 `0x10000` 字节换成十进制也就 65536。进了输出函数，前面那些还没返回的函数占用的栈也不能随便拿来用。笔者打算给一次写入留 512 字节，多了就请用户程序分几次写。咱们在栈上留多大地方，跟串口一行能打的字节数可没关系。

## 用户程序和内核共用一个长度

请您在 `~/cppos-lab/mine/kernel/drivers` 下面新建 `console_config.h`。咱们把长度单独放在这里，用户程序要用这个数的时候只需包含这个头文件，不必把内核的输出函数一起声明进来。

```cpp
#pragma once

#include <stddef.h>

namespace console {
inline constexpr size_t kConsoleChunk = 512;
}
```

同一目录下请您新建 `output.hpp`。咱们接收的是一段有长度的用户数据，哪怕中间夹了个零字节，后面的字节也算在内。内核要知道用户地址属于哪个地址空间，所以咱们还得传进一个 `Space`。

```cpp
#pragma once

#include "kernel/memory/space.hpp"

long WriteConsole(const Space& space, uintptr_t address, size_t size);
```

接着请您新建 `kernel/drivers/output.cpp`。笔者建议您写到 `if` 就停下来想一想，两个条件能不能交换位置？

```cpp
#include "kernel/drivers/output.hpp"

#include <stddef.h>
#include <stdint.h>

#include "kernel/drivers/console.hpp"
#include "kernel/drivers/console_config.h"
#include "kernel/memory/space.hpp"

long WriteConsole(const Space& space, uintptr_t address, size_t size) {
    char text[console::kConsoleChunk];
    if (size > sizeof(text) || !space.read(text, address, size)) {
        return -1;
    }
    for (size_t i = 0; i < size; ++i) {
        Put(text[i]);
    }
    return static_cast<long>(size);
}
```

假如咱们收到的 513 个字节全都能读，`space.read` 知道接收它们的 `text` 有多大吗？您要是把 `space.read` 放在左边，等它复制完了再去比较长度，数组外面已经多写了一个字节。

咱们用的是 C++23 内建的 `||`。只要左边的条件成立，整个表达式的值就已经确定了，右边的表达式连算都不用算。这就是咱们常说的短路求值。所以把大小检查放在左边，过长的请求就连 `read` 都进不去了。<RefLink :id="1" preview="内建逻辑或的求值顺序" />

再看下面的 `Put`，咱们等整段数据到齐才开始输出。假如读到第二页出了错，这次请求的头一个字节也不会打出来。您如果换成内核的 `Print(text)`，事情又麻烦了，恰好写满 512 字节的时候，咱们可没在后面多留一个位置放 `\0`。

您再去 `kernel/drivers/console.cpp` 里看看 `Put`，它每回交给 `rv64::Firmware` 的只有一个字节。假如咱们在用户程序里一次写完 `"hello from user\n"` 的 16 个字节，内核就得调用 16 次旧版 SBI 的打印服务。`Put` 没把固件的返回值带回来，所以这里返回的 16 只表示咱们走完了 16 次 `Put`，没有逐字节确认终端收到了什么。<RefLink :id="2" preview="旧版控制台调用一次接收一个字符" />

## 给用户程序写一个同名的 Print

请您把 `user/runtime/runtime.hpp` 的全文换成下面这样。上回的 `Main` 和 `Exit` 还在，咱们给有明确长度的数据留一个 `Write`，平时要打印的若是字符串就用 `Print`。

```cpp
#pragma once

#include <stddef.h>
#include <stdint.h>

int Main(const char* args);
long Write(const char* data, size_t size);
[[noreturn]] void Exit(int code);
long WriteAddress(uintptr_t address, size_t size);
void Print(const char* text);
```

为什么还多了个 `WriteAddress`？笔者想试试内核能不能拒绝 `0x7fffff` 开始的两个字节。咱们直接递一个整数过去就行了，不必在用户程序里造一个不能正常使用的指针，更不用去读它指向的内容。

请您把 `user/runtime/runtime.cpp` 换成下面两段，第一段写到原来的 `Exit` 为止。咱们用 `reinterpret_cast` 把用户程序手里的指针转成这个目标平台能传递的整数，地址指向的字节还留在原处。

```cpp
#include "user/runtime/runtime.hpp"

#include <stddef.h>
#include <stdint.h>

#include "kernel/abi/syscall.hpp"
#include "kernel/device/rv64/cpu.hpp"
#include "kernel/drivers/console_config.h"

long WriteAddress(uintptr_t address, size_t size) {
    return rv64::Invoke(Call::kWrite, address, size);
}

long Write(const char* data, size_t size) {
    return WriteAddress(reinterpret_cast<uintptr_t>(data), size);
}

[[noreturn]] void Exit(int code) {
    for (;;) {
        rv64::Invoke(Call::kExit, code);
    }
}
```

您看 `Write` 到这里就写完了。哪怕您传进去的长度是 513，它也只会向内核提一次写 513 个字节的请求，咱们刚写的内核函数自然会返回 -1。那平时打印字符串还得自己数一遍有多长吗？咱们接着在文件末尾写个 `Print` 来干这个活。

```cpp
void Print(const char* text) {
    while (*text != '\0') {
        size_t size = 0;
        while (size < console::kConsoleChunk && text[size] != '\0') {
            ++size;
        }
        const long kWritten = Write(text, size);
        if (kWritten <= 0) {
            return;
        }
        text += kWritten;
    }
}
```

咱们拿 512 个 `x` 后面跟一个换行的字符串走一遍。内层循环把 `size` 数到 512 的时候就停了，您看 `&&` 左边的条件已经不成立了，所以这一轮连 `text[512]` 都没读。等内核返回了 512，咱们把 `text` 向后挪这么多字节，外层循环才看见刚刚略过去的换行。第二次 `Write` 的长度是 1，回来又往后挪了一个字节，您这才读到了结尾的零。

要是内核返回了零，咱们再拿同一个地址去试，循环就有可能再也走不出去了。返回负数就更不能拿它去移动指针了。所以笔者让 `Print` 遇到非正的结果就直接返回。您如果需要知道有没有写完，咱们得直接用返回 `long` 的 `Write`。

::: warning 请给 Print 一条能读到结尾的字符串
咱们在用户程序里就得读 `*text` 才能决定写多少字节。如果您拿一个没有结尾零的数组试 `Print`，还没等内核收到请求就可能读到数组外面去了。内核的地址检查管不到这几次读取。知道数据的准确长度时，请您用 `Write`。
:::

## 同名的函数会不会重复定义

请您打开 `cmake/rv64.cmake`。咱们这回要找的是给内核建目标的 `add_executable(${kernel} ...)`。您在它的源文件列表里找到 `console.cpp`，咱们把刚写好的 `output.cpp` 添在下一行：

```cmake
        kernel/drivers/console.cpp
        kernel/drivers/output.cpp
```

上面列用户程序的地方咱们还没动，您还得留着 `user/diagnostics/probe.cpp`。

咱们用 WSL2 的 Bash 构建，顺便看看链接以前两个文件里的符号。请您留意两次 `llvm-nm` 分别指向哪个目标的目录。

```bash
cd ~/cppos-lab/mine
export CPPOS_RV64_CXX_HEADERS="$HOME/cppos-lab/toolchain/usr/riscv64-elf/include/c++/16.2.0"
cmake -S . -B build-06 -G Ninja
cmake --build build-06 --target kernel
llvm-nm -C build-06/CMakeFiles/kernel_runtime.dir/user/runtime/runtime.cpp.o | grep ' T Print'
llvm-nm -C build-06/CMakeFiles/kernel.dir/kernel/drivers/console.cpp.o | grep ' T Print'
```

```text
0000000000000000 T Print(char const*)
0000000000000000 T Print(char const*)
```

您看，两个目标文件里还真各有一份 `Print` 的定义。咱们把 `kernel_runtime` 链接到用户程序里，另一个 `console.cpp.o` 则直接参加内核的链接。您还记得第五站的 `.incbin` 吗？内核拿到的是已经链接好的用户 ELF 的文件内容，链接器不会把里面的 `Print` 再当成一份内核函数来链接。

如果您在内核里看到重复定义，请您检查有没有把 `user/runtime/runtime.cpp` 也添进内核的源文件列表。现在您直接在 `kernel.elf` 里找不到 `WriteConsole` 倒也不奇怪，咱们还没调用它，链接时用的 `--gc-sections` 允许丢掉没有用到的函数段。

## 不启动虚拟机，咱们能试试有没有多打一个字节吗

笔者想在内核真正用上 `WriteConsole` 之前，亲眼看看它把什么交给了 `Put`。要是咱们打的是字母还好办，万一里头夹了个零字节，光看屏幕上的字母您哪儿数得准？好在刚才写的 `output.cpp` 里面没有一条汇编指令。它找用户数据用的是咱们在本机上跑过的 `Space`，交给设备的时候只调了一个 `Put`。那咱们能不能给本机实验单独写个 `Put`，每次记录一个字节？

请您在 `~/cppos-lab/lab/ch06` 新建 `output-test.cpp`。这回咱们自己实现 `Put`，所以只包含内核声明它的头文件，编译时不带调用固件的 `console.cpp`。您写到 `Put` 的右大括号就停一停：

```cpp
#include <cstdio>

#include "kernel/drivers/console.hpp"
#include "kernel/drivers/output.hpp"
#include "test/check.hpp"

namespace {
size_t count = 0;
}

void Put(char byte) {
    ++count;
    if (count <= 3) {
        std::printf(" %02x", static_cast<unsigned>(static_cast<unsigned char>(byte)));
    }
}
```

咱们把收到的头三个字节用十六进制打出来，后面的就只计数了。`%02x` 里的 2 表示至少占两位，少了就往左边补零。要是用户真的交了个零字节，您就能看见明明白白的 `00`。这里笔者把 `byte` 转成 `unsigned char` 再转成 `unsigned`，是因为咱们想看一个字节本来的数值，传给 `%x` 的又得是它要求的无符号整数。

接着请您在文件后面写一个函数，让咱们每做一次试验就把计数清零。笔者把内核的返回值和实际调用 `Put` 的次数分开打。要是函数告诉咱们写了 3 个字节，实际却只送出去了一个，`result` 和 `calls` 的数字就对不上了。

```cpp
void Try(const Space& space, uintptr_t address, size_t size) {
    count = 0;
    std::printf("size=%zu bytes:", size);
    const auto result = WriteConsole(space, address, size);
    std::printf(" result=%ld calls=%zu\n", result, count);
}

int main() {
    Space space;
    Check(space.create());
    const char data[] = {'A', '\0', 'B'};
    Check(space.map(0x1000, Access::kRead, data, sizeof(data)));
    Try(space, 0x1000, 3);
    Try(space, 0x1000, 512);
    Try(space, 0x1000, 513);
    Try(space, 0x1fff, 2);
    Try(space, 0x1000, 0);
}
```

您要是刚看见 `data` 只有三个字节，后面的 `512` 看着是不是有点吓人？咱们并没有交给 `WriteConsole` 一个指向 `data` 的指针。`Space::map` 已经把源数组的三个字节复制到了新页的开头，剩余的位置也是页池分给咱们的内存。咱们从页首读 512 个字节，哪怕再多读一个凑成了 513 个字节，也没出这一页的范围。这就能把长度超限和地址无效分开试了。

请您回到 WSL2 的手写工程目录，跟上回一样用本机的 Clang 编译。比起上回编译 `address.cpp` 用的命令，咱们这回多带了刚写好的 `kernel/drivers/output.cpp`。

```bash
cd ~/cppos-lab/mine
clang++ -std=c++23 -I. -g -O1 -fsanitize=address,undefined \
    ~/cppos-lab/lab/ch06/output-test.cpp kernel/drivers/output.cpp \
    kernel/memory/pages.cpp kernel/memory/space.cpp test/poison.cpp \
    -o ~/cppos-lab/lab/ch06/output-test
~/cppos-lab/lab/ch06/output-test
```

```text
size=3 bytes: 41 00 42 result=3 calls=3
size=512 bytes: 41 00 42 result=512 calls=512
size=513 bytes: result=-1 calls=0
size=2 bytes: result=-1 calls=0
size=0 bytes: result=0 calls=0
```

您看第一行，咱们从 `0x41` 读到了 `0x00`，再往后还读到了 `0x42`。假如 `WriteConsole` 调的是内核那个遇到零就停的 `Print`，您在 `calls` 那里就只能看到 1。咱们用下标一直读到 `size`，所以零也作为一个普通字节交了出去。

第二行咱们恰好写满数组，`calls` 数到了 512。您要是看到第二行就报 -1，请回去检查 `size > sizeof(text)` 里的大于号，千万别把大于写成了大于等于。第三行只不过多要求了一个字节，结果一次 `Put` 都没调用，它也没有擅自给咱们截成 512。后面您要判断程序是不是分批写成功了，就得知道每一批究竟能得到什么结果。

笔者还特地把后两行放到一起。咱们从 `0x1fff` 开始要求两个字节，第二个字节落在没映射的页上，所以得到 -1。咱们要求零个字节的时候，地址在允许的范围里，本来就没什么要输出的，所以返回的是零。您光看 `calls` 两次都是零，可分辨不出请求是成功了还是失败了。

## 如果内核只肯收一部分

目前咱们写的内核要么把一批字节送完，要么返回错误。可您回头看看 `Print` 里的 `text += kWritten`，为什么笔者不直接写 `text += size`？咱们可以单独把用户运行库拿到本机，给它配一个每次最多接受两个字节的 `EnvironmentCall`，看看两种写法会有什么差别。

请您在实验目录新建 `short.cpp`。这里咱们只模拟 `Invoke` 调用的普通函数，不会在您的电脑上执行 RISC-V 的 `ecall`。为了不和 `boot/user.cpp` 搅在一起，本机程序的入口就用小写的 `main`。

```cpp
#include <cstdio>

#include "kernel/device/rv64/cpu.hpp"
#include "user/runtime/runtime.hpp"

namespace rv64::detail {
extern "C" long EnvironmentCall(uintptr_t first, uintptr_t second, uintptr_t,
                                uintptr_t number) {
    if (number != static_cast<uintptr_t>(Call::kWrite)) {
        return -1;
    }
    const auto* text = reinterpret_cast<const char*>(first);
    const int n = second > 2 ? 2 : static_cast<int>(second);
    std::printf("asked=%zu got=%d text=%.*s\n", static_cast<size_t>(second), n, n, text);
    return n;
}
}

int main() {
    Print("abcde");
}
```

这里怎么又能把整数直接转成指针了？因为这回咱们从头到尾都在同一个 Linux 程序里，`Write` 把指针转成了整数，普通函数收到的也是这个程序自己刚交出来的地址。您千万别把这里的写法搬回内核。前一篇咱们故意造出两张页表读到不同字母，就是为了分清两种情形。

```bash
cd ~/cppos-lab/mine
clang++ -std=c++23 -I. ~/cppos-lab/lab/ch06/short.cpp user/runtime/runtime.cpp \
    -o ~/cppos-lab/lab/ch06/short
~/cppos-lab/lab/ch06/short
```

```text
asked=5 got=2 text=ab
asked=3 got=2 text=cd
asked=1 got=1 text=e
```

第一次咱们请求了五个字节，对方只收了两个。要是您直接按请求量挪五个位置，`text` 就已经到了字符串末尾，后面的 `cde` 全丢了。现在咱们按实际返回量挪了两个位置，下一轮的头一个字母正好是 `c`。至于请求方凭什么能相信返回量没有超过请求量，那就要靠咱们写内核的人把约定守好了。

您还可以把 `short.cpp` 里的 `return n;` 换成 `return 0;`。这里咱们故意让模拟函数说一个字节都没收下，所以要以返回值为准，打印出来的 `text=ab` 只表示它看到了哪些内容。请您用上面的命令再编译运行一次，这回还能看到第二次请求吗？试完以后请您把 `return n;` 改回来。

## 为什么两边都要管长度

刚才咱们已经让 `Print` 每回最多找出 512 个字节了。那内核里还要不要留 `size > sizeof(text)`？您想想第一篇咱们是怎么让 `probe` 发出写请求的。当时连 `Print` 的声明都没有，咱们照样能直接给 `Invoke` 传一个长度。要是您把那个 16 改成一万，谁能在用户程序里把它拦下来呢？可内核栈上的数组究竟能放多少，只有写这个函数的人知道。咱们在用户程序里做的分批方便了正常调用，内核这一头的判断却必须对所有来源的请求都管用。

那咱们只给内核一个指针，让它自己分批行不行？这样用户程序连字符串的长度都不必数了。您拿刚才的 `A`、零和 `B` 想想，要是咱们只传指针，就得再约定一个表示结束的字节。对普通的问候语这倒也没什么，对中间允许有零的内容就麻烦了。现在咱们让 `Write` 只认调用者给的字节数，等要写字符串了，用户运行库再替咱们找结尾。

还有一个差别要等您真的写一段很长的文字才看得出来。假如头一批的 512 个字节都写出去了，下一批却读不到了，咱们这次 `Print` 有没有把整条消息发出去？没有。那头一批发出去的 512 个字节能不能收回来？也不能。咱们说读完才能开始输出，指的是一次 `WriteConsole`。一次 `Print` 可是能调好几次 `Write` 的。您还记得上回分两次往两页里写字母吗？第二次 `write` 失败了，头一次写进去的 `X` 可还在呢。

这里笔者说的下一批读不到，究竟是谁读不到呢？要是您给 `Print` 的字符串本来就没有可访问的结尾，用户程序自己数长度的时候就可能出错了，内核压根儿没收到下一次的请求。咱们要单独验证内核能否拒绝坏地址，还是用 `WriteAddress` 直接把地址的整数值交过去。

本机试验里的 `return n` 用的是普通函数返回。换回 RISC-V 的 `ecall`，咱们还得想办法让[正在等待结果的用户程序接着执行](./04-resume.md)。

<ReferenceCard title="参考文献">
  <ReferenceItem :id="1" author="ISO C++ Working Group" title="C++ working draft: Logical OR operator" url="https://eel.is/c++draft/expr.log.or" />
  <ReferenceItem :id="2" author="RISC-V International" title="SBI v3.0: Console Putchar" url="https://docs.riscv.org/reference/sbi/v3.0/ext-legacy.html" />
</ReferenceCard>
