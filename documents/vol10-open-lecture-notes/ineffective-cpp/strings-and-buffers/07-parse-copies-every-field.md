---
title: "解析日志只取两个字段，为什么把每个字段都拷了一份？"
description: "一行日志有 108 字节，咱们只用 id 和 status，却给另外九个字段也存了副本。解析一次申请了 8 回共 1151 字节。改存 string_view 并预留位置，容器只申请了 1 回。要是边扫边读出两个整数，还用得着容器吗？"
chapter: 16
order: 7
difficulty: intermediate
platform: host
reading_time_minutes: 8
tags:
  - host
  - cpp-modern
  - intermediate
  - 容器
  - 优化
prerequisites:
  - "卷一·ch04: 指针基础"
related:
  - "拼一条日志，申请了三回内存：用 + 连接 string 的隐形代价"
cpp_standard: [17]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 解析日志只取两个字段，为什么把每个字段都拷了一份？

日志里记了时间、请求路径、用户和状态码。可您这回只想查一件事，哪个请求出了错？咱们取出请求编号 `id` 和状态码 `status` 就够了。那咱们从一行日志里找出它们的时候，顺手又存了多少用不上的东西？

## 把每个字段都存起来

请您打开配套的实验目录：

```text
code/volumn_codes/ineffective-cpp/07-parse-copies-every-field/
```

咱们从 `ineffective.cpp` 里的 `parse_copy` 看起。`istringstream` 让咱们可以像读输入流那样读字符串。每读到一个字段的时候，程序就把它的副本放进 `vector<string>`。

您还会看到程序替换了全局的 `operator new`。咱们数的是调用这个函数的次数，累计的是传进来的 `sz`。请您留意 `aligned_alloc` 前面的加法，实际传给它的大小已经向上取整到 16 的倍数了。下面略去了文件开头的 9 行注释和一个空行：

```cpp
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <new>
#include <sstream>
#include <string>
#include <vector>

// GCC 16 对 aligned_alloc 配 free 报 -Wmismatched-new-delete，是一对合法组合，这里关掉
#if defined(__GNUC__) && !defined(__clang__)
#pragma GCC diagnostic ignored "-Wmismatched-new-delete"
#endif
static long g_allocs = 0, g_bytes = 0;
void* operator new(std::size_t sz) {
    ++g_allocs;
    g_bytes += static_cast<long>(sz);
    void* p = std::aligned_alloc(alignof(std::max_align_t), (sz + 15) & ~size_t(15));
    if (p) return p;
    throw std::bad_alloc();
}
void operator delete(void* p) noexcept { std::free(p); }
void operator delete(void* p, std::size_t) noexcept { std::free(p); }
void operator delete(void* p, const std::nothrow_t&) noexcept { std::free(p); }

const std::string line = "2026-12-28 10:00:00 INFO worker-7 handled request id=12345 path=/api/v1/items user=alice status=200 dur=42ms";

std::vector<std::string> parse_copy() {
    std::vector<std::string> out;
    std::string tok;
    std::istringstream iss(line);
    while (iss >> tok) out.push_back(tok);       // 每个字段一份副本
    return out;
}

int main() {
    g_allocs = 0; g_bytes = 0;
    auto fields = parse_copy();
    std::printf("copy: fields=%zu allocs=%ld bytes=%ld\n", fields.size(), g_allocs, g_bytes);

    constexpr int N = 1000000;
    auto t0 = std::chrono::steady_clock::now();
    long long sink = 0;
    for (int i = 0; i < N; ++i) {
        auto v = parse_copy();
        sink += static_cast<long long>(v.size());
    }
    auto t1 = std::chrono::steady_clock::now();
    std::printf("copy: %lld us (sink=%lld)\n",
                static_cast<long long>(std::chrono::duration_cast<std::chrono::microseconds>(t1 - t0).count()), sink);
    return 0;
}
```

