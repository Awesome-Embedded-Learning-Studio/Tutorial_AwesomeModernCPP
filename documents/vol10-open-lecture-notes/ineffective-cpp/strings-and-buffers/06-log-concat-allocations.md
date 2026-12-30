---
title: "拼一条日志，申请了三回内存：用 + 连接 string 的隐形代价"
description: "本机的 libstdc++ 可以把 15 字节的短字符串放在对象里。拼一行 65 字节的日志，用 + 申请了 3 回共 225 字节，改用 reserve 和 += 只申请 1 回 82 字节。第一轮里，前一种写法的用时约为后一种的 2.6 倍。在 -O2 下，末尾加个换行符为什么还要再申请一次？"
chapter: 16
order: 6
difficulty: intermediate
platform: host
reading_time_minutes: 7
tags:
  - host
  - cpp-modern
  - intermediate
  - 容器
  - 优化
prerequisites:
  - "卷一·ch04: 指针基础"
related:
  - "日志关着，参数还是算了三千次：函数参数在调用之前求值"
cpp_standard: [11, 17]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 拼一条日志，申请了三回内存：用 + 连接 string 的隐形代价

咱们用 `+` 把日志级别、错误码和消息连起来，想在哪儿加个空格也一目了然。可您在末尾添了个换行符，会不会又得申请一块内存？笔者还真得回去看看，换行之前的字符串里还剩多少地方。

## 在哪儿数申请次数

您可以在仓库里找到配套的程序：

```text
code/volumn_codes/ineffective-cpp/06-log-concat-allocations/
```

咱们打开 `ineffective.cpp`，里面的全局分配函数 `operator new` 换了个写法。程序每调用它申请一回内存的时候，咱们就在函数里记下它请求的字节数。

> 咱们在下面的代码里略去了开头的 8 行注释和一个空行。

请您留意 `main` 里清零两个计数器的位置。咱们已经构造好了 `level` 和 `msg`，所以头一行输出只统计随后拼一行日志时的申请。`bytes` 加的都是传给分配函数的字节数：

```cpp
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <new>
#include <string>

static long g_allocs = 0, g_bytes = 0;
void* operator new(std::size_t sz) {
    ++g_allocs;
    g_bytes += static_cast<long>(sz);
    if (void* p = std::malloc(sz)) return p;
    throw std::bad_alloc();
}
void operator delete(void* p) noexcept { std::free(p); }
void operator delete(void* p, std::size_t) noexcept { std::free(p); }

std::string log_line_plus(const std::string& level, int code, const std::string& msg) {
    return "[" + level + "] code=" + std::to_string(code) + " msg=" + msg + "\n";   // 每个都造一个临时
}

int main() {
    const std::string level = "INFO";
    const std::string msg = "connection reset by peer while reading header";
    g_allocs = 0; g_bytes = 0;
    std::string a = log_line_plus(level, 42, msg);
    std::printf("plus: allocs=%ld bytes=%ld len=%zu\n", g_allocs, g_bytes, a.size());

    constexpr int N = 1000000;
    auto t0 = std::chrono::steady_clock::now();
    for (int i = 0; i < N; ++i) { auto s = log_line_plus(level, 42, msg); (void)s; }
    auto t1 = std::chrono::steady_clock::now();
    std::printf("plus: %lld us\n",
                static_cast<long long>(std::chrono::duration_cast<std::chrono::microseconds>(t1 - t0).count()));
    return 0;
}
```

咱们当时在 x86_64 上用 g++ 16.2.1 和 libstdc++ 做实验。刚才的 `ineffective.cpp` 用 `+` 拼接，另一个程序 `fixed.cpp` 用 `reserve` 预留了空间，再用 `+=` 追加日志的各个部分。

您可以在配套目录里用下面的命令编译，要关掉优化就把命令里的 `-O2` 换成 `-O0`：

```bash
g++ -std=c++17 -O2 ineffective.cpp -o /tmp/log_plus
g++ -std=c++17 -O2 fixed.cpp -o /tmp/log_append
/tmp/log_plus
/tmp/log_append
```

