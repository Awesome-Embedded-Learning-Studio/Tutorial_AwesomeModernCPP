---
title: "让 worker 自己核对进程号"
description: "给两个 worker 传入不同的启动参数，跟着用户 ELF 的反汇编找到 Yield 返回后核对进程号的代码。"
chapter: 7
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

# 让 worker 自己核对进程号

[上回](./04-round-robin.md)咱们在表里轮了五次，拿到了 `1 2 1 2 1`。笔者还有点不放心。您想，假使咱们选人的时候次次选对，到了恢复寄存器的时候却马虎了一回，前面那个 Ubuntu 小程序能看出来吗？它连一条用户指令都没跑过呢。

所以这回咱们请用户程序自己做个检查。您往下写的时候不妨想一想，既然咱们已经打算在串口上写 `A` 和 `B`，还要特意向内核问一次编号干什么？

## A 是名字，还是进程号？

您把上回 `Kernel::run` 的开头找出来，咱们给它传进来的 `initial` 一会儿就写成 `"worker"`。您把这个名字代进去看看，两次调用差的地方就这么一点：

```cpp
tasks_.spawn(kImage, initial, "A")
tasks_.spawn(kImage, initial, "B")
```

这两行只是笔者从 `Require` 里抽出来的表达式，您不用加到工程里。两次咱们拿的是同一份 `kImage`，进程表里 `name` 那个数组收到的也都是 `worker`。可咱们给用户程序起的两个小名 A 和 B 却是跟着第三个参数走的。前面您在 `hello` 的两份栈里读出的两个字母就是这么来的。

假如笔者偷偷把第三个参数都写成了 `"A"`，您在串口上就会看见两回 `A: running`，可进程表里的编号照样是 1 和 2。反过来您在 Ubuntu 里单写一个小程序，连着打印四行带字母的字符串，照样能把 A 和 B 排得整整齐齐呀。所以咱们还想知道，头一回说话的那个进程从 `Yield` 回来以后，再问一次内核拿到的还是自己的编号吗？

请您在 WSL 的 Ubuntu 里给 `worker` 新建一个目录。因为咱们专门拿它来查内核有没有把进程恢复对，所以就跟平时要用的命令分开放。

```bash
cd ~/cppos-lab/mine
mkdir -p user/diagnostics
nano user/diagnostics/worker.cpp
```

```cpp
#include "user/runtime/runtime.hpp"

int Main(const char* args) {
    const long kPid = GetPid();
    Print(args);
    Print(": running\n");
    if (kPid <= 0 || Yield() != 0 || GetPid() != kPid) {
        return 1;
    }
    Print(args);
    Print(": resumed\n");
    return 0;
}
```

写完了笔者想请您回到 `boot/user.cpp` 里看看。咱们在 Ubuntu 上写 C++ 程序用的是 `main`，怎么到了这里就成了大写的 `Main`？这儿压根就没有 Ubuntu 平常替咱们准备的那一套启动代码。进这个 ELF 的时候，咱们走的是自己写的入口：

```cpp
extern "C" [[noreturn]] void UserStart(const char* args) {
    Exit(Main(args));
}
```

上回装载器把用户栈上的字符串地址放进 `a0`，咱们的 `UserStart` 从第一个参数拿到它，接着就把它交给了 `Main`。您再从里往外读一回 `Exit(Main(args))`。等 `Main` 返回了，那个 0 或者 1 正好成了 `Exit` 的实参，由它交给咱们的内核。您在 `worker` 里只写了 `return 1`，为什么串口上会出现 `worker failed`，到这里就能跟第三篇的 `kExit` 分支接上了。

您再顺着那个 `if` 慢慢读一回。咱们头一次问到的编号要是连正数都算不上，就没必要让出去了。只有拿到了正数，咱们才请内核让别人运行一会儿。等 `Yield` 真回来了，它交还的又确实是 0，咱们才去问第二次编号。这里用的是 C++23 内置的逻辑或，左边已经为真的话，后面的操作数就不会再求值。您调试的时候要是发现第二个 `GetPid()` 一次也没调到，可得往前找找究竟哪一步已经报错了。<RefLink :id="1" preview="内置逻辑或按从左到右的顺序求值，左边为真就不再计算右边。" />

