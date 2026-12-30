---
title: "存取一次要转发两层，换测试替身非得这样写吗？"
description: "分层版 55 行，直接存取的版本 17 行。咱们逐层去掉 Facade 和 Service，保留 IStorage，把同一份上层代码分别接到测试替身、内存表和 Linux 进程环境上。"
chapter: 16
order: 33
difficulty: intermediate
platform: host
reading_time_minutes: 8
tags:
  - host
  - cpp-modern
  - intermediate
  - 工程实践
prerequisites:
  - "卷一·ch04: 指针基础"
related:
  - "局部耗时减半，整个请求能快多少：用 Amdahl 定律估算"
cpp_standard: [11, 17]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 存取一次要转发两层，换测试替身非得这样写吗？

咱们给存储类写个测试。您写进去的是 `"1"`，读出来的却是 `"mock"`，测试居然还通过了。咱们到底想查上层有没有调用 `put`，还是想查存储类有没有把值存对？

为了让测试能换上一个记录调用的替身（mock），咱们给存储接口外面包了两层。要是咱们逐层去掉转发代码，您还能换上这个替身吗？等到存取数据要用平台专有的函数了，咱们又该把这些调用写在哪儿？

## 一段看起来很合理的分层

配套代码放在了 `code/volumn_codes/ineffective-cpp/33-interface-single-impl/`。咱们对照 `layered/` 和 `direct/` 两种写法。在 `layered/` 的实现里，`DiskStorage` 实现了 `IStorage` 接口，调用方经过的还有 `Facade` 和 `Service`。下面摘的是 `storage.h`，省去了里面的 5 行注释：

```cpp
#pragma once
#include <string>

struct IStorage {
    virtual ~IStorage() = default;
    virtual void put(const std::string& k, const std::string& v) = 0;
    virtual std::string get(const std::string& k) = 0;
};
```

咱们从 `service.h` 里摘出 `Service`。请您留意构造时存下的引用，`put` 和 `get` 都通过它调用下一层的同名方法。`facade.h` 里的 `Facade` 也这样做，不过它存的是对 `Service` 的引用：

```cpp
struct Service {
    explicit Service(IStorage& s) : storage_(s) {}
    void put(const std::string& k, const std::string& v) { storage_.put(k, v); }   // 转发
    std::string get(const std::string& k) { return storage_.get(k); }              // 转发
    IStorage& storage_;
};
```

咱们在 `main.cpp` 里从 `Facade` 发起调用，经过两层转发才到了 `DiskStorage`：

```cpp
DiskStorage d;
Service s(d);
Facade f(s);
f.put("a", "1");
```

咱们在 `direct/` 的主程序里直接使用 `DiskStorage`。下面是它的头文件里的类定义：

```cpp
struct DiskStorage {
    void put(const std::string& k, const std::string& v) { data_[k] = v; }
    std::string get(const std::string& k) { return data_.count(k) ? data_[k] : ""; }
    std::map<std::string, std::string> data_;
};
```

咱们复测时在 Linux 上用 GCC 16.2.1 编译，两个主程序都开了 `-Wall -Wextra`，没有收到编译器的警告。您可以在配套目录里分别计时，下面的命令都包含链接：

```bash
time g++ -std=c++17 -O2 -Wall -Wextra layered/disk_storage.cpp layered/main.cpp -o /tmp/layered
time g++ -std=c++17 -O2 -Wall -Wextra direct/main.cpp -o /tmp/direct
```

## 代价

```text
             文件数    物理行    构建时间    可执行文件
layered        6        55       414 ms     23784 字节
direct         2        17       289 ms     18360 字节
```

咱们只数了 `layered/` 和 `direct/` 各自的头文件和源文件，包含了注释、空行和主程序。测试、构建配置和后面单独做实验的 `isolated/` 都没算进去。您沿着这 55 行里的 `put` 找下去，最后在 `DiskStorage::put` 里才见到了写入。读取用的是 `DiskStorage::get`。除了这两行，余下的 53 行还包括接口、转发、调用示例和文件里的注释与空行。

表里后两列是此前一次构建的记录。您重新计时可能会得到不同的结果。分层版那次多用了 125 毫秒（约 40%），可执行文件也大了约 5 KB。咱们只量了总时间和文件大小，没法从表里分出各层分别占了多少。