咱们把复制版和后面只取两个整数的版本各跑了三遍。当时用的是 Linux 上的 g++ 16.2.1 和 libstdc++，用的优化选项是 `-O2`。您用配套的两份源码复测时，可以像咱们这回一样指定 C++17，再打开编译器的警告：

```bash
g++ -std=c++17 -O2 -Wall -Wextra ineffective.cpp -o /tmp/parse_copy
g++ -std=c++17 -O2 -Wall -Wextra fixed.cpp -o /tmp/parse_two
/tmp/parse_copy
/tmp/parse_two
```

下面是咱们早前那轮实验中，复制版头一遍的输出：

```text
copy: fields=11 allocs=8 bytes=1151
copy: 342370 us (sink=11000000)
```

咱们切出了 11 个字段，计数器却只记了 8 回申请，合计请求了 1151 字节。第二行的 100 万次解析用了约 342 毫秒。您还可以看到 `sink` 累加的是字段个数，复制版还没做读整数的工作。

> 咱们这次带着 `-Wall -Wextra` 重编了两版，没收到编译器的警告。不过源码里的 `#pragma` 关掉了一项检查。您在复制版的副本里去掉这行指令，GCC 就会报告分配和释放不匹配的问题。警告的名字是 `-Wmismatched-new-delete`，跟咱们讨论的字段复制无关。

## 这 8 回内存申请发生在哪儿

您要复现每一笔申请，可以在 `ineffective.cpp` 的副本里做几处小改动。咱们在 `operator new` 里累加完字节数，紧接着加上下面的打印语句：

```cpp
std::printf("new(%zu)\n", sz);
```

再请您在 `main` 里给计数器清零之前插入一行，把输入的实际长度也印出来：

```cpp
std::printf("line.size=%zu\n", line.size());
```

头一笔申请发生在全局字符串 `line` 初始化的时候。咱们只数长度标记后面的一次解析，在打印完 `fields.size()` 和申请量的语句后就让程序返回。咱们不把逐笔打印带进计时循环，否则您连下一百万次的申请也都会印出来。下面是加了用途说明的 8 回申请：

```text
new(109)   istringstream 构造时把整行拷进内部缓冲
new(32)    vector 第一次扩容，1 个 string
new(64)    vector 第二次扩容，2 个
new(128)   vector 第三次扩容，4 个
new(256)   vector 第四次扩容，8 个
new(31)    tok 装下 18 字节的 path=/api/v1/items，容量从 15 翻到 30
new(19)    push_back 时该字段的堆副本
new(512)   vector 第五次扩容，16 个
```

您看 `line.size()` 的输出，日志的实际长度是 108 字节。配套文件开头写的 120 字节有误。咱们清零后看到的第一回申请来自输入流复制整行，算上末尾的空字符，申请的正好是 109 字节。

接着咱们把 `vector` 扩容的几行挑出来，申请的字节数分别是 32、64、128、256 和 512，合起来就有了 992 字节。跟字段内容直接有关的两回，合计只申请了 50 字节。您把三部分相加，得到的 1151 字节是取整前的累计请求量，不能拿它当成程序的内存峰值。

咱们明明读了 11 个字段，为什么只有两回呢？您看 `2026-12-28`，日期占了 10 个字符，而 `path=/api/v1/items` 占了 18 个。其余九个字段的长度都没超过 15 字节。

咱们用的 libstdc++ 有个短字符串优化，它的英文名是 `small string optimization`，常用的缩写是 SSO。它能把不超过 15 字节的内容放在字符串对象里。所以读到 `path=/api/v1/items` 的时候，`tok` 才需要额外的空间。您再看紧接着的 `push_back`，容器里保存的路径副本也得申请一回。

## 还想保留所有字段，能省掉字符的副本吗

您在原来的日志行上记下每个字段的起点和长度，随时都能找到对应的字符。`string_view` 这样的视图就能帮咱们做这件事。它只指向原来的字符，您得保证使用视图的时候，原来的字符还在。

