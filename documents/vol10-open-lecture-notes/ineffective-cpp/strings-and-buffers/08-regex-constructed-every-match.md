---
title: "每行日志都匹配同一个模式，正则对象也得每回都构造吗？"
description: "同一个模式反复查日志，构造正则对象的循环平均每轮约 1 微秒。把构造移到循环外，100 万次搜索在早前的实验中少用了约 1 秒。另用 find 和 from_chars 读整数，约用 7 毫秒。为什么不能把约 140 倍的用时比当成同一种操作的提速？"
chapter: 16
order: 8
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
  - "解析日志只取两个字段，为什么把每个字段都拷了一份？"
cpp_standard: [11, 17]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 每行日志都匹配同一个模式，正则对象也得每回都构造吗？

请您把构造 `std::regex` 的语句从循环里挪到循环外面。咱们还是拿同一个模式去查同一行日志，匹配的那行代码也没动。光这么一挪，用时就少了将近一半。

## 把构造单独量一遍

咱们要找的是 `id=` 后面的数字。请您打开配套目录，里面的 `ineffective.cpp` 每回都构造正则对象，`fixed.cpp` 里才有复用对象和直接读整数的对照：

```text
code/volumn_codes/ineffective-cpp/08-regex-constructed-every-match/
```

您别照着 `ineffective.cpp` 文件头的注释等三项计时。这个程序只印两段循环的用时，末行的 `hits` 是累计匹配到的数字串长度。咱们在头一个循环里构造正则对象，再用它搜索给定的日志。第二个循环去掉了搜索，只留下构造和每轮结束时的析构。下面省去了文件开头的 8 行注释和一个空行：

```cpp
#include <chrono>
#include <cstdio>
#include <regex>
#include <string>

const std::string line = "2026-12-28 10:00:00 INFO worker-7 handled request id=12345";

int main() {
    constexpr int N = 1000000;
    long long hits = 0;

    auto t0 = std::chrono::steady_clock::now();
    for (int i = 0; i < N; ++i) {
        std::regex re("id=(\\d+)");                 // 每次都编译模式
        std::smatch m;
        if (std::regex_search(line, m, re)) hits += m[1].length();
    }
    auto t1 = std::chrono::steady_clock::now();
    std::printf("construct each: %lld us\n",
                static_cast<long long>(std::chrono::duration_cast<std::chrono::microseconds>(t1 - t0).count()));

    t0 = std::chrono::steady_clock::now();
    for (int i = 0; i < N; ++i) {
        std::regex re("id=(\\d+)");                 // 只构造，不匹配，量构造本身的代价
        (void)re;
    }
    t1 = std::chrono::steady_clock::now();
    std::printf("regex ctor only: %lld us\n",
                static_cast<long long>(std::chrono::duration_cast<std::chrono::microseconds>(t1 - t0).count()));

    std::printf("hits=%lld\n", hits);
    return 0;
}
```

原版的正则接口从 C++11 起就能用了。您在 `fixed.cpp` 里还能看到直接读整数的循环。咱们在里面用了 C++17 提供的 `std::from_chars`。本次复测用的是 Linux x86_64 上的 g++ 16.2.1 和 libstdc++。咱们在配套目录里分别编译、运行，两份程序都没收到编译器的警告：

```bash
g++ -std=c++17 -O2 -Wall -Wextra ineffective.cpp -o /tmp/regex_each
g++ -std=c++17 -O2 -Wall -Wextra fixed.cpp -o /tmp/regex_once
/tmp/regex_each
/tmp/regex_once
```

咱们把早前笔记里摘下的读数列在下面。那次没留齐三遍的输出，您可以用命令核对各段循环做的事，实际的耗时会随机器和负载变化：

```text
construct each: 2105114 us
regex ctor only: 1002827 us
hits=5000000
```

100 万次构造加匹配用了约 2.1 秒。您看只构造不匹配的循环，同样跑了 100 万遍，花了约 1 秒。这里面还包括正则对象析构的时间。咱们明明连日志都没交给 `regex_search`，光反复创建和销毁同一个模式的对象就花了这么久。

## 构造里发生了什么