## 加一个方法要改几处

咱们给 `IStorage` 加一个 `remove(k)`，改完存储类的声明和实现，再往外查负责转发的两个类。您看看哪些文件得跟着改：

- `storage.h`：接口加一个纯虚函数
- `disk_storage.h`：实现类声明 `remove`
- `disk_storage.cpp`：实现 `remove`
- `service.h`：加一个转发
- `facade.h`：加一个转发

咱们数下来，分层版的生产代码要改五个文件，其中负责转发的只有 `Service` 和 `Facade`。您要是还想编过原来的分层版测试，得在 `test/mock.h` 里也实现新增的纯虚函数。否则 `MockStorage` 就成了抽象类，咱们就没法在测试里创建它了。连同替身就得改六个文件了。如果您在直接版里只做按键删除，咱们在类里加一个方法就够了。

## 那测试替换呢

咱们在 `test/` 里给两个版本各写了一个测试。要验证上层有没有调用过咱们的 `put`，咱们可以让一个替身记下调用次数。

在 `layered/` 版的测试里，咱们把 `MockStorage` 传给 `Service` 的构造函数。您再从 `Facade` 调用 `put`，就能在替身里查到调用的次数。您不用改这两层的实现。替身的 `get` 总是返回 `mock`，这个测试只检查了返回的固定字符串和写入次数。替身的 `put` 只记下键和调用次数，没用到表示写入值的形参 `v`，所以咱们编译测试时还收到了 `unused parameter` 警告。

到了 `direct/`，咱们直接构造 `DiskStorage`。它用的是 `std::map`，读写的都是内存里的数据，所以测试里可以写入一个值，再用 `get` 核对读回来的结果。测试还查了不存在的键会不会返回空串。

您要是同时建两个 `DiskStorage`，两版的区别就更明显了。分层版的 `fake_disk` 定义在实现文件里，两个对象用的是同一张表。直接版的 `data_` 是对象自己的成员。咱们向一个对象写入，另一个对象就读不到了。所以前面只用单个对象的对照，还不足以说明两版的行为完全相同。

如果哪天 `DiskStorage` 真要读写文件了，您可以给它一个临时目录，写完再核对文件里的内容。咱们要是只用眼前的替身，就不会有实际的文件读写了。磁盘满了或者目录没有写权限时，存储类到底怎么处理，咱们还得另外测。

## 逐层去掉转发，再跑一次测试

前面咱们从 55 行改到 17 行，连 `IStorage` 一起去掉了。光看行数您还分不清换替身到底用到了哪一层。咱们在 `isolated/` 里保留接口再试一回。

您看 `test_service.cpp`，咱们去掉了 `Facade`，直接调用 `Service` 的 `put` 和 `get` 就行了。咱们构造 `Service` 时传入的还是原来的替身。

```cpp
MockStorage mock;
Service service(mock);
service.put("a", "1");
const auto value = service.get("a");
```

咱们再去掉 `Service`，它原来接收的 `IStorage&` 该交给谁呢？笔者把主程序里写入再读回的逻辑挪到了 `client.cpp`，给 `save_and_read` 加了个 `IStorage&` 形参。至于传进来的是哪个类的对象，您在调用它的时候再选。

```cpp
std::string save_and_read(IStorage& storage)
{
    storage.put("a", "1");
    return storage.get("a");
}
```

咱们在 `test_client.cpp` 里构造 `MockStorage mock`，接着就能调用 `save_and_read(mock)` 了。请您在配套根目录里运行下面的命令。笔者特意给 `client.cpp` 加了 `-c`，这样咱们只编译出目标文件，等选好了存储实现再链接。

```bash
g++ -std=c++17 -O2 isolated/test_service.cpp -o /tmp/ic33_service
g++ -std=c++17 -O2 -c isolated/client.cpp -o /tmp/ic33_client.o
g++ -std=c++17 -O2 /tmp/ic33_client.o isolated/test_client.cpp -o /tmp/ic33_test
/tmp/ic33_service
/tmp/ic33_test
```

```text
service: puts=1 key=a get=mock
client: puts=1 key=a get=mock
```