## 暂时让咱们自己来回答 GetPid

笔者想请您拿 `worker` 单独做个实验。您看 `GetPid() != kPid`，咱们把内核写对了，两回就该读到一样的编号。那咱们怎么知道它碰上不一样的编号真会报错呢？您要是为了这么个试验就回去改保存寄存器的汇编，弄不好连第二回问编号的机会都没了。

咱们在 Ubuntu 上给这几个函数另写一份实现，跟您刚才敲的 `worker.cpp` 一块儿编译，这回就不链接用户运行库了。请您在实验目录里新建文件：

```bash
nano ~/cppos-lab/lab/ask.cpp
```

笔者把让出处理器前后的回答分别放进 `before` 和 `after`，`result` 则是咱们打算让 `Yield` 返回的值。这里咱们没换进程，连 `Yield` 都只是把调用次数加一就回来了。

```cpp
#include "user/runtime/runtime.hpp"
#include <cstdio>

long before = 0;
long after = 0;
long result = 0;
int asks = 0;
int yields = 0;

void Print(const char* text) { std::fputs(text, stdout); }
long GetPid() { return ++asks == 1 ? before : after; }
long Yield() {
    ++yields;
    return result;
}
void trial(long first, long second, long status) {
    before = first;
    after = second;
    result = status;
    asks = yields = 0;
    const int code = Main("B");
    std::printf("ask=%d yield=%d exit=%d\n", asks, yields, code);
}
int main() {
    trial(2, 2, 0);
    trial(2, 1, 0);
    trial(-1, 2, 0);
    trial(2, 2, -1);
    trial(1, 1, 0);
}
```

您现在可以把 `trial(2, 1, 0)` 读成这样，咱们头一回答 2，等 `Yield` 顺利返回了 0，再骗它说您是 1 号。每回 `trial` 都重新数它问了几次，里面的 `Main("B")` 调的就是您给内核写的用户程序。最下面小写的 `main` 才是这个 Ubuntu 试验的入口。您在终端里敲：

```bash
cd ~/cppos-lab/mine
clang++ -std=c++23 -I. ~/cppos-lab/lab/ask.cpp user/diagnostics/worker.cpp \
  -o ~/cppos-lab/lab/ask
~/cppos-lab/lab/ask
```

```text
B: running
B: resumed
ask=2 yield=1 exit=0
B: running
ask=2 yield=1 exit=1
B: running
ask=1 yield=0 exit=1
B: running
ask=1 yield=1 exit=1
B: running
B: resumed
ask=2 yield=1 exit=0
```

您沿着五行 `ask=` 往下数，头两回都问了两次进程号，也都让出了一次。偏偏第二回没见到 `resumed`。咱们故意答错的那个 1 被它发现了，于是 `Main` 提早返回了 1。这里 `exit=` 打印的是 `Main` 的返回值，外面的 Ubuntu 小程序还要接着做第三回实验。您要是用 `echo $?` 去看，拿到的可就成了外面那个 `main` 的退出状态了。

您再看看第三回的 `yield=0`。咱们给头一个编号填了负数，所以它连让都没让。您可能会问，既然编号错了，怎么还看得到 `B: running`？咱们问完了编号就去打印，直到打印完毕才轮到后面的 `if`。第四回给的编号没错，咱们偏叫 `Yield` 返回负数。您看它这回让过了，问编号的次数却还是 1。您要是把 `if` 里面的顺序换了，哪怕最后的退出值同样是 1，两列次数可就未必相同了。

这里还有个挺有意思的地方，第一回和最后一回的输出居然一模一样。咱们一直传进去的是 `B`，头一回给它的两个回答都是 2，末一回却都改成了 1。您看看上面的代码，`worker` 手里到底有没有一张规定了 B 必须领 2 号的表？等会儿咱们拿真的内核试一次，您就知道这件事跟测试能不能查出错误有什么关系了。

