---
title: "用户递来的地址，内核怎么知道能不能读"
description: "从页尾的两个字节出发，试验 Space::read 如何检查用户地址、跨页权限和长度。"
chapter: 6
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

# 用户递来的地址，内核怎么知道能不能读

假如咱们在纸上写下 `Write("hello", 2)`，您从字符串的开头往右数两个字节，读到的自然就是 `he`。现在请您把这个字符串的头一个字节放到一页的末尾。内核找到了 `h`，再把手里的地址加一，读到的还是 `e` 吗？

## 内核拿到的地址少了什么

咱们从[系统调用的参数](./01-call-numbers.md)里读出来的是用户虚拟地址。请您打开 `kernel/device/rv64/trap.S`，看看 `from_user` 保存了 `sepc` 以后紧接着做了什么。

```asm
    csrr t0, sepc
    sd t0, CTX_PC(t6)
    csrw satp, zero
    sfence.vma
```

等 `RunUser` 返回 C++ 的时候，咱们已经给 `satp` 写了零，处理器在 S 态访存时不再按刚才的用户页表翻译地址了。您这时把那个整数转成指针去读，哪怕用户确实有一页映射到了这个虚拟地址，处理器也不会替咱们去找它。<RefLink :id="1" preview="satp 选择地址翻译方式，Bare 不翻译地址" />

好在咱们并没有把页表还给页池。您看 `boot/kernel.cpp` 的 `run_image`，当初建的那个 `Space space` 还在。顺着它保存的根页表，咱们就能让 `Space::read` 自己去查，找到用户页对应的物理页，再把那一页里需要的字节复制到内核的数组里。

笔者这里还担心另一件事。假如用户把 `0x80200000` 当成文字地址传进来，那是咱们内核代码的起点。内核自己当然读得到。可要是用户指哪儿咱们就读哪儿，岂不连内核的代码都能请控制台打出来了？

## 让第二个字节落到没有映射的页上

这个实验咱们在 WSL2 里就能做，连 QEMU 都省了。请您打开 `~/cppos-lab/mine/test/space.cpp` 里的 `test_ranges`。上回咱们给 `first` 映射了下面这页，开头写的是 `rx`，后面还剩下好大一片的零。

```cpp
Check(first.map(kCode, Access::kExecute, "rx", sizeof("rx")));
```

请您在这个函数里找到 `Check(!first.read(buffer, kCode + memory::kPageSize - 1, 2));`。咱们临时把这一句换成下面几句，故意给接收数组写上两个很容易认出来的字符。

```cpp
    constexpr auto kLast = kCode + memory::kPageSize - 1;
    Check(first.read(buffer, kLast, 1) && buffer[0] == 0);
    buffer[0] = 'A';
    buffer[1] = 'B';
    Check(!first.read(buffer, kLast, 2));
    Check(buffer[0] == 'A' && buffer[1] == 'B');
```

咱们这里每页有 4096 个字节，起点 `kCode` 的值是 `0x201000`，所以最后一个字节的地址 `kLast` 就是 `0x201fff`。您从这里读一个字节，读到的应该是零。可要是咱们多读一个字节，就得去找下一页的 `0x202000` 了。上面那句 `map` 可没给 `first` 映射这一页啊。

您再看末尾的两句 `Check`。头一句问的是 `read` 有没有报告失败。可就算它报了失败，咱们怎么知道它有没有把读到的那个零写进数组呢？这就得看第二句里的 `A` 和 `B` 还在不在了。

```bash
cd ~/cppos-lab/mine
export CPPOS_RV64_CXX_HEADERS="$HOME/cppos-lab/toolchain/usr/riscv64-elf/include/c++/16.2.0"
cmake --build build-06 --target host_space
ctest --test-dir build-06 -R '^host\.space$' --output-on-failure
```

笔者用 CTest 4.5.2 单独跑这项测试，末尾读到的是：

```text
100% tests passed out of 1
```

要是您用的是 Ubuntu 的 CMake 3.28.3，最后的汇总行里还会多出 `0 tests failed` 这几个字。您要是发现读一个字节就失败了，请看看试验代码是不是放在了 `first.reset()` 之后，那里咱们已经收回了映射。要是只有检查 `A` 的那句失败，咱们就去看复制发生在什么时候。

## 找到一页，怎么还不动手复制