咱们写的 `std::regex` 是 `std::basic_regex<char>` 的别名。您看 cppreference 对构造函数的说明，末尾的 `f` 就是用来选择模式语法等选项的参数。咱们没传这个参数，用的是默认的 ECMAScript 语法：

```text
Constructs a new regular expression from a sequence of characters interpreted according to the flags f.
```

您看 `id=(\d+)`。开头的 `id=` 要和日志里的原文对上，圆括号里的 `\d+` 匹配一个或多个数字。匹配成功了，咱们能从匹配结果里单独取出这串数字，这就是捕获组的用处。

咱们用的 libstdc++ 在构造时就把模式编译成了状态机。等您传入日志，程序可以根据读到的字符判断下一步该匹配什么。

为了看看构造期间有没有分配内存，咱们另写了一个计数程序。您在两个配套程序里看不到下面的读数。咱们替换了全局的 `operator new` 和 `operator new[]`，也给两者接收 `std::nothrow_t` 的重载加上了计数。

咱们把两种模式的字符串都准备好才开始计数。对每种模式咱们只构造一个正则对象，等它离开作用域就读出累计的申请次数和字节数。测完了第一种，咱们把两个计数器清零再测第二种。

咱们在本机测上面完整的编号模式，数到了 11 回申请，共请求了 2336 字节。换成后面匹配邮箱地址的模式，咱们数到了 38 回，共请求了 4990 字节。

咱们回到查编号的模式 `id=(\d+)`。假如您漏写了末尾的右括号，交给构造函数的模式就只剩七个字符了。程序会等到调用 `regex_search` 才报错吗？咱们在构造函数的异常说明里就能找到答案：

```text
std::regex_error if the supplied regular expression is not valid.
```

咱们在构造时就会遇到 `std::regex_error`。补回编号模式末尾的右括号以后，您可以查查 `std::regex_search` 的参数。它接收的是正则对象的常量引用，所以咱们可以把同一个对象交给它反复用。

## 把正则对象的构造移到循环外

咱们对比 `fixed.cpp` 的头一个循环和原来的写法，只把 `re` 的定义挪到了计时之前。请您看循环里的 `smatch`，为了让两版的其他操作保持一致，咱们每回仍然新建一个匹配结果对象。下面略去了文件头的 3 行注释、一个空行和 5 条包含指令，只摘出计时附近的代码：

```cpp
std::regex re("id=(\\d+)");                     // 构造一次
auto t0 = std::chrono::steady_clock::now();
for (int i = 0; i < N; ++i) {
    std::smatch m;
    if (std::regex_search(line, m, re)) hits += m[1].length();
}
auto t1 = std::chrono::steady_clock::now();
```

咱们在早前的笔记里把这段用时记成了 1089343 微秒。您和前面约 2.1 秒的读数相比，能看到用时少了将近一半。这里没算上循环外那次构造的时间。

## 知道了数字在哪儿，还能怎么读

您再看固定的输入 `id=12345`，咱们要的数字紧跟在等号后面。能不能用 `string::find` 找到前缀的位置，再从等号后面开始读呢？下面是 `fixed.cpp` 里第二段计时循环的主体：

```cpp
size_t p = line.find("id=");
if (p != std::string::npos) {
    int id = 0;
    std::from_chars(line.data() + p + 3, line.data() + line.size(), id);
    hits += id;
}
```

咱们让 `find` 找出第一个 `id=`，再把等号后面的字符交给 `from_chars` 读成整数。您看正则版的 `m[1].length()`，每轮累加的是数字串的长度。这里的 `hits += id` 却把整数本身加了进去。

您在配套程序的末行还会看到一个挺大的数。`fixed.cpp` 的两个循环共用同一个 `hits`，咱们把两段各跑一百万遍，得到的合计是 `12350000000`，也就是每轮的 `5` 和 `12345` 分别累加一百万次的结果。

咱们早前摘下的直接解析用时是 7665 微秒。复用正则对象的循环用时除以这个数，得到的比值约为 140。您要比较两种办法找出同一段数字要多久，还得让两边交回相同的结果。

::: warning 找到前缀以后，数字一定能读出来吗
咱们假定第一个 `id=` 后面跟的是不带符号的十进制数字。这里的数值还得在 `int` 的范围内。可要是您遇到 `id=x id=73` 或者 `id=-7`，程序又会读到什么呢？

