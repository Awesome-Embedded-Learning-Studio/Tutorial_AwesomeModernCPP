---
title: "同进程传结构体：一百万次 JSON 往返共约 163 毫秒"
description: "同进程内传递 Packet，一百万次转成 JSON 再读回共用 163 毫秒，直接传结构体用了 418 微秒。两组耗时相差约 400 倍，怎样知道两边实际算了什么？"
chapter: 16
order: 22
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
  - "给一百万个键建索引：map 和排序 vector 各申请了多少内存"
cpp_standard: [11, 17]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 同进程传结构体：一百万次 JSON 往返共约 163 毫秒

咱们手里已经有一个 `Packet`，接收它的函数要用的也是 `Packet`。如果您在中间插入一段 JSON 文本，写完了又立刻读回来，这趟转换花的时间有多少？

## 一段看起来很合理的序列化

您可以在仓库里找到配套的实验目录：

```text
code/volumn_codes/ineffective-cpp/22-format-round-trip/
```

咱们在 `roundtrip/` 里经过一次文本转换，而 `direct/` 里的接收函数直接用结构体。下面摘的是 `roundtrip/wire.h`，除了开头的 6 行注释，还省去了 `from_json` 上方的说明：

```cpp
#pragma once
#include <cstdint>
#include <cstdio>
#include <string>

struct Packet {
    uint32_t seq;
    uint32_t len;
    int32_t payload[3];
};

inline std::string to_json(const Packet& p) {
    return "{\"seq\":" + std::to_string(p.seq) + ",\"len\":" + std::to_string(p.len) +
           ",\"payload\":[" + std::to_string(p.payload[0]) + "," + std::to_string(p.payload[1]) + "," + std::to_string(p.payload[2]) + "]}";
}

inline Packet from_json(const std::string& s) {
    Packet p{};
    auto find_num = [&](const char* key) -> int64_t {
        auto k = s.find(key);
        if (k == std::string::npos) return -1;
        k = s.find(':', k) + 1;
        int64_t v = 0;
        while (k < s.size() && s[k] >= '0' && s[k] <= '9') { v = v * 10 + (s[k] - '0'); ++k; }
        return v;
    };
    p.seq = static_cast<uint32_t>(find_num("\"seq\""));
    p.len = static_cast<uint32_t>(find_num("\"len\""));
    auto k = s.find("[");
    for (int i = 0; i < 3 && k != std::string::npos; ++i) {
        int64_t v = 0;
        while (k < s.size() && !(s[k] == '-' || (s[k] >= '0' && s[k] <= '9'))) ++k;
        bool neg = s[k] == '-';
        if (neg) ++k;
        while (k < s.size() && s[k] >= '0' && s[k] <= '9') { v = v * 10 + (s[k] - '0'); ++k; }
        p.payload[i] = static_cast<int32_t>(neg ? -v : v);
    }
    return p;
}
```

咱们打开 `roundtrip/main.cpp`，发送方和接收方都写在了同一个循环里。每轮改变的是序号，您可以顺着 `json` 看它怎么把两端接起来：

```cpp
in.seq = i;
std::string json = to_json(in);       // 转换 1:序列化
Packet out = from_json(json);         // 转换 2:解析
sink += out.payload[0] + out.payload[2];
```

咱们用 g++ 的 `-O2` 档编译，每版都把一百万次传递放在了同一个计时区间里。下面是早前一轮的记录，两边打印的累加值为什么不同，您可以对照后面的直接版循环：

```text
json round-trip: 163191 us (sink=400000000)
struct pass:        418 us (sink=400999999)
```

咱们把第一行的用时换算成毫秒，得到的是约 163 毫秒。第二行只用了 418 微秒，两次总用时的比值约为 400 倍。编译时咱们还开了 `-Wall -Wextra`，没有收到有关多做转换的警告。

## 163 毫秒花在哪

您可以从 `to_json` 里数出五次 `std::to_string` 调用。序号和长度各转了一回，负载里的三个整数也各转了一回。转换得到的十进制字符还得和字段名拼在一起。咱们不能按源码里加号的个数去数堆分配，临时字符串已有的存储也可能接着用。