请您打开 `kernel/memory/space.cpp`，`Space::read` 刚进函数就调用了 `check(source, size, false)`。咱们这次要往控制台**写**，为什么反倒给 `writing` 传了 `false`？因为这里问的是咱们对用户内存做什么。内核只读用户给的文字，当然不该要求用户把只读的字符串放到一块能改写的内存里。

```cpp
if (address >= memory::kUserTop || size > memory::kUserTop - address) {
    return false;
}
```

您拿 `0x7fffff` 代入试试。从咱们的用户地址上界 `kUserTop`（`0x800000`）减掉它，剩下的地方只够放一个字节。所以长度 1 能过这道检查，长度 2 就过不去了。要是换成刚才内核的起始地址 `0x80200000`，左边的比较已经成立了，咱们连右边的减法都不用算。

那咱们怎么不直接拿 `address + size` 跟上界比呢？您拿测试里的 `UINTPTR_MAX` 和 2 算算，按这里 C++23 无符号整数的运算规则，相加的结果居然是 1。咱们把减法放在地址检查的后面，等确定了这段范围放得下，下面循环条件里的加法才算得放心。<RefLink :id="2" preview="无符号整数按模运算" />

```cpp
const auto kNeed = kValid | kRead | kUser | (writing ? kWrite : 0U);
for (uintptr_t cursor = address; cursor < address + size;
     cursor += memory::kPageSize - (cursor % memory::kPageSize)) {
    const auto* entry = walk(cursor, false);
    if (!entry || (*entry & kNeed) != kNeed) {
        return false;
    }
}
```

咱们给 `walk(cursor, false)` 传了个 `false`，所以它只查现有的映射，缺了分支也不会替用户申请一页。即使找到了页表项，您还得看它的 `kValid`、`kUser` 和 `kRead` 是不是都置上了。咱们要找的是有效的页表项，而且这一页得允许用户访问、允许读取。刚才咱们给 `kCode` 选的 `Access::kExecute`，在这个工程的 `permissions` 里也带了 `kRead`，所以才能从那一页读到零。

您看循环末尾那一长串算式，`0x201fff` 在页内的偏移是 4095，咱们只加 1 就到了下一页。到了 `0x202000` 查不到映射，`check` 返回了 `false`，这时 `Space::read` 连复制用的循环都还没走到。难怪咱们写进去的 `A` 还在原处。

您再往上翻到同一个测试里的 `kCrossing`，咱们在那里用一次 `first.write` 把 `"abcde"` 连同结尾的零放在了两页里。可您顺着下一行的 `first.string` 去看，怎么每回传给 `read` 的长度都是 1？因为咱们只告诉了 `string` 数组能放多少个字节，可没告诉它哪个字节才是结尾的零。您给足了六个位置，等 `string` 第六次调用 `read` 才读到了零。等咱们再少给一个位置，读完了 `e` 就得报失败了。

假如咱们知道要读的就是六个字节，直接调用 `first.read(buffer, kCrossing, sizeof(buffer))` 呢？请您把 6 代进 `read` 的复制循环。咱们从 `kCrossing` 数到页尾只剩两个字节，所以头一轮只能取出 `ab`。剩下的四个字节怎么办？咱们再拿下一页的起点去查页表，才能找到 `cde` 和结尾的零。相邻的虚拟页可没要求页池把它们挨着分配。

::: warning 零字节的检查有个例外
您用 `read(buffer, 0, 0)` 试不出第零页有没有映射。这里的地址小于上界，要读的字节数又是零，咱们根本不会进入查页的循环。您把长度改成 1，才能试出第零页确实不让咱们读。
:::

请您把试验用的六行换回原来的 `Check(!first.read(buffer, kCode + memory::kPageSize - 1, 2));`，再跑一遍上面的本机测试。笔者还想把开头提到的 `h` 和 `e` 真摆到内存里，看看您用的是哪一个 `Space`，对 `read` 的结果究竟有多大影响。

## 明明给的是同一个地址，怎么读出了两个字母

请您在 WSL2 里另开一个实验文件。咱们只借用手写工程的内存管理代码，这样既不用动内核的源码，也省得咱们每试一个字母就重编一次 RV64 程序。

```bash
mkdir -p ~/cppos-lab/lab/ch06
cd ~/cppos-lab/lab/ch06
nano address.cpp
```

下面两段请您连着写。咱们打算从 `0x1fff` 读两个字节，正好读到 `0x1000` 这一页的末尾和 `0x2000` 那一页的开头。笔者特意让两个地址空间的头一页都可写，方便咱们在页尾各放一个不同的字母。