咱们再从没有逐笔打印的 `ineffective.cpp` 复制一份，给副本加上包含视图定义的 `#include <string_view>`。请您在 `main` 前面添上下面的函数，把 `main` 里的两处 `parse_copy()` 都换成 `parse_view()`，打印用的标签也从 `copy` 换成 `view`。您要是只改了给 `fields` 赋初值的调用，计时循环里给 `v` 赋初值的那一回就还在复制字段。

咱们仍然把全部字段的视图放进 `vector`，用 `reserve(16)` 给它们预留了位置：

```cpp
std::vector<std::string_view> parse_view() {
    std::vector<std::string_view> out; out.reserve(16);
    std::string_view s = line; size_t i = 0;
    while (i < s.size()) {
        while (i < s.size() && s[i] == ' ') ++i;
        size_t j = i; while (j < s.size() && s[j] != ' ') ++j;
        if (j > i) out.push_back(s.substr(i, j - i));
        i = j;
    }
    return out;
}
```

咱们在早前的视图实验里只数到 1 回申请，用了 256 字节。容器预留的位置能放 16 个视图。100 万次切分的用时约为 55 毫秒。

您再试试只去掉 `out.reserve(16)`，保留同一行的容器声明。咱们在早前的对照里看到 `vector` 扩容了 5 回，一共申请了 496 字节，那一遍的用时约为 89 毫秒。

咱们再和存字符串的那一版比较。一个视图在本机只占了 16 字节，两边的容器虽然都扩了五回，给视图申请的总字节数却少得多。

咱们用到的 `string_view` 是 C++17 提供的。您用 g++ 试这个例子时，可以用 `-std=c++17` 选择对应的标准。

视图和输入流都能让咱们读到字符。可原来的字符由谁保管呢？您看代码里的 `std::string_view`，它是 `std::basic_string_view<char>` 的别名。下面是 cppreference 的原文，咱们用的字符类型 `CharT` 就是 `char`：

```text
The class template basic_string_view describes an object that can refer to a constant contiguous sequence of CharT with the first element of the sequence at position zero.
```

您留意原文里的 `refer to`，视图可以指向连续的字符，却不负责保存字符的副本。咱们再看 `std::istringstream`，它是 `std::basic_istringstream<char>` 的别名。请您留意原文里保存的对象：

```text
It effectively stores an instance of std::basic_string and performs input operations on it.
```

本例里咱们用 `line` 构造输入流，流里另存了一份字符串。前面数到的 109 字节就是这次复制申请的空间。

## 边扫边取，只记下编号和状态码

咱们在 `fixed.cpp` 里还是要扫过每个字段。您看下面的 `parse_two`，它检查了字段的前缀，只把 `id` 和 `status` 的值留下来。这里和上面的视图版都只认普通空格。要是您改用制表符分隔，手写的循环就不能像 `iss >> tok` 那样切分了。

> 咱们沿用了上面的计数办法。您可以打开配套原文件 `fixed.cpp`，跳过开头的 3 行注释和一个空行，看看它和 `ineffective.cpp` 共用的 5 个标准头。下面的节选从 `IdStatus` 开始。

```cpp
struct IdStatus {
    int id;
    int status;
};

IdStatus parse_two() {
    IdStatus r{0, 0};
    std::string_view s = line;
    size_t i = 0;
    while (i < s.size()) {
        while (i < s.size() && s[i] == ' ') ++i;
        size_t j = i;
        while (j < s.size() && s[j] != ' ') ++j;
        std::string_view f = s.substr(i, j - i);   // 切片，不拷贝
        if (f.substr(0, 3) == "id=") {
            std::from_chars(f.data() + 3, f.data() + f.size(), r.id);
        } else if (f.substr(0, 7) == "status=") {
            std::from_chars(f.data() + 7, f.data() + f.size(), r.status);
        }
        i = j;
    }
    return r;
}
```

