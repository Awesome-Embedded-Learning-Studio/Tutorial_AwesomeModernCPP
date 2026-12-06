---
title: json 库架构速览
description: 跟着官方架构页把 nlohmann/json 的数据流走一遍：input adapter 与 SAX interface 两层解耦，以及 GitHub 仓库目录里各部分代码的分工
chapter: 0
order: 3
tags:
  - host
  - cpp-modern
  - intermediate
  - 进阶
  - 工程实践
difficulty: intermediate
platform: host
cpp_standard: [11]
reading_time_minutes: 8
prerequisites:
  - json 库使用案例
related:
  - 项目简介与约定
contributors:
  - github: TianShuai-NUIST
    name: S.Tian
    roles: [author]
---

# json 库架构速览

[官方文档](https://json.nlohmann.me/home/architecture/) 非常详尽，关于架构给出了非常简洁明了的解释，在这里，我们只快速地过一遍这个页面，详细的内容非常推荐读者自行仔细研读。为了理解这个项目，阅读这个页面是非常**必要**的。

在上一部分，我们给出了数据的流动图，核心只有一句话：**json 库引入了 json 对象来充当 json 文本和 C++ 类型的桥梁**。

但是这是以使用者的视角来阅读的。换成开发者，视角自然不能这么简单，所以我们给出另一个视角，更加详细、底层，而且真实。

```mermaid
flowchart LR
    input[/"input<br>(string, stream,<br>iterator range, file)"/]
    ia["input adapter"]
    lexer["lexer"]
    parser["parser"]
    breader["binary_reader"]
    sax["SAX interface"]
    value[("basic_json<br>value tree")]
    serializer["serializer"]
    bwriter["binary_writer"]
    oa["output adapter"]
    output[/"output<br>(string, stream,<br>vector)"/]

    input --> ia
    ia --> lexer --> parser --> sax
    ia --> breader --> sax
    sax --> value
    value --> serializer --> oa
    value --> bwriter --> oa
    oa --> output
```

上图是官方的数据流动图，这个图片暴露了非常多的信息，我们来简要的解释一下。

## 数据来源

首先我们丰富了数据的来源。最开始的图像中，只是表示了数据会来自于 C++ 的内部世界，这里进一步的解释了，数据可能会来自于 `string` 这种 STL 提供的类型、`stream` 这种流、`iterator range` 这种迭代器的范围，甚至是 `file` 这种文件。

这才是正常的，它真正把数据可能来自的地方详细地解释了。以上的四个方向，最后都需要我们转化到 `json` 类型中。

`string` 和容器这两类来源，最后都落在了 `iterator adapter` 上。

这里我们使用了 `input adapter` 来进行收束，不管数据来自哪里，经过它的处理，都归成一类。

而它的输出又对应了两个部分，一个是对应文本的解析部分，一个是对应二进制的解析部分。

使用 `input adapter` 的另一个好处是我们只需要指定一个规范即可，不需要维护多个数据流，也就是不再有 `4*2=8` 个数据流动，只需要维护 `4+2=6` 个数据流动。

## 解析 json

这个部分我们暂时不展开解释，现在只需要知道，有一种魔法，或者说是函数，让拿到的 json 被自动变成了 **json 对象**。

## 流入 json 对象

在流入 json 对象这里，又引入了一个新的中间层 `SAX interface`。注意到我在上一节末尾讲的了吗？自动变成了一个 `json` 对象。这是不是说，我们的每一种解析方式，都需要直接操作 `basic_json` 的内部细节？比如给二进制的解析部分，单独配一个存储方式？

答案是，不需要，这就是我们使用了 `SAX interface` 的原因。只需要都转化成 `SAX interface` 认识的部分就可以了，与 `basic_json` 进行交互，交给了 `SAX interface`。

这个也是值得讲的一个点，它实现了**解耦**，如同 `input adapter` 一样，它也是避免了解析出来的结果直接操作 `basic_json` 类型。

这就是一个架构设计上的**基于接口约定的解耦**（**Interface-based Decoupling**），我们让**组件依赖于契约，而不是依赖于其他组件的具体实现**。

### 提问

如果现在我们需要增加一个新的解析方式，例如 `XML` 格式，应该修改的哪些部分？

答案是，我们只需要添加一个**解析 XML 的组件**就可以了。

我们不需要修改 `input adapter`，也不需要修改 `SAX interface`。

究其原因，`input adapter` 是用来处理不同的数据来源，哪怕我们的数据格式是 `XML`，它的数据来源也不会改变。

那么对于 `SAX interface` 呢？如果我们的 `XML` 能生成对应的 SAX 事件，那么 SAX Consumer 就完全不需要任何修改。

这就是我们使用了两个解耦的接口的优点，只需要修改其中的一个组件，不需要连锁的修改其他的组件。

这就是所谓的**开闭原则**（Open-Closed Principle, OCP）。对扩展开放，对修改关闭。

## 存储数据

这个库存储的核心是单个类模板 `nlohmann::basic_json`，我们在这里不会详细解释，只需要理解，有一个特殊的数据结构，把 json 存储起来就可以了。

## 流出 json 对象

对于流出 json 对象，我们只需要进行**序列化**即可，这里保留了两个序列化的方式，一个是序列化到 json 文本，一个是序列化到 json 二进制格式，比如 BJData。

**关于二进制格式**

json 不仅仅指的是 json 文本，也更多地指的是 json 保存的规范，这意味着 json 不仅可以按照文本的方式保存，更可以按照二进制的方式保存，不过性能和体积未必比 json 文本更好，这取决于编码格式。

## 数据去向

这个部分与数据来源对应，我们使用一个 `output adapter` 来进行收束，把需要输出的类型给到各个目的地，比如流、字符串等等。

## 总结

整体架构到这里可以说是非常清楚，核心是 `basic_json` 类型，我们用了对称的结构，处理了数据的流入和流出。

以上的内容，只是解释了架构页面的一句话：

> 这个库围绕一个类模板 [`nlohmann::basic_json`](https://json.nlohmann.me/api/basic_json/) 展开。一个 `basic_json` 值是 json 值树里的一个节点。除此之外的组件，要么从输入里造出这样一棵树（解析），要么把这棵树写到输出里（序列化），要么提供访问它的方式（迭代器、JSON Pointer、类型转换）。

更加详细的内容，可以看后文的专门的解释，或者是去阅读相关的页面。

## GitHub 目录解释

在阅读项目的时候，我们需要理解 GitHub 仓库的目录结构。实际上在架构页面作者已经进行了一部分的解释，这里做一个整体的解释，也是为后文阅读代码做一个铺垫。

尽管这个库是一个单头文件库，但是在实际开发中，它并不是以一个单头文件进行开发的。实际上，它是以程序的方式拼接的，最终生成了一个单头文件库。

**include/nlohmann**

我们需要阅读代码的地方，这个部分是模块化的代码，将会主要阅读这个目录下的代码。

`detail` 目录是内部的实现。我们接下来会花费大量的时间在这个目录下，这个目录下的各个目录是具体的功能的实现。

**single_include**

这个目录中保存了可以使用的单头文件，我们开发的时候就是在这个部分获取代码进行使用的。

**tests**

包含了这个仓库的单元测试、性能测试等等。

以下的内容是工程基础设施，我们可能会在一个单独的章节进行解释。

- **tools**：辅助工具，`single_include` 里的单头文件由 `amalgamate` 拼出来
- **src**：C++20 模块接口（`src/modules/json.cppm`），只在 `develop` 分支上有，v3.12.0 的发布包里没有这个目录
- **FILES.md**：官方用它解释仓库里那些不属于库本身的辅助文件
- **docs**：文档，不用多解释
- **cmake**：CMake 配置相关
- 此外还有 `meson.build`、`BUILD.bazel`、`Package.swift`，是给不同构建系统准备的入口

第零部分到这里就结束了，接下来，按照架构图，我们开始看 `input adapter` 部分的代码了。

## 参考资源

- [nlohmann/json 架构页](https://json.nlohmann.me/home/architecture)