咱们把两个程序各跑了三遍。下面是早前 `-O2` 实验里 `+` 版头一遍的输出：

```text
plus: allocs=3 bytes=225 len=65
plus: 71546 us
```

拼出 65 字节的日志，咱们一共申请了 3 回内存，合计申请了 225 字节。您再看输出的第二行，100 万次拼接用了约 72 毫秒。计时循环里仍然用的是带计数的分配函数。咱们另外加上 `-Wall -Wextra` 重新编译了两个程序，没收到编译器的警告。

## 哪几个加号后面多了一次申请

您数数 `return` 里面的加号，明明写了六个，怎么只申请了三回呢？咱们把表达式拆成六步，看看每一步的长度和容量。

请您在 `ineffective.cpp` 的副本里加上 `#include <utility>`，再用下面这段代码替换 `log_line_plus` 的函数体。咱们只跟踪一行日志，把 `main` 里从 `constexpr int N` 到最后一次打印的计时部分删掉，保留末尾的 `return 0`：

```cpp
    auto show = [](const std::string& s) {
        std::printf("len=%zu capacity=%zu allocs=%ld bytes=%ld\n",
                    s.size(), s.capacity(), g_allocs, g_bytes);
    };
    auto a = "[" + level;
    show(a);
    auto b = std::move(a) + "] code=";
    show(b);
    auto c = std::move(b) + std::to_string(code);
    show(c);
    auto d = std::move(c) + " msg=";
    show(d);
    auto e = std::move(d) + msg;
    show(e);
    auto line = std::move(e) + "\n";
    show(line);
    return line;
```

您看第二步的 `std::move(a)`。原式里加号左边接的是上一步返回的临时字符串。咱们给它取了名字叫 `a`，您直接写 `a + ...` 就会把左边当成左值。为了让下一步仍然选中接受右值的重载，咱们每次打印完都用 `std::move` 把上一步的结果传下去。

请您把 `len` 和 `capacity` 放在一起看，前者是已经写入的长度，后者是当前缓冲区能容纳的字符数。下面是咱们跟踪六步时印出的记录，各行的 `allocs` 和 `bytes` 都是累计数：

```text
len=5 capacity=15 allocs=0 bytes=0
len=12 capacity=15 allocs=0 bytes=0
len=14 capacity=15 allocs=0 bytes=0
len=19 capacity=30 allocs=1 bytes=31
len=64 capacity=64 allocs=2 bytes=96
len=65 capacity=128 allocs=3 bytes=225
```

头三步的申请次数一直是零。咱们用的 libstdc++ 在 `string` 对象里留了一小块地方，能放下 15 字节的内容。咱们把这个做法叫作短字符串优化，它的英文名是 `small string optimization`，常用的缩写是 SSO。

您从 `"[INFO"` 数起，开头的 5 个字符放得下。拼到 `"[INFO] code=42"` 的时候，咱们也只用了 14 个字符，离 15 字节的上限还差一个。第四步添的是空格加 `msg=`，长度一下到了 19 个字符。越过了 15 字节，咱们才看到第一次申请。

接下来请您留意容量。咱们用的库在空间不够时，会把需要的长度和原来容量的两倍作比较。第五步需要的长度是 64 个字符，比容量 30 的两倍 60 还多，咱们看到新的容量直接取了 64。程序申请的却是 65 字节，因为结尾的 `\0` 也得占一个字节。

您再看最后一步。加换行符以后要放的字符有 65 个，已经超过了 64 个字符的容量，不过还用不到 128 个。库把容量翻到了 128，连同结尾的空字符就得申请 129 字节。咱们把三次申请的 31、65、129 相加，正好是前面记下的 225 字节。

那 `operator+` 每次到底返回什么呢？咱们可以查查 cppreference 的说明：

```text
Returns a string containing characters from lhs followed by the characters from rhs.
```

您把 `lhs` 和 `rhs` 换成加号左边和右边的字符串，读出来的就是拼接顺序。咱们还得看加号两边的参数类型。比如您把 `msg` 拼到临时字符串的末尾，相应的重载可以在左边的字符串上追加内容。原来的容量够用时，就有机会沿用原来的缓冲区。

