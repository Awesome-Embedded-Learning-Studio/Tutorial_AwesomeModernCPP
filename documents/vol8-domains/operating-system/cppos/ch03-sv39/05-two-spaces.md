---
title: "同一个虚拟地址，两棵树各自读写，权限也各自检查"
description: "在 Linux 里给两个 Space 映射同一个地址，查出另一个地址空间读到的字符，再验证跨到代码页时写入失败。"
chapter: 3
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

# 同一个虚拟地址，两棵树各自读写，权限也各自检查

咱们从 `0x1ffffe` 开始写 `"abcde"`。您大概已经能把[上篇的两次复制](./04-copy.md)算出来了，第一页的末尾放 `a`、`b`，下一页的开头放 `c`、`d`、`e` 和末尾的零。那笔者现在请您从 `0x200000` 读一个字节，读到的是 `c` 吗？

笔者故意没告诉您调用的是谁的 `read`。假如刚才用的是 `first.write`，咱们却拿 `second.read` 去读，而且 `second` 在同一个地址也有一页可读可写的内存，您觉得还能读到 `c` 吗？

## 两边都能写，改动会跟过去吗

请您用 `nano ~/cppos-lab/lab/pair.cpp` 新建一个小程序。咱们暂时只读写 `0x200000` 处的一个字节，万一读回来的内容不对，也不用同时怀疑上回写的分页循环。

```cpp
#include "kernel/memory/space.hpp"
#include "test/check.hpp"
#include <cstdio>

int main() {
    Space first;
    Space second;
    Check(first.create() && second.create());
    Check(first.satp() != second.satp());
    constexpr uintptr_t at = 0x200000;
    Check(first.map(at, Access::kWrite));
    Check(second.map(at, Access::kWrite));
    Check(first.write(at, "c", 1));
    char a = '?';
    char b = '?';
    Check(first.read(&a, at, 1));
    Check(second.read(&b, at, 1));
    Check(a == 'c' && b == 0);
    Check(second.write(at, "Z", 1));
    Check(first.read(&a, at, 1));
    Check(second.read(&b, at, 1));
    Check(a == 'c' && b == 'Z');
    std::printf("first=%c second=%c\n", a, b);
}
```

```bash
export PATH="/usr/lib/llvm-20/bin:$PATH"
cd ~/cppos-lab/mine
clang++ -std=c++23 -I. -g -fsanitize=address,undefined ../lab/pair.cpp \
    kernel/memory/{pages,space}.cpp test/poison.cpp -o ../lab/pair && ../lab/pair
```

咱们特意把 `b` 初始化成了问号。要是 `read` 返回了成功却忘记往缓冲区里写字节，您在 `b == 0` 就能发现问题了。等 `second` 也写了一个 `Z`，笔者这里读回来的结果是 `first=c second=Z`。

您可能觉得在 `first.satp() != second.satp()` 就能知道结果了。可是咱们刚给两个根都填过指向同一份内核代码的映射呀。根表不同只能说明查表的起点不同。咱们拿 `0x200000` 去查，走的还都是根表第 0 项、中间表第 1 项和底层表第 0 项。直到您看见一边改了字节而另一边没变，才知道两次 `map` 在这里给咱们借到的是不同的数据页。

现在请您把 `second.map` 里的 `kWrite` 临时换成 `kRead`，再执行一遍上面的编译运行命令。咱们顺着程序往下看，`first.read` 读进 `a` 的还是 `c`，接下来 `second.read` 第一次读进 `b` 的也仍然是零。那怎么到了 `Check(second.write(...))` 就报错了呢？咱们只给了 `first` 写权限，`second` 写不进去才是咱们想要的结果，可这里的检查还在等它写成功呀。

请您把对应的检查改成 `Check(!second.write(at, "Z", 1));`，同时把后面的 `b == 'Z'` 改成 `b == 0`，咱们再跑一遍。零字符打印出来是看不见的，所以咱们得看 `Check` 有没有报错。试完请您恢复原程序。

## 让字符串跨过两张底层表

笔者想让咱们以后每次运行 `check` 都能试到跨页读写。请您从本地参考工程里只拿 `test/space.cpp`，别把咱们刚写完的 `kernel/memory/space.cpp` 覆盖了。除了跨页，这里还测了只留两页时 `map` 能不能把借来的页还掉。

```bash
cd ~/cppos-lab/mine
ref="$HOME/cppos-lab/source/code/volumn_codes/vol8-labs/cppos/ch03-sv39"
cp -i "$ref/test/space.cpp" test/space.cpp
nano test/space.cpp
```

如果您手头已经有同名测试，`cp -i` 会问您要不要覆盖。请您答 `n`，用 `diff -u test/space.cpp "$ref/test/space.cpp"` 对比两份测试的差别，保留原来加的实验，把这回要用的检查补上。咱们在 `test_ranges()` 开头找到下面几句，留意 `kCode` 和 `kBoundary` 的地址刚好差一页。

```cpp
Check(first.map(kPrevious, Access::kWrite));
Check(first.map(kBoundary, Access::kWrite));
Check(!first.map(kBoundary, Access::kWrite));
Check(first.map(kCode, Access::kExecute, "rx", sizeof("rx")));
Check(second.map(kBoundary, Access::kWrite));
```

请您拿前两行和上回的实验比一比。`0x1ff000` 到 `0x200000` 同样只差了一页，可这回底层表的下标从 511 回到了 0，中间表的下标也从 0 变成了 1。咱们跨过去的时候，连查页号用的底层表都得换。