等字符串交到了 `from_json`，咱们又得找出字段名和冒号的位置，从字符里逐位读回原来的整数。您看 `find_num` 里的 `v`，每读到一个数字都要更新它的值。后面读 `payload` 元素的循环另有一个同名的局部变量。

咱们写的 `from_json` 只用来读上面生成的文本。您换个带空白或转义的输入，它就未必能正确读取了。这里的 163 毫秒只属于本次实验，咱们没拿通用 JSON 库做速度比较。

## 读回来的长度可信吗

咱们给 `payload` 留了三个元素，写出的 `len` 是 3，解析后得到的也还是 3。可要是您故意把 `len` 填错，`from_json` 会检查它和数组里的元素个数是否一致吗？

咱们从代码里可以看出，读取 `len` 和解析数组是分开做的。直接传结构体同样会保留原来写错的长度，您仍然得在使用长度前检查它。

咱们再跟一次 `seq`。它的类型是 `uint32_t`，写成了十进制文本以后，解析器用 `int64_t` 累加各位的值，再转回原来的 `uint32_t`。就算序号超过了 2 的 31 次方，咱们用来累加的 `int64_t` 仍能精确表示它。

如果您交进来的是任意文本，情况就不同了。执行 `v * 10` 和后面的加法之前，咱们得保证结果小于 2 的 63 次方。这里能保证的是 `uint32_t` 写出的非负数都能用 `int64_t` 表示。

## 修法：直接传

咱们在 `direct/main.cpp` 里直接把原对象的引用传给 `consume`。下面把接收函数和 `main` 里的计时部分放在一起，省去了输入和循环次数的定义：

```cpp
__attribute__((noinline)) long long consume(const Packet& p) { return p.payload[0] + p.payload[2]; }

// main 内
volatile uint32_t seq_sink = 0;
long long sink = 0;
auto t0 = std::chrono::steady_clock::now();
for (int i = 0; i < N; ++i) {
    in.seq = static_cast<uint32_t>(i);
    seq_sink = in.seq;
    sink += consume(in);
}
auto t1 = std::chrono::steady_clock::now();
sink += seq_sink;
```

本机的 `Packet` 占 20 字节。咱们要比较的是直接读取结构体与写出文本再解析，所以给接收函数加了 `noinline`，方便您在汇编里查找这次调用。咱们在 Linux 上用 GCC 16.2.1 复核这段循环，汇编里能看到它传入地址并调用了 `consume`。

您看两个程序各自的 `sink`。每轮加的都是负载里的首尾两项，循环结束时两版分别累加出来的值都是 `400000000`。直接版的循环还把序号写入了 `volatile` 变量。到了第二次读钟以后，咱们才把末次序号 `999999` 加进总和，所以打印出来的是 `400999999`。这两次计时比较的是各自的整个循环，您不能从比值推断复制一个结构体要多久。

## 接收方需要什么格式

换成另一个进程里的接收方，咱们得问清楚它能读取什么。要是您自己设计定宽的二进制协议，还得和对方约定每个字段的宽度和字节序。要是双方约定的格式是 JSON，接收方就需要相应的解析过程。

咱们没有测其他传输格式。前面的 400 倍只比较了配套里的两个程序，不能拿来估计网络通信的用时。

## 加一个字段要改几处

假如您给 `Packet` 加一个 `checksum` 字段，咱们得在 `to_json` 里写出它的值，再到 `from_json` 里读取新增的字段。

要是您手里还有老版本写出的文本，里面就没有新增的字段。咱们得决定是接受没有校验和的旧记录，还是让调用方收到明确的错误。

在直接传递的版本里，咱们改了结构体的定义，接收函数仍然可以按原来的方式读负载。要是还得核对收到的校验和，您就得给接收方加上相应的检查。

## -O0 也一样

咱们改用 `-O0` 再跑一回，和 `-O2` 下的结果一样，直接传递用的时间较短。两档的具体耗时并不相同。

## 原来的写法什么时候还能用

如果您要把报文存到文件里，方便以后用别的工具打开，咱们可以在写文件的时候再生成文本。眼前这个接收函数只读负载里的整数，直接把已有的 `Packet` 交给它就够了。

## 参考

- [Martin Fowler：First Law](https://martinfowler.com/bliki/FirstLaw.html)，作者谈的是分布式对象设计。本篇的同进程计时来自配套实验。
