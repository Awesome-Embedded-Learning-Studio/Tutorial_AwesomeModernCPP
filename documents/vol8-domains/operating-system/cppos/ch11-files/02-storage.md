---
title: "目录旁边开一块存储区，文件按名字保存"
description: "给 RamFs 加上八份可写的存储，按名字创建或替换整份内容，在 Ubuntu 上验证长度、容量和只读映像。"
chapter: 11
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

# 目录旁边开一块存储区，文件按名字保存

咱们接着[上回那个改了字母的实验](./01-directory.md)往下做。笔者想把 `abc` 交给目录以后，随便拿原来的数组干什么，等您来读 `note` 的时候，读到的都得是 `abc`。不过咱们也不能一高兴，把以前登记进来的 `hello.elf` 也往小数组里塞。您在 Ubuntu 终端里量一下这个程序有多大就知道了。

```bash
export PATH="/usr/lib/llvm-20/bin:$PATH"
export CPPOS_RV64_CXX_HEADERS="$HOME/cppos-lab/toolchain/usr/riscv64-elf/include/c++/16.2.0"
cd ~/cppos-lab/mine
wc -c build-11/kernel-programs/hello.elf
```

如果您没找到这个文件，咱们就按上一篇的命令把上回的工程编一遍。`wc -c` 打印的是整个文件的字节数，您别只数 `hello from user` 那一行有几个字母。咱们交给装载程序的是一份 ELF，连文件头、程序头和各段的内容都得在。咱们打算给一份可写文件留 512 字节，这下您就知道为什么得把两种内容分开放了。

## 给一个名字分多少地方

咱们在纸上排一排。假如您已经登记了 `hello` 和 `ls`，又写了一个 `note`，目录里的下标分别是 0、1 和 2。那您希望 `note` 存在第几块可写的地方？笔者希望是第 0 块，因为前面两个程序已经有自己的内容了，压根用不着占咱们新开的数组。

咱们要是拿目录的下标去找存储位置，刚才就已经浪费了两块。您再拿第十站的目录来试试，里面光程序就有九个了。笔者一共只打算给可写文件留八块地方，能用的下标是 0 到 7。要是咱们照着目录里的下标 9 去写第一个文件，一下子就越界了。

所以咱们在目录项里另外记下存储区的行号 `slot`。您要找文件的时候，咱们照旧拿名字去查目录。等找到了目录项，咱们才去看里面存的行号。您去看大一点的文件系统，也会看到从名字找到记录、再从记录去找内容的安排。咱们这儿把位置直接写在记录里，省去了往下找另一张表的功夫。<RefLink :id="1" preview="Unix 目录里的名字和文件记录怎样对应。" />

请您在 `mine` 里用 `nano kernel/fs/fs_config.h` 打开原来的配置，换成下面的内容。笔者沿用了上一站给名字留的 16 字节，最后一个位置得能放下结束的零，所以您实际能用的最多是 15 字节。

```cpp
#pragma once

#include <stddef.h>

namespace fs {
inline constexpr size_t kNameSize     = 16;
inline constexpr size_t kFileSize     = 512;
inline constexpr size_t kMounts       = 16;
inline constexpr size_t kFiles        = 8;
/** @brief All names, separators and a caller-supplied terminator. */
inline constexpr size_t kListCapacity = (kMounts + kFiles) * kNameSize;
}
```

您可以自己算一下 `kListCapacity`。等所有位置都用完了，咱们一共有 24 个名字。按每个名字最长的 15 字节算，光名字就占了 360 字节。您再给相邻的名字中间各加一个空格，又用掉了 23 字节。还差最后一个字节留给谁？上回咱们为了让 `ListFiles` 能调用 `Print`，还在末尾补了一个零。加上它咱们就得备好 384 字节了。要是只扩充了目录，却忘了改 `kListCapacity`，头几次咱们用 `ls` 还看不出问题，等名字多了才会出错。

## 把文件长度放哪儿