您只改配套程序的输入，还得从最后的累加值里猜哪一步出了错。咱们把计时循环拿掉，单独对这两行带有 `id=` 的输入各试一次。下面的程序可以用前面的 C++17 选项单独编译：

```cpp
#include <charconv>
#include <cstdio>
#include <regex>
#include <string>
#include <type_traits>

int main() {
    static_assert(std::is_same_v<std::regex, std::basic_regex<char>>);
    std::regex re(R"(id=(\d+))");
    for (std::string s : {"id=x id=73", "id=-7"}) {
        std::smatch m;
        bool found = std::regex_search(s, m, re);
        auto first = s.data() + s.find("id=") + 3;
        int id = 0;
        auto [ptr, ec] = std::from_chars(first, s.data() + s.size(), id);
        std::printf("%s: regex=%s ok=%d used=%td id=%d\n", s.c_str(),
                    found ? m[1].str().c_str() : "none",
                    ec == std::errc{}, ptr - first, id);
    }
}
```

咱们让 `regex` 这一列显示捕获到的数字串，没匹配上的时候就印 `none`。后面三项分别是整数转换有没有成功、读了几个字符和 `id` 的值：

```text
id=x id=73: regex=73 ok=0 used=0 id=0
id=-7: regex=none ok=1 used=2 id=-7
```

您看头一行，正则找到了后面的编号，整数转换在头一个前缀后面就失败了。再看有负号的输入，正则没找到相应的数字串，有符号整数的转换却能读出负数。

咱们处理实际日志时得检查 `from_chars` 的返回值。`ec` 能告诉您有没有转换成功，`ptr` 会停在第一个没读的字符或输入区间的末尾。您还得按字段的要求检查符号和结束位置，再决定遇到无效的编号时要不要继续找。
:::

## 换个模式，构造一次要花多久

咱们另外写了个小程序，把两种模式的字符串都准备好再开始计时。每轮都构造一个新的正则对象，把 `mark_count()` 返回的捕获组个数加到计数器里，再让局部对象在本轮结束的时候析构。拿 `id=(\d+)` 跑了 10 万遍，咱们算出的每轮平均用时约为 1 微秒。请您再看用来匹配邮箱地址的模式：

```text
[a-z0-9._%+-]+@[a-z0-9.-]+\.[a-z]{2,}
```

换成了邮箱模式，咱们量到的每轮平均用时约为 2.7 微秒。咱们还做了一次对照，让程序每轮都复制一个现成的 `std::string`，累加它的 `size()` 再让对象析构。两种输入下的记录在 1 到 9 纳秒之间。您看这些数的时候，得把循环里的其他操作也算进去。

## 换成 -O0，构造循环的用时变了吗

咱们用 `-O0` 关掉优化，再和 `-O2` 下的结果对照。您看 `ineffective.cpp` 的只构造循环，关掉优化以后用的时间更长。`fixed.cpp` 里复用正则的循环也慢了。

咱们还把前面另写的分配计数程序按同样的办法编译了两次。对照关掉优化和用 `-O2` 的结果，两种模式各自的申请次数相同。请您留意开头没有警告的说法只适用于两份配套程序。咱们在额外的计数程序上开了优化和相同的警告选项，收到了和分配、释放有关的警告。

## 模式什么时候需要重新编译

假如您让用户输入一条搜索规则，咱们可以在规则改变的时候重新构造正则对象。只要用的还是同一条规则，您查下一行日志时仍然能用刚才的对象。

要是您处理的日志格式像例子里一样固定，您可以试试直接查找前缀。换成上面的邮箱模式，字符的取值和重复次数都有要求，咱们用正则表达式就能把这些条件写在一起。

> 请您留意开头的计时范围，约 1 秒是整个构造循环的用时，不能当成任何一种模式的固定开销。

## 参考

- [正则表达式的构造](https://en.cppreference.com/w/cpp/regex/basic_regex/basic_regex)，请您对照漏掉右括号时抛出的异常。
- [std::regex_search](https://en.cppreference.com/w/cpp/regex/regex_search)，您可以查查接收正则对象的参数类型。
- [std::from_chars](https://en.cppreference.com/w/cpp/utility/from_chars)，咱们可以查返回值里的指针停在哪里。