咱们找到了 `id=` 或 `status=`，就从等号后面的字符开始读整数。这里用的 `std::from_chars` 是 C++17 提供的转换函数。它直接读咱们指定的字符区间，不依赖当前的区域设置。

::: warning 数字只读了一半怎么办
咱们这个例子假定两个字段都在，等号后面的内容也都能完整地转成 `int`。您要试一试格式不对的输入，咱们就另外复制一份 `fixed.cpp`。在副本的 `main` 里，咱们让程序印完单次解析的结果就返回。这样下面加的错误提示就不会跟着计时循环反复打印了。

您把副本里的两个字段分别换成 `id=12x` 和 `status=bad`，其他字段的内容保持不变。运行时读出的编号是 12，状态码却保留了初值 0。

要是您得处理这样的输入，除了记下有没有找到两个字段，还得检查 `from_chars` 的返回值。咱们拿 `id=` 分支做个实验，把原来的转换语句换成下面几行。这里用 `auto [ptr, ec]` 接住了同一次转换的两个结果：

```cpp
auto [ptr, ec] = std::from_chars(f.data() + 3, f.data() + f.size(), r.id);
if (ec != std::errc{} || ptr != f.data() + f.size()) {
    std::puts("invalid id");
}
```

您可以从 `ec` 看出转换有没有出错。即使转换成功了，咱们还得看 `ptr` 停在哪儿。它要是没到字段的末尾，就说明后面还有没读完的字符。到了 `status=` 分支，您得保留那个分支的起点和接收结果的 `r.status`，再做同样的检查。这里为了观察结果只打印提示，实际使用时还得让调用方知道解析出了错。
:::

两个整数放进了 `IdStatus`，本机的结构体大小是 8 字节。请您换回没改过的配套原程序，咱们在早前同一轮实验里记下的首遍输出是：

```text
two: id=12345 status=200 allocs=0 bytes=0
two: 63402 us (sink=12545000000)
```

咱们把输入准备好再清零计数器，单独解析一遍没有调用过咱们替换的全局 `operator new`。后面计时的 100 万次解析用了约 63 毫秒。

## 少申请一回，就能少花时间吗

保存视图用了约 55 毫秒，直接取两个整数用了约 63 毫秒。您看存视图的版本，明明还存了 11 个 `string_view`，怎么用的时间倒少一点？

咱们再看两段循环算了什么。视图版给容器申请了 256 字节，最后只统计切出了多少个字段。取整数的版本还得认出字段的前缀，把后面的字符转成整数再累加。您不能把两段程序的时间差全算给内存申请。咱们要比切分办法的快慢，还得让两版对同样的 11 个字段做相同的处理。

## 换成 -O0，申请次数变了吗

咱们用 `-O0` 关掉优化，分别重编了两个配套程序。和 `-O2` 下的记录相比，保存副本的版本仍然申请了 8 回，申请的总量是 1151 字节。只取两个整数的版本还是 0 回。您再看计时，两版的用时都增加了。即使开了 `-O2`，咱们在这个例子里也能数到那 8 回申请。

## 原来的写法什么时候还能用

假如咱们要把一行配置里的名字和路径保存下来，等原来的输入缓冲区已经另作他用，您还得能读到它们。您用 `string` 各存一份就很方便。

可咱们读日志时只留下两个整数，读完就不再需要字段的原文了。您要是想换成有几 KB 长的字段再比，可以把复制字符用的空间和容器扩容用的空间分开数。

## 参考

- [std::basic_string_view](https://en.cppreference.com/w/cpp/string/basic_string_view)，核对视图引用的字符序列。
- [std::basic_istringstream](https://en.cppreference.com/w/cpp/io/basic_istringstream)，查输入流怎样保存用来提取字段的字符串。
- [std::from_chars](https://en.cppreference.com/w/cpp/utility/from_chars)，查整数解析从哪里开始、又在哪里结束。