咱们接下来改 `kernel/fs/ramfs.hpp`。这次笔者把类的整个声明放在下面，您可以对着原来的成员改。您看 `entries_` 有 24 项，而 `storage_` 只有 8 行，两个数组的下标用的就是咱们刚才分别算的两个数。

```cpp
#pragma once

#include <stddef.h>

#include "kernel/fs/fs_config.h"
#include "kernel/process/elf.hpp"

/**
 * @brief   A single directory with separate quotas for images and writable files.
 * @note    Names use graphic ASCII bytes, excluding path separators,
 *          the single dot and the double dot. Byte counts exclude terminators.
 */
class RamFs {
public:
    /** @brief   Borrow a nonempty, immutable image for the filesystem lifetime. */
    [[nodiscard]] bool mount(const char* name, Image image);

    /** @brief   Return a borrowed view or a null pointer if absent. */
    [[nodiscard]] Image find(const char* name) const;

    /** @brief   Create or replace a file, returning the byte count or -1. */
    [[nodiscard]] int write(const char* name, const char* data, size_t size);

    /** @brief   Copy a whole file or return -1 without touching the buffer. */
    [[nodiscard]] int read(const char* name, char* data, size_t capacity) const;

    /** @brief   List names in creation order, separated by spaces, or return -1. */
    [[nodiscard]] int list(char* data, size_t capacity) const;

private:
    struct Entry {
        char                 name[fs::kNameSize];
        size_t               size;
        const unsigned char* external;
        size_t               slot;
    };

    [[nodiscard]] static bool valid_name(const char* name);
    [[nodiscard]] size_t      index_of(const char* name) const;
    Entry&                    append(const char* name);

    Entry         entries_[fs::kMounts + fs::kFiles]{};
    unsigned char storage_[fs::kFiles][fs::kFileSize]{};
    size_t        count_        = 0;
    size_t        used_         = 0;
    size_t        listing_size_ = 0;
};
```

您看 `Entry` 里的 `external`。上回 `Image` 里的地址搬到这里来了，登记程序的时候咱们就把这个地址填上。等您写自己的文件，这个位置留的仍然是空指针，咱们就去看 `slot`。笔者没拿 `slot == 0` 当标记，因为第 0 行是咱们实实在在要用的地方。

空文件又怎么办？咱们给它分配一行，记下的 `size` 是 0。这样您再找它，还能拿到那一行的地址。找不到名字的时候，咱们才返回一个没有地址的 `Image`。您可别看着长度都是 0 就以为文件不存在，待会儿 `cat` 得知道是给您打一行空行，还是告诉您文件读不到。

您顺便留意一下 `entries_` 后面的 `{}`。咱们用 C++23 编这个类，每个新位置一开始的 `external` 都是空指针。上回写的 `append` 只管填名字和增加计数，没去管剩下的成员。因为咱们这里从来不删除目录项，新添的位置从来没用过，所以这个初值一直在。要是哪天您把删除也做进去了，想把原来的位置再用一回，别忘了重新准备这些成员。

您要是打算趁现在试几个自己的名字，咱们沿用的 `valid_name` 只接受从 `!` 到 `~` 的图形 ASCII 字节，不过正斜杠和反斜杠还得排除。咱们只有一张平铺的目录，所以您不能传一条 `dir/note` 这样的路径。单独的 `.` 和 `..` 也不能拿来用，不过 `note.txt` 和 `.note` 都没问题。您给 `Note` 和 `note` 各写一回，咱们会给它们分两行，因为查名字的时候连大小写也得一样。

## 让原来的程序还能找到

请您打开 `kernel/fs/ramfs.cpp`。咱们保留开头检查名字的 `valid_name`、按名字查找的 `index_of` 和登记名字的 `append`，末尾的 `list` 也原样留着。请您把 `bool RamFs::mount` 开始的部分，一直替换到 `int RamFs::list` 的前一行。咱们从原来的两个函数改起。

