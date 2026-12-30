---
title: "创建 Config 的链式调用里，哪一步真的创建了对象？"
description: "给 Config 设置超时和名字，示例连取两次引用才调用 create。三层工厂版共 42 行，直接构造只要 15 行。对照两版怎样加字段，再看这 15 行能不能让测试自己指定配置。"
chapter: 16
order: 34
difficulty: intermediate
platform: host
reading_time_minutes: 7
tags:
  - host
  - cpp-modern
  - intermediate
  - 工程实践
prerequisites:
  - "卷一·ch04: 指针基础"
related:
  - "存取一次要转发两层，换测试替身非得这样写吗？"
cpp_standard: [11, 14, 17]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 创建 Config 的链式调用里，哪一步真的创建了对象？

咱们想要一个叫 `app` 的配置对象。您看示例里的调用顺序，程序拿到了注册表，又取了工厂的引用，然后才调用 `create` 创建您要的配置。假如要换的是超时值，您会从哪一层改起？

## 一段看起来很合理的工厂

配套代码放在了 `code/volumn_codes/ineffective-cpp/34-factory-of-factory/`。咱们把 `three/` 里的工厂和 `direct/` 里的直接构造放在一起比。您读 `three/factories.h` 时，可以找找哪一行真的给配置取了名字。下面略去了 5 行注释：

```cpp
#pragma once
#include <memory>
#include <string>

struct Config {
    int timeout;
    std::string name;
};

struct ConfigFactory {
    static std::unique_ptr<Config> create(const std::string& name) {
        auto c = std::make_unique<Config>();
        c->timeout = 30;
        c->name = name;
        return c;
    }
};

struct FactoryRegistry {
    static ConfigFactory& config() {
        static ConfigFactory f;
        return f;
    }
};

struct RegistryFactory {
    static FactoryRegistry& get() {
        static FactoryRegistry r;
        return r;
    }
};
```

咱们在 `main.cpp` 里是这么用的：

```cpp
auto cfg = RegistryFactory::get().config().create("app");
```

咱们把 `direct/` 里的两处代码放在一起对照。空行上面是 `config.h` 的类型定义，下面两句摘自 `main` 的函数体：

```cpp
struct Config {
    int timeout = 30;
    std::string name;
};

Config cfg;
cfg.name = "app";
```

直接版用了 C++11 的默认成员初始化，工厂版里的 `std::make_unique` 则要到 C++14 才有。咱们复测时统一选了 C++17，开了 `-Wall -Wextra` 也没收到警告。您可以在配套目录里分别计时：

```bash
time g++ -std=c++17 -Wall -Wextra -O2 three/main.cpp -o /tmp/three
time g++ -std=c++17 -Wall -Wextra -O2 direct/main.cpp -o /tmp/direct
```

咱们运行两份程序都正常退出了。您按上面的命令复测，用时包括了编译和链接。下表保留的是早前一次构建的记录，当时没有注明链接是否也算在了里面。行数按头文件与主程序的物理行统计，注释和空行也算了进去。

## 代价

```text
             代码行    编译时间    可执行文件
three          42       246 ms     16648 字节
direct         15       190 ms     16608 字节
```

咱们回到工厂版的 42 行。`create` 调用了一次 `make_unique`，随后给两个成员赋了值。您再往下看，另外两个静态函数各自返回的都是对局部静态对象的引用。

表里两次编译的用时差了 56 毫秒。咱们没有单独计量解析 `<memory>` 的时间，所以不能把差额全算到这个头文件上。

## 三层工厂各解决了什么问题

咱们读到 `create` 里的两次赋值时，对象已经构造好了。您要是想让所有调用方都按同样的办法设置配置，把两次赋值集中在 `create` 里就方便了。

您再看 `FactoryRegistry`。要是咱们打算按名字挑工厂，应该在哪儿把名字传进去？这里的 `config()` 连参数都没有，名字是到了 `create` 才用上的。

您再看 `RegistryFactory::get()`，返回的 `r` 是函数内的静态对象。咱们再次调用 `get()`，拿到的仍然是同一个注册表。

咱们现在可以回头读那行创建代码了。`get()` 和 `config()` 各取了一次引用，两处都没根据 `app` 选择不同的实现。您甚至可以直接写 `ConfigFactory::create("app")`，因为 `create` 是公开的静态函数。

## 加一个字段要改几处

咱们给 `Config` 加一个 `retries` 字段：

- `three/`：咱们给 `Config` 加字段，若沿用 `create` 里的赋值方式，还得改这个函数。现有的 `config()` 仍然能返回同一个工厂。
- `direct/`：咱们可以在声明 `retries` 的时候就写上默认值。

## 工厂换实现？

假如您想把创建过程换成测试替身，拿到 `ConfigFactory&` 就够了吗？咱们调用的 `create` 是静态成员函数。即便换了引用指向的对象，按这个类型调用的仍是原来的函数。您可以把创建操作作为参数传进来，让测试决定用哪个函数来创建需要的对象。

要是咱们只想试另一个超时值，直接构造 `Config` 再改字段就够了。您想换的是配置里的值，创建的过程可以不变。

## 堆分配

咱们回到工厂里的 `make_unique` 调用，拿到的是 `unique_ptr<Config>`。它独占创建好的对象，销毁对象也不需要共享所有权的引用计数。您要是把它移交给调用方，对象也就归调用方管了。

在 `direct/` 的例子里，咱们直接定义局部对象。`Config` 本身不再需要单独的动态分配，里面的 `std::string` 会不会另行分配还得看名字和实现。前面的表量的是编译时间，不能拿来比较两种创建方式的运行速度。

## -O0 也一样

咱们改用 `-O0` 后重编了两版，编译用时的长短关系和 `-O2` 时相同。

## 原来的写法什么时候还能用

如果您得按运行时读到的名字选择不同实现，咱们就得有个地方保存名字和创建办法的对应关系。眼前的 `Config` 只有两个字段，把默认的超时值写在成员旁边就够了。要是您还得从对象池取得对象，咱们也可以让工厂统一安排怎样获取和归还它。

要是以后得根据输入的内容计算默认值，咱们可以写个返回 `Config` 的普通函数。等到测试要换一种创建办法的时候，您再把这个函数作为参数传给使用它的代码。

## 参考

- [cppreference：std::make_unique](https://en.cppreference.com/w/cpp/memory/unique_ptr/make_unique.html)，核对创建对象后交给调用方的指针类型。