咱们两次都查到了对键 `a` 的一次写入，也都拿到了替身返回的 `mock`。笔者又把 `save_and_read` 里的 `"1"` 改成了 `"2"`，重新编译后替身测试居然还是通过了。您回头看 `MockStorage::put` 就知道了，它根本没记下咱们写的值。

## 换平台实现，上层还要改吗

咱们在 `map_main.cpp` 里把分层版的 `DiskStorage` 传给 `save_and_read`，让它把值存进原来的内存表。刚才笔者故意写错值时，这个程序就报出了 `map: get=2`，退出码也变成了 `1`。下面咱们仍用原来写 `"1"` 的目标文件。

咱们在 `env_main.cpp` 里传给同一个函数的则是 `EnvStorage`。您看它的 `put`，键名 `a` 前面多了个 `IC33_`。笔者加这个前缀是为了避免改到同名的环境变量 `a`。咱们用 POSIX 的 `setenv` 写进程环境变量 `IC33_a`，读的时候用的是 `getenv`。

您看下面两条编译命令，咱们都用了测试时编好的 `/tmp/ic33_client.o`。笔者故意把环境变量的初值设成了 `0`，还在 `main` 里绕过 `EnvStorage` 又调了一次 `getenv`，看看变量到底变了没有。

```bash
g++ -std=c++17 -O2 /tmp/ic33_client.o isolated/map_main.cpp layered/disk_storage.cpp -o /tmp/ic33_map
g++ -std=c++17 -O2 /tmp/ic33_client.o isolated/env_main.cpp -o /tmp/ic33_env
/tmp/ic33_map
IC33_a=0 /tmp/ic33_env
```

```text
map: get=1
env: get=1 IC33_a=1
```

咱们这次从两边都读回了 `1`，环境变量也确实从 `0` 变成了 `1`。您可以再运行 `g++ -std=c++17 -MM isolated/client.cpp`，看看编译上层函数用到了哪些项目头文件。笔者这里只看到了 `client.h` 和 `layered/storage.h`。咱们把 `setenv` 留在了 `env_main.cpp`，编译内存版和替身测试时就不用带上它了。

::: warning 这次验证了哪些平台差异
咱们只在 Linux 上用进程环境变量模拟了文本键值存储。您从输出里看不出数据能不能存到文件里。笔者也没有在 Windows 上跑过这个例子。您要把上层源码用到另一个平台上，还得用目标平台的工具链重新编译验证。
:::

## 虚调用的代价

咱们另有一次一百万次 `put` 加 `get` 的计时记录，分层版用了 23 毫秒，直接版用了 25 毫秒。配套里的两个主程序各做一次读写，没包含那轮基准的循环。您不能拿两版的用时相减来估计一次虚调用的开销。

咱们在这次复测里单独编译 `layered/main.cpp`，给 g++ 加了 `-O2 -S`，能直接找到对 `DiskStorage` 两个成员函数的调用。您在源码里看到的两层转发，这次没有变成两层独立的函数调用。至于那轮计时的程序生成了什么指令，您还得查看它自己的汇编。

## -O0 也一样

咱们用 `-O0` 重新编译两个主程序，分层版用的时间仍然较长。您可以把结果和 `-O2` 的那次对照，别用编译时间去推算调用一次 `put` 的开销。

## 原来的写法什么时候还能用

如果咱们既要往本地文件里写，也要往云端的对象存储里写，就可以对照两边的读写操作，找出调用方确实需要的共同接口。

回到刚才的 `remove`，咱们保留 `IStorage`，每个要用的实现和替身仍得各自处理删除。咱们省下的是到 `Service` 和 `Facade` 里各写一遍转发。要是哪天您要求删除前检查权限，那笔者就会把 `Service` 留下来。咱们正好可以拿替身查一查，您用没有删除权限的身份发出请求时，`Service` 还会不会调用存储类的 `remove`？

## 参考

- [Martin Fowler：Remove Middle Man](https://refactoring.com/catalog/removeMiddleMan.html)，对照只负责转发的方法如何处理。
- [GCC：控制编译输出的选项](https://gcc.gnu.org/onlinedocs/gcc/Overall-Options.html#index-c)，查看 `-c` 和 `-S` 分别让编译停在哪一步。
- [Linux 手册：setenv(3)](https://man7.org/linux/man-pages/man3/setenv.3.html)，查看第三个参数如何控制是否覆盖已有的环境变量。
