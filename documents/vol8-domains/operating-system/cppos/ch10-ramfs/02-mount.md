---
title: "用 mount 把编好的程序一个个挂进目录"
description: "给 RamFs 实现名字检查、查重和登记，在 Ubuntu 上试出名字的长度、目录的容量以及失败后原来的内容。"
chapter: 10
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

# 用 mount 把编好的程序一个个挂进目录

咱们拿一份只有三个字节的程序试试，内容就是大写的 `E`、`L`、`F`。您觉得 `mount("hello", image)` 该不该成功？

第五站咱们费了好大的劲才把 ELF 头读明白，三个字节连开头的标记都凑不齐呀。可是笔者打算让这一次登记成功，而且稍后还要拿它去试试，咱们能不能把整个目录占满。

因为现在咱们问的是“能不能把这个名字留给这段内容”。咱们得看看名字能不能用，交过来的地址是不是空指针，长度在不在允许的范围里。那这段内容能当程序用吗？咱们已经有专门检查 ELF 的代码了。等有人要启动这个程序的时候，咱们再请它来检查。所以您在 Ubuntu 上就能单独把目录试个够，用不着每换一个名字都编一份 RISC-V 的程序。

## 一个空格能惹什么麻烦

笔者打算把目录里的名字用空格隔开。假如您登记了 `hello ps`，咱们打印出来的究竟是一个程序还是两个程序？要容许文件名里有空格，咱们得另外约定遇到空格时怎么表示。您当然可以像平时在终端里那样加引号，可接着就得考虑文件名本身带引号怎么办了。

咱们把要求收窄一点。这次只收 ASCII 表里从 `!` 到 `~` 的字节，两头的感叹号和波浪号也算在内。您要是想知道为什么从感叹号开始，可以在 Ubuntu 里试试下面的命令。`printf` 遇见单引号开头的参数，会按后面那个字符的数值去处理，咱们这里请它打印成十进制。

```bash
cd ~/cppos-lab/mine
printf '%d\n' "' " "'!" "'~"
nano kernel/fs/ramfs.cpp
```

您会读到 `32`、`33` 和 `126`。排在感叹号前面的恰好就是空格，咱们连同更小的制表符、换行符等一并排除。大于 `126` 的字节也进不来，所以这回您还不能给程序取中文名。这里的限制是咱们自己选的，跟 Ubuntu 允许什么文件名没有关系。<RefLink :id="1" preview="ASCII 表中空格、感叹号和波浪号的编码。" />

在新建的 `kernel/fs/ramfs.cpp` 开头，咱们把检查写成下面这样。后面几个函数也请您写在同一个文件里，按顺序写就行了。

```cpp
#include "kernel/fs/ramfs.hpp"

#include <stddef.h>
#include <stdint.h>

#include "kernel/fs/fs_config.h"
#include "kernel/process/elf.hpp"

bool RamFs::valid_name(const char* name) {
    if (name == nullptr || name[0] == '\0') {
        return false;
    }
    if (name[0] == '.' && (name[1] == '\0' || (name[1] == '.' && name[2] == '\0'))) {
        return false;
    }
    for (size_t i = 0; name[i] != '\0'; ++i) {
        const auto kByte = static_cast<unsigned char>(name[i]);
        if (i >= fs::kNameSize - 1 || kByte < '!' || kByte > '~' || kByte == '/' || kByte == '\\') {
            return false;
        }
    }
    return true;
}
```

请您留意第二个 `if`。咱们平时敲 `cd .` 留在原目录，敲 `cd ..` 就回到了上一级。现在咱们没有上一级，干脆不让程序占了 `.` 和 `..`，也不去解释路径里的斜杠和反斜杠。那 `.hello` 呢？它的第二个字符已经是 `h` 了，所以能登记。您甚至可以试试 `...`，因为咱们只排除了恰好为一个点和两个点的情形。

您不妨拿最短的 `"."` 代进去。`name[1]` 已经是零了，内建的 `||` 左边成立，右边就不用算了。要是咱们急着在函数一开头就把 `name[2]` 读出来，读的可就是数组外面的字节了。前面那句判空指针也是靠的这个求值顺序。<RefLink :id="2" preview="C++23 内建逻辑运算符的短路求值。" />

现在咱们数数看到第几个字母才该返回 `false`。因为数组的下标从零开始，咱们读到第十五个字母时 `i` 才等于 14，离检查用的 15 还差一。接下来您把 `\0` 放在下标 15 的地方试试，循环到这里就结束了。要是您放的还是个字母呢？咱们又进了一次循环，这回 `i >= 15` 成立了，函数才会拒绝这个过长的名字。您别为了省事把第十六个字母偷偷改成零。两个只在最后一个字母上不同的长名字，经过这么一改，可就成了同一个名字了。