```cpp
#include <cstdio>

#include "kernel/memory/space.hpp"
#include "test/check.hpp"

int main() {
    Space left;
    Space right;
    Check(left.create() && right.create());
    Check(left.map(0x1000, Access::kWrite));
    Check(right.map(0x1000, Access::kWrite));
    Check(left.write(0x1fff, "h", 1));
    Check(right.write(0x1fff, "m", 1));

    char pair[] = {'?', '?'};
    Check(!left.read(pair, 0x1fff, 2));
    std::printf("missing: %c%c\n", pair[0], pair[1]);
```

咱们只想在页尾写一个字母，所以给 `write` 的长度是 1。要是您顺手写了个 `sizeof("h")`，这回可就连 `h` 也写不进去了。因为算上结尾的零一共是两个字节，第二个字节落在还没映射的页上，咱们这次写入就整个失败了。

现在请您把后半段也写上。咱们映射第二页的时候直接给出起始内容，所以可以把这一页设成只读。这样咱们还能试试往页尾写两个字母会怎么样。

```cpp
    Check(left.map(0x2000, Access::kRead, "e", 1));
    Check(right.map(0x2000, Access::kRead, "y", 1));
    Check(left.read(pair, 0x1fff, 2));
    std::printf("left: %c%c\n", pair[0], pair[1]);
    Check(right.read(pair, 0x1fff, 2));
    std::printf("right: %c%c\n", pair[0], pair[1]);

    Check(!left.write(0x1fff, "XY", 2));
    Check(left.read(pair, 0x1fff, 2));
    std::printf("after write: %c%c\n", pair[0], pair[1]);
}
```

要是您用的是 nano，按 `Ctrl+O` 再回车就保存好了，接着按 `Ctrl+X` 就能回到终端了。这里笔者故意用了两次 `%c`，让 `printf` 分别打印数组里的两个字符。因为 `pair` 里根本没放结尾的零，要是咱们拿 `%s` 去打印就会让它接着往后找。

接下来咱们在工程根目录编译，`-I.` 让编译器能从这里找到 `kernel` 和 `test` 开头的头文件。您还记得第二站本机测试里的 `test/poison.cpp` 吗？本机分配和回收页的时候，咱们靠里面的 `SetAccessible` 通知地址检查工具哪些页可以访问，所以编译时也得带上 `-fsanitize=address`。咱们用的是本机的 C++23 编译器，不要把给 RV64 准备的头文件加进来。

```bash
cd ~/cppos-lab/mine
clang++ -std=c++23 -I. -g -O1 -fsanitize=address,undefined \
    ~/cppos-lab/lab/ch06/address.cpp kernel/memory/pages.cpp \
    kernel/memory/space.cpp test/poison.cpp -o ~/cppos-lab/lab/ch06/address
~/cppos-lab/lab/ch06/address
```

```text
missing: ??
left: he
right: my
after write: he
```

请您把第二行和第三行对着读。两次咱们都从 `0x1fff` 开始读两个字节，连接收的数组都是同一个 `pair`，只换了调用 `read` 的对象。要是内核光拿着地址和长度就能决定该读哪块内存，您说咱们到底该给串口发 `he` 还是 `my`？

您打开 `Space::walk`，在前面做完范围检查的地方有一句 `Page* table = root_.get();`。这里才是两次调用开始走向不同物理页的地方。`left` 有自己的根页表，`right` 也有自己的根页表。即使咱们拿同一个地址算出来的各级下标都相同，用下标去查的数组却不一样。

要是您想亲手算一次下标，可以拿第二页的 `0x2000` 来看。咱们的一页占 `0x1000` 字节，用地址除以一页的大小就得到了页号 2。这个例子里的地址都很低，查根页表和中间那一级时用的下标都是 0，等咱们到了末级页表才用下标 2。您在 `left` 的末级页表第 2 项里找到了装着 `e` 的页，换到 `right` 的末级页表第 2 项就找到了装着 `y` 的页。

所以笔者一直把 `0x1fff` 叫作用户地址。哪怕您在本机上把这个数字转成指针直接去读，Linux 也不知道咱们在 `left` 里面写过什么。咱们这个小实验没有把自己做的页表交给运行 Linux 的处理器使用。这些页表和 `pair` 一样都是咱们这个 C++ 程序管理的数据。咱们之所以能读到 `he`，恰好是因为 `read` 自己做了从用户地址到页池里某个字节的转换。

## 两个字节是怎么拼到一起的