下面把咱们刚才填的权限也列出来。标了 `RW` 的页允许读写，`RX` 则是可读可执行的代码页，您用 `write` 改不了它。<RefLink :id="1" preview="RISC-V 页表项的 R、W、X 位与用户访问权限。" />

| 用户页的起始地址 | `first` | `second` |
| --- | --- | --- |
| `0x1ff000` | RW | 没有映射 |
| `0x200000` | RW | RW，另借的一页 |
| `0x201000` | RX，开头是 `rx` 和零 | 没有映射 |

请您点“跨两张可写页”，再把选中的页表换成 `second`。后面四个字节倒是有地方放了，可开头的两个字节连映射都找不到。接着您点“第二页不可写”，页表就换回了 `first`。咱们把操作从写入改成读取，看看刚才拒绝咱们的代码页现在能不能读。

<CpposPageWalk scene="range" />

请您再点“第二页未映射”，看看操作是不是又回到了写入。因为起点所在的页就是代码页，咱们连第一个字节都不能写。您把操作改成读取，才会遇到头一页能读而第二页没有映射的情形，跟下面最后一条检查就对应上了。页面只演示了权限判断，内存里的字节还得运行测试来看。

```cpp
Check(!first.write(kCode - 1, "x", 2));
Check(first.read(buffer, kCode - 1, 1) && buffer[0] == 0);
Check(!first.read(buffer, kCode + memory::kPageSize - 1, 2));
```

第一句尝试写入的起点是 `0x200fff`，第二个字节刚好进了 `0x201000`。如果您只检查返回值，一个已经写进 `x` 才报错的函数也能过关。咱们接着读回 `0x200fff`，看看原来的零还在不在。为什么笔者知道这里原来是零呢？因为前面写 `abcde` 连同结尾的零也只写到了 `0x200003`。

您再往前看 `first.string` 的两次调用。咱们给六个位置，最后一个刚好容得下结尾的零。要是只给了五个位置，字母倒是都读全了，可结尾的零没读到，所以 `string` 得返回 `false`。接下来咱们又让 `second` 去读 `0x200000`，读到的还是零，跟刚才小程序里第一次读 `b` 的道理一样。

::: warning 这里用的是 Linux 测试的映射
等咱们写到 `boot/kernel.cpp`，内核还会创建两个新的 `Space`。到时候咱们给它们映射的都是 `0x10000`，而且第二棵树只允许读。您要是在上面的实验里选 `second`，填的地址是 `0x10000`，当然会显示没有映射。两个程序各自调用了 `map`，用的地址可不一样。
:::

## 把测试接回第二站的工程

请您回到手写工程，打开顶层的配置文件。

```bash
cd ~/cppos-lab/mine
nano CMakeLists.txt
```

咱们找到 `set(PORTABLE_SOURCES`，把写页表用的 `kernel/memory/space.cpp` 加进去。别忘了把原来 `pages.cpp` 后面的右括号挪到下一行。

```cmake
set(PORTABLE_SOURCES
    kernel/memory/pages.cpp
    kernel/memory/space.cpp)
```

接着请您用 `nano test/CMakeLists.txt` 打开测试的配置，把原来的 `foreach(suite IN ITEMS pages)` 换成下面的写法。上回咱们写的循环会为 `space` 再建一个 `host_space`，而 CTest 里的名字叫 `host.space`。

```cmake
foreach(suite IN ITEMS pages space)
```

咱们新开一个 `build-03`，这回只跑 Linux 下的页表测试。要是您在第一站手动指定过 OpenSBI 固件，配置命令还请加上当时用的 `-DCPPOS_SBI=...` 和固件绝对路径。

```bash
cd ~/cppos-lab/mine
export CPPOS_RV64_CXX_HEADERS="$HOME/cppos-lab/toolchain/usr/riscv64-elf/include/c++/16.2.0"
cmake -S . -B build-03 -G Ninja -DCPPOS_RV64_CXX_HEADERS="$CPPOS_RV64_CXX_HEADERS"
cmake --build build-03 --target host_space
ctest --test-dir build-03 -R '^host\.space$' --output-on-failure
```

您看编译用的 `--target` 后面跟的是带下划线的名字，到了 `ctest -R` 就得写带点的测试名了。因为 `-R` 用的是正则表达式，咱们用 `\.` 表示名字中间的点。<RefLink :id="2" preview="CTest 用 -R 按正则表达式选取测试名。" />

如果您没找到 `host_space`，请看看配置里是不是关掉了 `BUILD_TESTING`，在配置命令的末尾加上 `-DBUILD_TESTING=ON` 就能重新打开了。要是链接器报缺少 `Space::map` 的定义，咱们就回去查 `PORTABLE_SOURCES`。要是已经看到了 `check failed in`，请您按它给的行号打开 `test/space.cpp`，看看失败的是查权限还是读原来的字节。

请您翻到 `main`，在 `map_failure()` 和 `test_ranges()` 下面还有个叫 `transfer_ownership()` 的函数。这里咱们把一棵树从一个对象挪给了另一个。[下一篇咱们就从转交前后的空页数查起](./06-release.md)。

<ReferenceCard title="参考文献">
  <ReferenceItem :id="1" author="RISC-V International" title="Supervisor-Level ISA · PTE permission bits" url="https://docs.riscv.org/reference/isa/v20240411/priv/supervisor.html" />
  <ReferenceItem :id="2" author="Kitware" title="ctest(1) · Run Tests" url="https://cmake.org/cmake/help/latest/manual/ctest.1.html" />
</ReferenceCard>