::: warning
这里咱们接收的是内核里可读的字符串。您看循环的条件，在比较 `i` 以前已经读过 `name[i]` 了。开头的 `if` 能拒绝空指针，可一个不为空的指针就一定能读吗？等用户程序通过 `Spawn` 传来一个地址，咱们还得从它的页表里一个字节一个字节地取，不能把用户给的那个数直接交给 `valid_name`。
:::

## 找到了 hell，能不能就算找到 hello 了

咱们从第九站的 `find_image` 借一点代码过来。假如您只想知道名字有没有人用过，查到了就可以停。要是还想读文件呢？笔者干脆让查找函数返回目录项的下标，咱们拿着它就能找到对应的内容了。请您接着写 `index_of`：

```cpp
size_t RamFs::index_of(const char* name) const {
    for (size_t i = 0; i < count_; ++i) {
        const char* stored = entries_[i].name;
        size_t      j      = 0;
        while (stored[j] != '\0' && stored[j] == name[j]) {
            ++j;
        }
        if (stored[j] == name[j]) {
            return i;
        }
    }
    return count_;
}
```

假定咱们只登记了 `hell`，这回您拿 `hello` 来查。前四个字母倒是都一样，到了 `j == 4`，原来存下来的已经是零，新来的还是 `o`，底下那个 `if` 就过不去了。您再反过来拿 `hell` 去查目录里的 `hello`。这回 `stored[j]` 读到的还是字母，而 `name[j]` 已经是零了。只有两个字符串的字母都相同而且在同一个地方结束，咱们才返回这一项的位置。

那咱们找不到的时候为什么不返回 `-1` 呢？您看这个函数的返回类型是 `size_t`，而且咱们刚好就有一个永远不能当作有效下标的数。假定咱们已经登记了两项，能用的下标只有 0 和 1，所以返回 2 就够了。要是一个都没登记呢？咱们连循环都进不去就返回了 0，而空目录里恰好也没有下标为 0 的那一项。咱们稍后只要拿结果和当时的 `count_` 比较就知道了。

## 什么时候才可以把计数加一

假定咱们已经查过名字了，而且目录里还有空位，该怎么增加一项呢？下面的函数只供类里面用，您可别把它挪到 `public` 去，因为它用的是调用者已经检查过的名字和空位。

```cpp
RamFs::Entry& RamFs::append(const char* name) {
    auto&  entry = entries_[count_++];
    size_t i     = 0;
    while (name[i] != '\0') {
        entry.name[i] = name[i];
        ++i;
    }
    entry.name[i] = '\0';
    listing_size_ += i + (count_ > 1 ? 1 : 0);
    return entry;
}
```

您要是觉得 `count_++` 写在这里有点绕，咱们把函数体里头一句写成两行看看：

```cpp
auto& entry = entries_[count_];
++count_;
```

咱们用原来的数挑位置，等算到 `listing_size_` 的时候，用的已经是加过一的数了。您看头一个名字前面用不着空格，所以第一次只加名字的长度。往后每添一个名字就多了一个分隔符，咱们得把这个空格也算进去。

这里笔者特意留了个引用。假如您写成 `auto entry`，咱们接下来填的就是一个局部副本了。再把这个副本以引用的形式还给调用者，等函数返回了，调用者连这个副本也用不了了。现在返回的是目录数组里的那一项，咱们出了函数还能接着填它的 `image`。

```cpp
bool RamFs::mount(const char* name, Image image) {
    if (!valid_name(name) || image.data == nullptr || image.size == 0 || image.size > INT32_MAX ||
        count_ == fs::kMounts || index_of(name) != count_) {
        return false;
    }
    append(name).image = image;
    return true;
}

Image RamFs::find(const char* name) const {
    const auto kIndex = valid_name(name) ? index_of(name) : count_;
    return kIndex == count_ ? Image{} : entries_[kIndex].image;
}
```

咱们终于看到 `append` 是在什么时候调用的了。要是名字没通过刚才的检查，或者交过来的是个空指针，咱们就直接返回 `false`。您再看看 `image.size` 的上下限，咱们只收 1 到 `INT32_MAX` 字节的内容。您别从这里推算 QEMU 到底给咱们配了多少内存，2147483647 字节只是 `mount` 接受的长度上限。调用者仍然得保证手里确实有那么多字节，而且目录借用期间不能修改或释放它们。