```cpp
bool RamFs::mount(const char* name, Image image) {
    if (!valid_name(name) || image.data == nullptr || image.size == 0 || image.size > INT32_MAX ||
        count_ - used_ == fs::kMounts || index_of(name) != count_) {
        return false;
    }
    auto& entry    = append(name);
    entry.external = image.data;
    entry.size     = image.size;
    return true;
}

Image RamFs::find(const char* name) const {
    const auto kIndex = valid_name(name) ? index_of(name) : count_;
    if (kIndex == count_) {
        return {};
    }
    const auto& entry = entries_[kIndex];
    return {
        .data = entry.external != nullptr ? entry.external : storage_[entry.slot],
        .size = entry.size,
    };
}
```

假如咱们刚登记了两个程序，又写了一个文件，`count_` 数的是全部 3 个名字，而 `used_` 数的只有那 1 行可写的数据。您拿总数减去自己写的文件数，剩下的才是已经登记的程序数。笔者要限制程序最多 16 个，所以这里得用差值。要是您还写 `count_ == fs::kMounts`，等咱们写满了八份文件又登记了八个程序，再来第九个程序就进不去了。

咱们再看一下 `index_of` 的返回值。您拿一个没见过的名字去找，它会走完所有已经用过的目录项，交给咱们的就是 `count_`。目录还有空位的时候，这个数恰好是下一个空位的下标。所以 `find` 碰到这个数得马上返回，咱们还不能拿它当下标去访问 `entries_[kIndex]`。目录已经满的时候，您再访问那个位置就越过数组末尾了。

`find` 返回的地址，咱们还得当成借来的用。您要是把查出来的 `Image` 存在手里，过一会儿别人又写了一回同名文件，地址指向的内容就可能已经换了，您手里的长度却还是上回的数。咱们要给调用的人一份能自己留着的内容，还得有个专门复制内容的 `read`。

## 第一次写和第二次写

笔者打算让调用的人少做一点事。您第一次写 `note`，咱们就创建文件。您再写同一个名字，咱们就从头换掉整份内容。因为咱们每回都处理整个文件，用不着再记下上回读到了哪儿，您也不用另外来问咱们有没有这个名字。请您接着把这个函数写在 `find` 后面。

```cpp
int RamFs::write(const char* name, const char* data, size_t size) {
    if (!valid_name(name) || size > fs::kFileSize || (size != 0 && data == nullptr)) {
        return -1;
    }
    const auto kIndex = index_of(name);
    if (kIndex == count_) {
        if (used_ == fs::kFiles) {
            return -1;
        }
        append(name).slot = used_++;
    }
    auto& entry = entries_[kIndex];
    if (entry.external != nullptr) {
        return -1;
    }
    for (size_t i = 0; i < size; ++i) {
        storage_[entry.slot][i] = static_cast<unsigned char>(data[i]);
    }
    entry.size = size;
    return static_cast<int>(size);
}
```

您拿 `note` 走一遍。假设咱们已经登记了两个程序，`index_of` 把它们的名字都比完了也没找到 `note`，于是交给咱们一个 2。咱们看看 `used_`，确定还有空着的行才去调 `append`。等这句执行完了，目录里多了一个名字，`count_` 也变成了 3。刚才保存在 `kIndex` 里的 2 没跟着变，咱们拿它去取刚添的记录正合适。

这时 `used_++` 给 `slot` 的值是原来的 0，咱们下一次要分配的位置才是 1。等您第二次来写 `note`，这回 `index_of` 找到了 2，跟现在的 3 不相等，咱们连检查还有没有空行的那一段都不进去。哪怕所有行都分光了，咱们改自己的文件也不需要再找空位呀。

如果您来写的是 `hello`，咱们同样能查到它，可目录项里放的是借来的程序映像地址。您看 `external` 不为空的时候，咱们连一个字节都还没写就返回了。笔者特意把更新 `entry.size` 也放到了后头，否则就算没动程序的内容，长度也会让一次失败的写入改掉。

::: warning
咱们这里检查了空指针，可不能由此推断随便给一个非空地址都能读。这个函数只接收内核已经准备好的数据，您传了 3，就得保证从 `data` 开始的 3 个字节都能读。等用户程序来交地址，咱们还要在系统调用里另外检查。
:::

## 读多少就认多少