您如果看到 `multiple definition`，就回头看看编译命令里一共列了几个源文件。咱们已经在 `ask.cpp` 里写了 `Print`、`GetPid` 和 `Yield`，要是又编进了 `user/runtime/runtime.cpp`，同一个程序里就有了两套同名实现。您不用为此改任何头文件，只要按上面的命令指定两个源文件就好。等咱们交叉编译的时候，反过来别让实验目录里的 `ask.cpp` 混进来，咱们还得让 `ecall` 把请求真的交给内核。

## 单独编译用户程序

咱们已经有了给内核用的进程表，给用户用的 `worker`，可是 CMake 还不知道这回又多了哪几个源文件。请您回到手写的工程，打开总的源文件清单：

```bash
cd ~/cppos-lab/mine
nano CMakeLists.txt
```

咱们把原来的 `PORTABLE_SOURCES` 补成下面这样。最后的右括号要跟着新加的文件名往下挪一行。

```cmake
set(PORTABLE_SOURCES
    kernel/memory/pages.cpp
    kernel/memory/space.cpp
    kernel/process/elf.cpp
    kernel/process/load.cpp
    kernel/process/process.cpp)
```

您再敲 `nano cmake/rv64.cmake`，找到 `cppos_image` 里列举用户程序的 `foreach`。咱们只替换循环的开头，下面取文件名、生成映像表的代码不用改，末尾的 `endforeach()` 也留着。

```cmake
foreach(source IN ITEMS
        user/commands/hello.cpp
        user/diagnostics/worker.cpp)
```

您在同一个函数里搜 `base/bytes.cpp`，会发现它出现了两次。头一处是给 `${kernel}_runtime` 用的，咱们可不能把内核处理系统调用的代码加到用户程序里去。请您往下找到 `add_executable`，看它的第一个参数是不是 `${kernel}`。找对了内核目标，咱们就在第二处 `base/bytes.cpp` 下面加上分派系统调用的源文件：

```cmake
add_executable(${kernel} ${PORTABLE_SOURCES} "${dir}/images.S"
    boot/boot.S
    boot/kernel.cpp
    kernel/device/rv64/trap.S
    kernel/device/rv64/cpu.S
    base/bytes.cpp
    kernel/core/dispatch.cpp
    kernel/drivers/console.cpp
    kernel/drivers/output.cpp
    kernel/memory/page_access.cpp)
```

您要是想核对自己改的位置，咱们直接跟参考目录比就好。下面两次 `diff` 要是什么也没打印，说明对应的配置文件相同。哪怕只差了几个空格也会有输出，您不用为了空格把自己前面留的注释删了。

```bash
cd ~/cppos-lab/mine
ref="$HOME/cppos-lab/source/code/volumn_codes/vol8-labs/cppos/ch07-processes"
diff -u "$ref/CMakeLists.txt" CMakeLists.txt
diff -u "$ref/cmake/rv64.cmake" cmake/rv64.cmake
export CPPOS_RV64_CXX_HEADERS="$HOME/cppos-lab/toolchain/usr/riscv64-elf/include/c++/16.2.0"
cmake -S . -B build-07 -G Ninja -DCPPOS_RV64_CXX_HEADERS="$CPPOS_RV64_CXX_HEADERS"
cmake --build build-07 --target kernel_app_worker
ls build-07/kernel-programs/*.elf
```

您接着上次做下来的话，这会儿目录里就有上回的 `hello.elf` 和刚编好的 `worker.elf` 了。即便您打算启动十次 `worker`，咱们也用不着另编 `A.elf` 和 `B.elf`。

要是 Ninja 告诉您不认识 `kernel_app_worker`，咱们就回去看刚才的 `foreach`。您是不是把右括号留在了 `hello.cpp` 后面？把它挪到了 `worker.cpp` 后面，咱们再重新配置一次。您要是编译整个内核才发现缺了 `Processes::finish`，那是咱们下回才要补的函数，眼下只编译用户程序就好了。

## `Yield` 以后，咱们是从哪一行接着跑的？