刚才咱们用两次 `%c` 看到了 `he`，可内核是怎么知道复制到一半该换页了？请您回到 `Space::read` 的 `while` 循环。这里咱们得算两个长度。接收数组里还剩多少位置没填？从当前的位置到物理页的末尾又有多少字节能取？

```cpp
const auto* page = frame(*walk(source, false));
const auto  kBytes =
    std::as_bytes(std::span(page->words)).subspan(source % memory::kPageSize);
const size_t kCount = std::min(output.size(), kBytes.size());
CopyBytes(output.data(), kBytes.data(), kCount);
output = output.subspan(kCount);
source += kCount;
```

您还记得 `Page` 里面是按八字节的 `uint64_t` 存放的吗？要是咱们直接按 `words` 的下标去取，页内的 4095 可就大得离谱了。这里 `std::as_bytes` 让咱们按字节看同一块内存，`subspan` 再把开头用不上的部分略过去。咱们没有往临时数组复制一整页，手上只有指向那一页余下部分的视图。

您把 `source` 换成 `0x1fff`，除以页大小的余数是 4095。这样 `kBytes.size()` 就只剩下 1 了，而 `output.size()` 还是 2，所以咱们这次只复制一个字节，写进 `pair[0]` 的就是 `h`。等咱们把 `output` 的开头挪过一个位置，余下的视图就只包含 `pair[1]` 了。`source` 也跟着加了 1，刚好指到下一页的开头 `0x2000`。

再进循环时您会发现，咱们又执行了一次 `walk`。上回拿到的物理页已经用完了，咱们要拿新的用户地址重新找页。这回的页内偏移是零，`kBytes` 里有整整一页的 4096 个字节，接收数组却只剩一个位置了。咱们取较小值以后又只复制了一个字节，正好把 `e` 写进了 `pair[1]`。到这儿 `output.empty()` 已经成立了，咱们可不能为了凑字符串再写一个零。

笔者还想提醒您，咱们敢在这儿直接用 `*walk(...)`，靠的是进入循环以前做过的整段检查。眼下用户程序已经停下来等内核了，咱们也没有另外一个处理器同时撤掉它的映射。要是哪天咱们刚检查完还没来得及复制，另一处代码就能把同一张页表改了，那光查一次可就不够了。咱们还得设法让复制期间用到的映射一直有效。

## 后一页只能读，为什么前一页也没改掉

笔者觉得最后一行更有意思。刚才咱们明明能把 `h` 写到页尾，为什么换成 `XY` 就连 `X` 也写不进去了？要是两次各写一个字节，结果会不会不同？请您在 `address.cpp` 的右大括号前面加上下面几句，再用上面的 `clang++` 命令编译运行。

```cpp
    Check(left.write(0x1fff, "X", 1));
    Check(!left.write(0x2000, "Y", 1));
    Check(left.read(pair, 0x1fff, 2));
    std::printf("two writes: %c%c\n", pair[0], pair[1]);
```

```text
two writes: Xe
```

咱们只把一个调用改成了两个。原来的 `write` 请求跨过了页界，`check` 得在两页的页表项里都找到 `kWrite`，而第二页只有读权限，所以整个请求没有改动任何字节。现在咱们单独写 `X`，要检查的就只有头一页了。等轮到 `Y` 失败的时候，头一次调用已经结束了，后面的失败并不会把 `X` 改回去。

您也可以回头看看 `map`，为什么它又能往新建的只读页里放 `e`？咱们让页池提供一页，把给定的初值复制进去，随后才把带有权限的页表项写好。等用户能通过页表找到这一页的时候，里面早就有了 `e`，只不过用户不能再改它罢了。第五站把 ELF 的代码和常量装进用户页时，咱们用的也是这个办法。

下一篇咱们要把收到的文字送给串口。您想想，假如咱们读到一个字符就马上打印一个，等读第二页失败的时候，已经发到串口的字母还能收回来吗？咱们给内核[准备一个 512 字节的数组](./03-write.md)，等读完了再往外送。

<ReferenceCard title="参考文献">
  <ReferenceItem :id="1" author="RISC-V International" title="Supervisor-Level ISA: Supervisor Address Translation and Protection Register" url="https://docs.riscv.org/reference/isa/v20260120/priv/supervisor.html" />
  <ReferenceItem :id="2" author="ISO C++ Working Group" title="C++ working draft: Fundamental types, unsigned integer arithmetic" url="https://eel.is/c++draft/basic.fundamental" />
</ReferenceCard>