您把下面的 `read` 接在 `write` 后面，后面就是原来保留下来的 `list`。咱们这一回一次要读完整份文件，放不下就告诉调用的人失败，免得调用的人拿到半份内容还以为读完了。

```cpp
int RamFs::read(const char* name, char* data, size_t capacity) const {
    const Image kImage = find(name);
    if (kImage.data == nullptr || capacity < kImage.size || (kImage.size != 0 && data == nullptr)) {
        return -1;
    }
    for (size_t i = 0; i < kImage.size; ++i) {
        data[i] = static_cast<char>(kImage.data[i]);
    }
    return static_cast<int>(kImage.size);
}
```

您试着把 `abc` 改成 `z`。刚才写入的循环只改了第一个字节，后面的 `b` 和 `c` 可还留在存储区里。那咱们下一次读的时候怎么保证不把它们也读出来？您看循环的上界，用的是这次记录的长度 1。即便您递过来一个能装 512 字节的数组，咱们也只往里面放一个 `z`，返回的字节数也是 1。

笔者想让您亲眼分清哪几个字节是本次读取写进去的。咱们到实验目录里另建一个 `owned.cpp`，给接收的数组填上感叹号。哪怕存储区里的内容碰巧都是零，咱们也能判断读的时候改过哪些位置。

```bash
cd ~/cppos-lab/lab
nano owned.cpp
```

```cpp
#include <cstdio>

#include "kernel/fs/ramfs.hpp"
#include "test/check.hpp"

int main()
{
    RamFs files;
    char text[] = "abc";
    Check(files.write("note", text, 3) == 3);
    text[0] = 'X';
    char out[] = "!!!";
    Check(files.read("note", out, 3) == 3);
    std::printf("first: %s\n", out);
    Check(files.write("note", "z", 1) == 1);
    out[0] = out[1] = out[2] = '!';
    const int n = files.read("note", out, 3);
    Check(n == 1);
    std::printf("second: %d byte, buffer: %s\n", n, out);
    Check(files.write("note", nullptr, 0) == 0);
    Check(files.read("note", nullptr, 0) == 0);
    Check(files.read("other", nullptr, 0) == -1);
}
```

您留意一下，实验里的 `out` 一共有四个位置，末尾的零是咱们用 `"!!!"` 初始化的时候自己放的，前面三处随便怎么改都没动它。这里的 `%s` 能用，因为咱们给数组留好了结尾。待会儿真正写 `cat` 的时候可没有这个条件。

```bash
cd ~/cppos-lab/lab
clang++ -std=c++23 -I../mine owned.cpp ../mine/kernel/fs/ramfs.cpp -o owned
./owned
```

笔者这里读到了：

```text
first: abc
second: 1 byte, buffer: z!!
```

上回咱们改了原数组就读到了 `Xbc`，这次咱们却读到了原来的 `abc`。要是您第二行看见的是 `zbc`，请您检查自己有没有在第二次读以前把接收数组填回感叹号，再检查循环是不是用错了上界。咱们现在有两块地方都可能留着 `bc`，咱们排除了一处才好去查另一处。

## 有几个字节的内容，就用了几个字节的内存吗

笔者还有个问题想请您实际量一下。咱们刚才已经把 `note` 写成空文件了，这时您要是问 `find` 文件有多大，它会告诉您 0。那咱们给 `storage_` 留的那一行，是不是也就还回去了？您可以在上面的 `owned.cpp` 里做个小改动，看看写入前后对象的大小有没有变。

请您在 `RamFs files;` 的下一行插入下面这句，再在 `main` 末尾的右花括号前面写一次同样的话。咱们不要去量 `files.find("note")`，那样量到的是返回给您的 `Image` 对象，里面只有地址和长度。

```cpp
    std::printf("directory and storage: %zu bytes\n", sizeof(files));
```

```bash
cd ~/cppos-lab/lab
clang++ -std=c++23 -I../mine owned.cpp ../mine/kernel/fs/ramfs.cpp -o owned
./owned
```