咱们在 C++ 里写的是一句 `if`，所以笔者觉得这回看一眼汇编特别划算。您在刚才的终端里敲下面的命令，等 `less` 打开了就按 `/` 输入 `ecall`，回车就能找到对应的指令。看完按 `q` 就退出了。您前面要是用的带版本号的 `llvm-objdump`，这里仍然用您装的那个命令。

```bash
llvm-objdump -d build-07/kernel-programs/worker.elf | less
```

笔者用 Clang 23.1.7 编译普通的用户程序，找到了几个请求共用的入口。咱们的 CMake 给用户 ELF 链接时带了 `-s`，所以您看到的很可能是 `.text` 加偏移，搜不到 `EnvironmentCall` 的名字也不奇怪。

```asm
10094: 88b6          mv a7, a3
10096: 4801          li a6, 0x0
10098: 00000073      ecall
1009c: 8082          ret
```

您拿 `0x10098` 加上咱们上回在内核里加的 4，得到的正好是 `0x1009c`。所以 A 重新回到用户态，执行的第一条指令竟然是个 `ret`。可您看上面既没有 `resumed`，也没有比较进程号的指令，`ret` 往哪儿回？

咱们得找是谁调用了它。要是您往上翻到 `li a3, 0x3`，就认出这是咱们给 `Yield` 分的号码了。`Yield` 的入口在 `0x1003e`，末尾的 `jr` 跳到刚才的 `0x10094`，没有另外改写返回地址。咱们再往下找调用 `0x1003e` 的地方，就能在 `Main` 里面找到下面的几条。笔者把前面取第一次编号的地方也摘出来了，中间省掉了打印的指令。

```asm
100a8: 842a          mv s0, a0
100aa: 00000097      auipc ra, 0x0
100ae: f84080e7      jalr -0x7c(ra) <.text+0x2e>
100b2: 84aa          mv s1, a0
```

```asm
100d0: 02905b63      blez s1, 0x10106 <.text+0x106>
100d4: 00000097      auipc ra, 0x0
100d8: f6a080e7      jalr -0x96(ra) <.text+0x3e>
100dc: e50d          bnez a0, 0x10106 <.text+0x106>
100de: 00000097      auipc ra, 0x0
100e2: f50080e7      jalr -0xb0(ra) <.text+0x2e>
100e6: 02951063      bne a0, s1, 0x10106 <.text+0x106>
```

您现在看 `0x100d8`，调用 `Yield` 的时候，`jalr` 把下一条 `0x100dc` 的地址留在了 `ra`。等刚才的 `ret` 用上它，咱们才到了 `bnez`，检查 `a0` 里带回来的结果是不是非零。前面咱们忙着给 `pc` 加 4，这里居然还得靠另一个寄存器才能回到 `if` 的中间。您要是只替进程保存一个指令地址，后面这段就走不下去了。<RefLink :id="2" preview="RISC-V 的 JALR 保存后继指令地址，RET 使用 ra 里的地址返回。" />

您顺便瞧瞧 `0x100b2`，编译器把第一次 `GetPid` 返回的编号从 `a0` 搬到了 `s1` 里。到了 `0x100e6`，第二回的编号已经到了 `a0`，`bne` 比较的正是 `a0` 和 `s1`。咱们平时说局部变量要保留到函数后面用，这一回您真的能指得出来，留住第一次编号靠的是哪一个寄存器。您在 `Context` 里找到的 `saved[0]` 和 `saved[1]` 对应的就是 `s0`、`s1`，您还可以往回找找启动参数的地址去了哪儿。

::: warning 别让编译器的选择变成内核的约定
笔者读的是自己刚编的 ELF，您换个优化选项，第一次拿到的编号可能放在别的寄存器里，也可能就写到栈上去了。咱们照旧恢复完整的用户现场，别因为这次碰巧读到了 `s1`，就把别的寄存器都省了。
:::

## 把用户程序拿到的数字也打出来

您要是看过[内核选人的记录](./04-round-robin.md)，可能已经在串口里见过编号了。可那是内核自己从 `current.pid` 里取出来的，咱们还没看见用户程序到底收到了什么。笔者想听听用户程序自己的回答。