到了最后一行条件，咱们才检查有没有空位，有没有同名的程序。只要其中的一项没通过检查，咱们就直接从 `mount` 返回了，原来的名字、映像和两个计数都不用往回改。您要是把查重挪到 `append` 后面会怎么样？哪怕咱们头一回登记 `hello`，`index_of` 也能找到刚写进去的名字了。

请您也看看最后的 `find`。咱们用 `Image{}` 表示没有找到，拿到的是空指针和零长度。刚才 `mount` 拒绝了空内容，所以拿到这样的结果，咱们就不用再猜究竟是没有这个名字，还是有一个合法的空程序。以后要允许空的数据文件，咱们得另外考虑怎么表达这件事。

## 把第十七项也塞进去试试

笔者想让您亲眼看看失败以前和失败以后的目录。咱们写个只在 Ubuntu 上跑的 C++23 小程序，您把文件放在这里：

```text
~/cppos-lab/lab/mount.cpp
```

目录的 `list` 还没写，咱们就用 `find` 复查原来的名字和最后加进去的名字。

```cpp
#include <cassert>
#include <cstdio>
#include <string>
#include "kernel/fs/ramfs.hpp"

int main() {
    static constexpr unsigned char kBytes[] = {'E', 'L', 'F'};
    static constexpr unsigned char kOther[] = {'?'};
    const Image image{kBytes, sizeof(kBytes)};
    RamFs files;
    char name[] = "hello";
    assert(files.mount(name, image));
    name[0] = 'H';
    assert(files.find("hello").data == kBytes);
    assert(!files.find(name).data);
    assert(!files.mount("hello", {kOther, sizeof(kOther)}));
    assert(files.find("hello").data == kBytes);
    assert(!files.mount(nullptr, image));
    for (auto bad : {"", ".", "..", "a b", "a/b", "a\\b", "0123456789abcdef"}) {
        assert(!files.mount(bad, image));
    }
    assert(!files.mount("bad", {nullptr, 1}));
    assert(!files.mount("bad", {kBytes, 0}));
    assert(files.mount("hell", image));
    assert(files.mount("0123456789abcde", image));
    for (size_t i = 3; i < fs::kMounts; ++i) {
        const auto key = std::to_string(i);
        assert(files.mount(key.c_str(), image));
    }
    assert(!files.mount("extra", image));
    assert(files.find("15").data == kBytes);
    assert(files.find("hello").data == kBytes);
    assert(!files.find("extra").data);
    std::puts("16 names, original image intact");
}
```

```bash
cd ~/cppos-lab/mine
export PATH="/usr/lib/llvm-20/bin:$PATH"
clang++ -std=c++23 -I. -UNDEBUG -fsanitize=address,undefined \
    ../lab/mount.cpp kernel/fs/ramfs.cpp -o ../lab/mount && ../lab/mount
```

笔者这里走到了最后一行：

```text
16 names, original image intact
```

请您看一眼循环里的 `key`。每绕完一圈咱们就用完了这个字符串，出了循环却还能查到 `15`。要是咱们当初只记下 `key.c_str()` 给的地址，等到查找的时候那个字符串早就不在了。再看装着三个字节的数组，笔者特意让它具有静态存储期，所以目录一直可以借用它。

请您再看第二回登记 `hello` 的地方。要是 `mount` 返回了 `true`，检查 `!files.mount(...)` 的断言当场就失败了。只有 `mount` 返回了 `false`，咱们才会接着用 `find` 查 `hello`。万一目录里的地址已经指向了那个问号，咱们在下一行拿地址跟 `kBytes` 比较的时候才会发现。

如果您在最后几次登记以前就遇见了断言失败，请留意报错行上用的名字。要是明明没有十六次成功却已经满了，您回头检查一下 `count_++`，看咱们是不是在查重以前就把空位占掉了。要是地址检查工具提示读了已经失效的局部对象，看看 `Entry` 里放的是字符数组还是 `key.c_str()` 返回的指针。改好以后您得重新编译，别只执行旧的 `mount`。

咱们还没动上回的 `find_image`，所以现在启动 QEMU，内核查的依然是旧表。下一篇咱们就[让内核从目录里找要启动的程序](./03-spawn.md)。到时候您就能看出，只有三个字节的内容会在哪一步过不了检查了。

<ReferenceCard title="参考文献">
<ReferenceItem :id="1" author="Linux man-pages" title="ascii(7) — ASCII character set" url="https://man7.org/linux/man-pages/man7/ascii.7.html" />
<ReferenceItem :id="2" author="cppreference" title="Logical operators" url="https://en.cppreference.com/w/cpp/language/operator_logical.html" />
</ReferenceCard>