笔者在这里两回都量到了 5080 字节。您用的编译器或者编译目标不同，咱们别硬拿这个数去要求每个实现。笔者想请您留意的倒是，刚构造好目录而里面一个名字都没有的时候，咱们就已经把整块存储算进去了。后来咱们把 `abc` 换成了 `z`，末了又把 `note` 写成空文件，变的是文件长度，咱们用的仍然是同一个对象。

您可以在笔者这次用的 64 位环境里算一下。您看 `storage_` 有 8 行，每行留了 512 字节，所以存数据的数组占 4096 字节。再看 `Entry` 里的两个 `size_t` 和一个指针，笔者这里每个都占 8 字节。加上名字的 16 字节，一条记录就占了 40 字节。咱们给 24 条记录留了 960 字节，旁边的三个计数一共又用了 24 字节。您把它们加起来，正好跟刚才量到的一致。

咱们前面分配物理页的时候，一页不正好也是 4096 字节吗？您以后看到 `mem` 报出来的空闲页数，别拿写文件以前的数减去一页，就当成写完以后的空闲页数。笔者这里用的是类里面自带的数组，您从头看到尾也没见 `RamFs::write` 去找 `Pages::take`。就算内存里恰好有一整页那么多的内容，咱们也没从那个页池里单独要过一页。

其实这个安排挺费地方。您给八份文件各写一个字母，写进去的内容加起来才 8 字节，可再来一份同样大的文件，咱们就得说放不下了。因为咱们分的是一整行，不能把第一个文件后面剩下的 511 字节交给别人。不过您要把第一份文件改到 512 字节，咱们就用不着把其他文件搬来搬去，也不用临时再找一段大一点的地方。

要是您想把所有正文紧挨着放在一起，咱们不妨在纸上排一下 `abc` 和 `def`。现在您把第一份改成 `abcdef` 试试。原来偏移 3 的地方正好放着第二份的 `d`，您得把第二份移走，再改它的起点。倘若后面已经放满了，咱们还得在动原件以前知道到底能不能腾出地方。笔者打算把这些问题留到以后，今天咱们就用固定大小的存储区，试试看写入失败以后还能不能读到原来的内容。

## 把每个位置都用一回

咱们把上一站的目录测试扩充一下。参考工程里已经备好了一份比较长的测试，您可以用 `diff` 看看多了哪些用例。要是看见 `diff` 返回了 1，那正说明两边的内容有差别。要是您还在上一站的测试里添过自己的用例，就只合进去新添的用例，保留自己的那部分。

```bash
cd ~/cppos-lab/mine
ref="$HOME/cppos-lab/source/code/volumn_codes/vol8-labs/cppos/ch11-files"
diff -u test/ramfs.cpp "$ref/test/ramfs.cpp"
```

如果您原来用的就是第十站的目录测试，咱们只换掉 `test/ramfs.cpp` 就够了。咱们编好 Ubuntu 上的测试以后，用 `-R` 只挑名字匹配的那一项来跑。

```bash
cp "$ref/test/ramfs.cpp" test/ramfs.cpp
cmake --build build-11 --target host_ramfs
ctest --test-dir build-11 -R '^host\.ramfs$' --output-on-failure
```

您应该能看到 `host.ramfs` 后面有个 `Passed`。如果它停在了 `check_capacity` 里面，咱们可以顺着报出来的行号看一下。测试里咱们写满了八份文件，接着又登记了十六个映像，最后还回头改了一次第一份文件。要是前面都过了，唯独最后的改写失败了，您多半把检查 `used_` 的那句放到查名字以前了。

现在 Ubuntu 上的程序可以直接拿着 `RamFs` 调函数了。可咱们自己的用户程序连 `files_` 在哪儿都不知道，手里的数组又该交给谁呢？下一篇咱们[给用户程序接上 Save 和 Load](./03-transfer.md)，看看不同地址空间里的程序怎么读写同一个文件。

<ReferenceCard title="参考文献">
<ReferenceItem :id="1" author="CS 537, University of Wisconsin–Madison" title="Directories" url="https://pages.cs.wisc.edu/~bart/537/lecturenotes/s25.html" />
</ReferenceCard>