等您在下一篇建好了实验副本，请打开副本里的 `user/diagnostics/worker.cpp`。咱们找到头一次 `Print(args)`，这会儿刚写了一个字母，还没来得及写后面的 `: running`。您就在这里插入下面两句，猜猜这回 `GetPid` 能拿到正确的数吗？

```cpp
const char kNumber[] = {':', static_cast<char>('0' + GetPid()), '\0'};
Print(kNumber);
```

您看，内核里明明有现成的 `Decimal`，笔者为什么要拿字符 `'0'` 做加法呢？咱们现在编译的是用户程序，内核里那个用固件打字符的函数没跟着链接进来。手里只有个能输出字符串的 `Print`，好在咱们眼下的进程号恰好是个位数。咱们把它转成一个数字字符，前面放的是冒号，后面跟着字符串结尾的零。您要是真写一个通用的进程号打印函数，遇到多位数就得另想办法了。何况上面一旦问到了负数，这么写也打不出带负号的数字来。

您在副本里运行普通内核，看看刚打出来的字母旁边多了什么：

```bash
cmake --build build-07 --target run
```

```text
A:1: running
B:2: running
A: resumed
B: resumed
all processes reaped, free pages: 256
```

这里多出来的 `:1` 和 `:2` 都是用户程序自己的 `Print` 写的。您要是纳闷，A 打完了一个字母，又问了一次编号，怎么还轮不到 B，正好回去数一数咱们刚写的分支。`Write` 和 `GetPid` 都没动 A 的运行状态。咱们得等 A 调用了 `Yield`，外面的循环才知道是时候换人了。

笔者特意把这个小试验放在反汇编后面，因为您只要往 `Main` 里加了调用，编译器安排寄存器和栈的办法就有可能变了。请您别拿修改前打印出来的指令地址，到修改后的程序里硬找。试完咱们把副本里新加的两句删掉，再用上面的命令重新构建。要是您带着多出来的编号去跑原来的测试，脚本在 `A:1: running` 里可找不到它要的 `A: running`，这时候可别误以为是调度器坏了。

## 如果内核不管谁来都回答 1 呢？

笔者试着改了副本里的 `kernel/core/dispatch.cpp`，让 `kGetPid` 给谁填的都是 1。这回 A 和 B 头一次问到的都是 1，等它们让出了处理器再回来，第二次问到的还是 1。您看 `worker` 里有哪条判断能拦下它？

等咱们[把退出和回收接好](./06-reap.md)以后，您可以在下一篇的独立副本里重做这个试验。找到了 `kGetPid` 分支，咱们只把给调用者填返回值的那句换成这样：

```cpp
args.first = 1;
```

笔者用改错的内核跑了 `check`，CTest 4.5.2 给的结果居然是：

```text
100% tests passed out of 6
```

您用 Ubuntu 的 CMake 3.28.3 跑，看到的汇总行里还会多一句 `0 tests failed`。怎么六项测试都通过了？咱们在进程表里确实给两次运行分了不同的号，主机测试检查的也是进程表。可 `worker` 只要求自己问到的是正数，而且前后两次相同。它没见过另一个进程的回答，当然不知道内核给两个人报了同一个号。

咱们怎么才能查出这个错误来？您可以在副本里给这次固定的启动次序再加一条检查，让拿到参数 B 的进程还得问到 2。咱们不把编号和字母的对应关系写进通用的 `worker`，因为下次您可能偏偏想把 B 放在前头呀。试完请您撤掉给 B 加的检查，再把 `kGetPid` 的赋值改回去：

```cpp
args.first = caller.pid;
```

<ReferenceCard title="参考文献">
<ReferenceItem :id="1" author="cppreference" title="Logical operators" url="https://en.cppreference.com/w/cpp/language/operator_logical.html" />
<ReferenceItem :id="2" author="RISC-V International" title="RV32I Base Integer Instruction Set: Control Transfer Instructions" url="https://docs.riscv.org/reference/isa/v20260120/unpriv/rv32.html" />
</ReferenceCard>