## 消息只剩两个字符，还要申请内存吗

咱们原以为把 `msg` 缩到两个字符就够了，结果程序印出的是 `allocs=1 bytes=31`，跟预想的 0 回对不上。您往前找找第一次申请的位置，咱们还没有拼到消息的部分。单是已经写好的前缀 `"[INFO] code=42 msg="`，就已经有 19 个字符了。

要是再把消息加长呢？咱们只改 `msg` 的长度，换成了 100 个字符以后，计数变成了 3 回，共申请了 390 字节。

## 给整行日志留够空间

> `fixed.cpp` 里咱们沿用了原来的计数办法。下面只摘出了拼接函数，省去了开头的 3 行注释、一个空行和 5 条包含指令。

既然拼前缀就得申请内存了，咱们能不能连后面要用的地方也一起留出来？您看下面的 `reserve`：

```cpp
std::string log_line_append(const std::string& level, int code, const std::string& msg) {
    std::string s;
    s.reserve(level.size() + msg.size() + 32);    // 一次预留
    s += '[';
    s += level;
    s += "] code=";
    s += std::to_string(code);
    s += " msg=";
    s += msg;
    s += '\n';
    return s;
}
```

咱们在追加字符前调用 `reserve`，想告诉字符串的是什么？您看 cppreference 的说明：

```text
Informs a std::basic_string object of a planned change in size, so that it can manage the storage allocation appropriately.
```

咱们提前告诉字符串准备装多少内容。`reserve` 保证容量至少达到请求的大小。后面的 `+=` 就可以往留好的地方追加，连末尾的换行符也放得下了。您看三遍运行的计数，得到的都是 `allocs=1 bytes=82 len=65`。

不过 `fixed.cpp` 开头那句没有临时字符串的注释得改个说法。您看 `std::to_string(code)`，它返回的仍是一个临时字符串。这里把 `42` 转成了两个字符，咱们没看到它另申请内存。

咱们用同样的办法计时，三次的用时分别是 27505 / 28146 / 27910 微秒。拿两个程序各自头一遍的结果相比，`+` 版的用时约为预留版的 2.6 倍。您要是打开 `ineffective.cpp`，会发现文件头的注释把这个倍数的方向写反了。

您看 `reserve` 里的 32，咱们给得有点多了。把级别和消息的长度撇开，剩下的固定字符有 14 个，错误码在这个例子里又占了两位。咱们在 `fixed.cpp` 的副本里按实际长度把容量预留到 65，分配函数收到的是一次 66 字节的申请。和上面的预留版相比，申请的空间少了 16 字节，申请的次数仍然是 1 回。

## 换成 -O0，申请次数变了吗

咱们换回配套目录里没改过的两个程序，把优化选项改成了 `-O0` 再编译。消息还是原来的那一行，预留量也恢复成了 `level.size() + msg.size() + 32`。您对照 `-O2` 下的第一行输出，`+` 版仍然申请了三回共 225 字节，预留版只申请了一回 82 字节。

这回咱们量到的用时和 `-O2` 时不同。`+` 版用了 671469 微秒，预留版用了 332842 微秒。咱们在 `-O2` 下节省了时间，申请的次数却没变。

## 原来的写法什么时候还能用

如果只是在日志级别的两侧加上方括号，您用 `+` 就挺清楚。在咱们这次用的库里，拼好的内容没超过 15 字节，字符串自己的小缓冲就够了。可要是您还得拼上错误码和消息，咱们连末尾的换行符都得算进预留的长度里。

> C++20 还提供了 `std::format`。咱们另用 `-std=c++20` 拼过同样的一行，只数到了 1 回申请，用了 66 字节。您用 C++11 或 C++17 编译前面两份程序时，用不到这个额外的接口。

## 参考

- [operator+](https://en.cppreference.com/w/cpp/string/basic_string/operator%2B)，您可以按左右两边的参数类型，找出每一步用的重载。
- [reserve](https://en.cppreference.com/w/cpp/string/basic_string/reserve)，核对预留容量的要求。咱们数到的 1 回申请是本例的实测结果。
