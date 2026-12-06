---
title: "对上自己的结构体"
description: "把散在 main 里的取值收进 Settings：成员默认值、convert<Settings> 特化、六种输入的运行实录，以及坏类型与缺键两种异常消息各自能定位到什么"
chapter: 7
order: 3
tags:
  - host
  - cpp-modern
  - intermediate
  - 进阶
difficulty: intermediate
platform: host
cpp_standard: [20]
reading_time_minutes: 18
prerequisites:
  - "vol7 实践话题 02: 读进来：用 yaml-cpp 读配置"
related:
  - "读进来：用 yaml-cpp 读配置"
  - "写回去"
  - "配置文件管什么"
---

# 对上自己的结构体

## 取值散在 main 里，越写越长

上一篇[《读进来：用 yaml-cpp 读配置》](02-read-config-with-yaml-cpp.md)把 greet.yaml 读成了一棵节点树，main.cpp 里跟着多了几行取值。咱们把这段单独拎出来，从第 13 行看到第 24 行：

```cpp
  YAML::Node config = YAML::LoadFile("greet.yaml");
  const std::string greeting = config["greeting"].as<std::string>();
  const int repeat = config["repeat"].as<int>();

  for (int i = 0; i < repeat; ++i) {
    std::cout << greeting << "，" << name << "！\n";
  }

  for (YAML::const_iterator it = config["default_recipients"].begin();
       it != config["default_recipients"].end(); ++it) {
    std::cout << greeting << "，" << it->as<std::string>() << "！\n";
  }
```

咱们数一数键名。`greeting` 写一次，`repeat` 写一次，`default_recipients` 在 `begin()` 和 `end()` 两行各写一次。三个值，四个键名，`greeting` 和 `repeat` 还得各占一个变量名。程序要打印，每一行都绕不开这些名字。

键名散在程序各处，改起来也麻烦。咱们把 greet.yaml 里的 `default_recipients` 换个名字，main.cpp 里 `begin()` 和 `end()` 两行得同时改。两处都是字符串字面量，漏一行编译照样过。两处都不改，运行时名单静默跳过。两处只改一处，循环的起点和终点对不上，跑起来是崩溃或者死循环。

咱们再添几个值试试。`output.color` 要一个 bool，超时时间要一个 int，日志级别要一个字符串，每一项都按同一个模子写：`config["键"].as<类型>()`。main 的前半截全是取值，打印逻辑被挤到最后，读代码的人得越过一长串方括号，才看见程序在干什么。

`config["repeat"]` 拿到的是一个节点，`as<int>()` 才是从这个节点里取出 int。节点自己不知道要变成什么类型，类型由咱们在 `as` 的尖括号里指定，取错了就在这一步抛异常。

键名写在 YAML 文件里，取值语句里再写一遍，两处得对齐。配置项再加，main 里的取值一行行加，咱们每加一行，就多一个要对齐的名字。

默认值也没有。咱们希望 `repeat` 不写的时候按 1 次跑，这件事在现在的代码里没地方写。`config["repeat"].as<int>()` 只负责取，键不在就抛异常。缺失的键该退到哪个值，只有程序自己知道，可程序里没有一行表达这个意思。

校验同样没有。您把 `repeat` 填成 99，程序老老实实打 99 遍。`greeting` 填一对空引号，打出来的是一串没有内容的标点。1 到 10、不能为空，这类要求是 greet 程序自己的，放在 YAML 那一层没人管。

报错也不好读。异常从 `as` 里抛出来，main 里没有接，程序直接崩，消息前头还挂着一行 terminate。缺 `greeting` 时是一句 `invalid node`，缺 `repeat` 时是一句裸的 `bad conversion`，值写坏才带上行列号。哪个键、该填什么，还得咱们自己对着 greet.yaml 找。键名拼错一个字母，程序要运行到那一行才会断，编译期看不出来。

这一篇把散落的取值收进一个类型。咱们定义 `Settings`，给成员默认值，写一个 `convert` 特化，让 `LoadFile(...).as<Settings>()` 一步拿到装好的结构体。取值、默认值、校验、报错，四件事各归各位。

## 定义一个结构体，把值装起来

要装的东西摆出来。咱们在 main.cpp 里定义一个 `Settings`，成员跟 greet.yaml 里要用的三个键对上，`output` 这个键这一篇不接：

```cpp
struct Settings {
  std::string greeting;
  int repeat = 1;
  std::vector<std::string> recipients;
};
```

三个成员摆在这里，咱们一个一个看。`greeting` 和 `repeat` 跟键同名，`recipients` 对的是 `default_recipients`，键名长了点，成员名缩一下。对应关系写在 `decode` 里，这是 `convert` 特化的对照表，不是 YAML 的硬性要求。`decode` 管把节点读进结构体，下面 convert 特化的一节贴它的全文。`greeting` 是字符串，`repeat` 是整数，`recipients` 收一份名单。声明的地方就能给初始值，`repeat` 后面写了 `= 1`。`greeting` 和 `recipients` 不写，默认构造出来是空串和空 vector。

咱们用 struct，成员默认公开，main 里 `settings.greeting` 直接读。这里不需要把成员藏起来，struct 就够了。

咱们用 `std::vector<std::string>` 收名单，不用固定长度的数组。名单有几条，程序在编译的时候不知道，greet.yaml 里想写三个名字还是五个名字，都是写配置的人说了算，名单写几条，vector 就收几条。

咱们不给 `recipients` 设默认值，也不需要。名单不在文件里，`decode` 不去碰它，`Settings` 构造出来就是空的，打印循环一次也不走。

`repeat` 的 1 写了两处，一处是成员初始值，一处是 `decode` 里那个键不在就给 1 的写法。咱们把两处摆开看：`decode` 每次都会给 `repeat` 赋值，真正生效的是那个写法。成员初始值只在 `Settings` 单独构造时起作用，走 `as<Settings>()` 的路径轮不到它。两处写同一个数，读代码的人一眼能看出缺键走的是 1。

`decode` 里那个问键在不在、不在就给 1 的写法叫三元判式（`条件 ? 值一 : 值二`，一行写完），它也可以换个写法。yaml-cpp 的 `as` 收一个默认值，键不在的时候返回它，咱们在探针里试过 `c["missing"].as<int>(42)`，返回 42。这个重载在键在、类型坏掉的时候怎么走，咱们没测，这一篇不拿它当推荐写法。示例仍旧用三元判式，1 直接摆在赋值语句里，谁读都看得见。配套示例在 `code/examples/vol7/practice-config/03-config-to-struct/`，后面贴它的 main 片段。

两种写法，咱们摆在一起看：

| 写法                           | 键不在           | 键在、值类型坏掉              | 出处                               |
| ------------------------------ | ---------------- | ----------------------------- | ---------------------------------- |
| 成员初始值 + `decode` 三元判式 | 走三元判式给的 1 | 抛 `bad conversion`，带行列号 | 示例、下面六组实录的第二组与第五组 |
| `node["repeat"].as<int>(1)`    | 返回 1           | 咱们没测                      | 本机探针                           |

咱们得把结构体和规则分开看。结构体装的是读进来的值，`greeting` 不能为空、`repeat` 要在 1 到 10 之间，两条都是 greet 程序自己的要求，跟 YAML 文件的形状没有关系。示例把两条检查放在 `decode` 之后、打印之前：

```cpp
    Settings settings = YAML::LoadFile("greet.yaml").as<Settings>();
    if (settings.greeting.empty()) {
      std::cerr << "greeting 不能为空\n";
      return 1;
    }
    if (settings.repeat < 1 || settings.repeat > 10) {
      std::cerr << "repeat 要在 1 到 10 之间\n";
      return 1;
    }
```

示例的 main 里，咱们能看到读文件和两条检查都包在 `try` 里。`catch` 收 `YAML::Exception`，把 `e.what()` 原样打出来，前面加上读配置失败。两条来自 yaml-cpp 的消息，就是从 `e.what()` 出来的。

咱们看 1 到 10 这个范围，它是 greet 程序自己定的，跟 YAML 没有关系。换一个程序，范围可能变成 1 到 100，也可能干脆不设上限。

为什么不在 `decode` 里一起查？`decode` 回答的是这个节点能不能变成 `Settings`。形状不对，它返回 false，`as` 抛 `bad conversion`，消息里没有地方写 greet 自己的话。值合不合用是另一件事，检查放在主程序里，消息就由咱们自己写，能说清是哪一条不满足。同一个 `Settings` 换个程序用，规则可能不一样，`decode` 也替它们定不了。

::: tip 默认值不等于校验
缺键时 `decode` 补一个 1，这是替文件补值。值在、可是 99，`decode` 照样收下，越界要靠主程序拦。咱们把两件事分开看：默认值管没写的情况，校验管写了但不合要求的情况。
:::

## 写一个 convert 特化，让 as 认得 Settings

`Settings` 跟 `YAML::Node` 之间没有现成的转换。咱们要让 `as<Settings>()` 能用，就得告诉 yaml-cpp 怎么把一个节点读进 `Settings`。Tutorial wiki 给了一条路，原句是<RefLink :id="1" preview="yaml-cpp Tutorial wiki, Converting To/From Native Data Types" />：

> To use yaml-cpp with your own data types, you need to specialize the `YAML::convert<>` template class.

咱们把它翻过来：想把自己的类型交给 yaml-cpp，得特化 `YAML::convert<>` 这个模板类。wiki 拿 `Vec3` 举例，结构体加特化，原例逐字贴在下面：

```cpp
struct Vec3 { double x, y, z; /* etc - make sure you have overloaded operator== */ };
```

```cpp
namespace YAML {
template<>
struct convert<Vec3> {
  static Node encode(const Vec3& rhs) {
    Node node;
    node.push_back(rhs.x);
    node.push_back(rhs.y);
    node.push_back(rhs.z);
    return node;
  }

  static bool decode(const Node& node, Vec3& rhs) {
    if(!node.IsSequence() || node.size() != 3) {
      return false;
    }

    rhs.x = node[0].as<double>();
    rhs.y = node[1].as<double>();
    rhs.z = node[2].as<double>();
    return true;
  }
};
}
```

特化的形状不复杂，咱们说一遍。特化写在 `namespace YAML` 里，`template<>` 表示这是给某个具体类型的特化，`convert<Vec3>` 里的 `Vec3` 是它服务的类型。两个 static 成员：`encode` 把 `Vec3` 变成 `Node`，`decode` 把 `Node` 读进 `Vec3`。`decode` 的签名是 `static bool decode(const Node& node, Vec3& rhs)`，返回 bool，false 表示这个节点不是 `Vec3` 的样子。

两个函数都带 static，意思是它们挂在类型上，不挂在对象上。它们不读写 `convert` 对象自己的状态，咱们调用的时候不用构造一个 `convert` 对象。

咱们也可以绕开特化，自己写一个从节点读 `Settings` 的函数。调用方得记着用它，`as<Settings>()` 的写法就用不上。特化接的是 yaml-cpp 自己的转换接口，别处写 `as<Settings>()` 的人不用知道咱们写过什么。

`Vec3` 的形状咱们接着看，它在 YAML 里是一个序列，三个 double 按顺序摆着，所以 `decode` 查 `IsSequence()` 和 `size() == 3`。`Settings` 的形状是映射，检查换成 `IsMap()`，取值也换成按名字取。第 1 篇[《配置文件管什么》](01-what-belongs-in-config.md)从 YAML 规范第 1 章借来三样基础件，映射、序列、标量<RefLink :id="2" preview="YAML 1.2.2 规范, 第 1 章 Introduction to YAML" />，到程序里就是三个判别式，上一篇挨个认过，`convert` 里用的是 `IsMap()`。示例的 `convert<Settings>` 全文如下：

```cpp
namespace YAML {
template <>
struct convert<Settings> {
  static bool decode(const Node& node, Settings& rhs) {
    if (!node.IsMap()) {
      return false;
    }
    rhs.greeting = node["greeting"].as<std::string>();
    rhs.repeat = node["repeat"] ? node["repeat"].as<int>() : 1;
    if (const Node& list = node["default_recipients"]; list && list.IsSequence()) {
      for (std::size_t i = 0; i < list.size(); ++i) {
        rhs.recipients.push_back(list[i].as<std::string>());
      }
    }
    return true;
  }
};
}  // namespace YAML
```

`LoadFile("greet.yaml")` 返回的是整份文件的根节点，这一点咱们上一篇见过。`as<Settings>()` 拿这个根节点去调 `convert<Settings>::decode`。greet.yaml 的顶层是映射，`IsMap()` 才过得去。哪天文件顶层写成序列，`decode` 第一行就返回 false。

咱们用探针把一份序列喂给 `as<Settings>()`。节点过不了 `IsMap()`，`decode` 返回 false，`as` 抛异常，消息是 `yaml-cpp: error at line 1, column 1: bad conversion`。行列号指着节点自己，序列从第 1 行第 1 列开始。它不指出哪一行写错了，只说整份东西的形状不对。

`greeting` 这一行没有判空，咱们都看见了。`greeting` 是必填项，缺了就让异常往上抛，main 的 `catch` 接住。缺键的消息长什么样，等第六组跑完就看见了。

`repeat` 这一行，咱们转过去看，它问 `node["repeat"]` 在不在，在就按 int 取，不在给 1。wiki 有一句说查询键不会顺手添出键来<RefLink :id="1" preview="yaml-cpp Tutorial wiki, Basic Parsing and Node Editing" />，所以这个问法不会改动节点，也不会给 greet.yaml 添一个 `repeat`。问完再取，取到的就是文件里写的值。文件里没有，三元判式的后一半接住。

名单这一段用了 `if` 的初始化语句，咱们分几步读。`const Node& list = node["default_recipients"]` 把名单绑到引用上，`list && list.IsSequence()` 确认它存在、而且是序列，然后按下标从 0 走到 `size() - 1`，把每个条目按字符串收进 `recipients`。名单缺了，或者写成了标量，`recipients` 就保持空的，程序照常跑，只是不打名单那几行。

咱们最后看到 `return true`，它告诉 `as` 这次转换成功。

咱们再确认一遍，`convert` 只写了 `decode` 这一半。`Vec3` 的原例两个方向都写，`encode` 把对象变回节点。`Settings` 这一篇只写读进来，写回去是下一篇的事。缺了 `encode`，`as<Settings>()` 照样能用，因为它只用 `decode`。等到要把 `Settings` 存回文件，才轮得到 `encode`。

::: warning 特化的位置有要求
咱们把 `convert` 的特化写在 `namespace YAML` 里，`Settings` 的定义要排在特化前面。特化得看见完整的 `Settings` 才能写 `rhs.greeting` 这些成员，把两者顺序倒过来，编译器会报 `Settings` 没声明或者不完整。
:::

## 六种输入各走一遍

示例目录里的 greet.yaml 跟第 1 篇《配置文件管什么》和第 2 篇《读进来》用同一份文件，逐字未改，main.cpp 把取值换成了 `as<Settings>()`。咱们把 greet.yaml 改出五种状态，连原样一共跑六组，每次跑同一条命令，输出逐字贴在下面，每一组的改动写在命令后面的注释里：

```console
$ ./build/greet Alice          # 正常配置（repeat 2）
你好，Alice！
你好，Alice！
你好，小明！
你好，小红！
你好，小刚！

$ ./build/greet Alice          # 删掉 repeat，名单只留两个人，走默认值
你好，Alice！
你好，小明！
你好，小红！

$ ./build/greet Alice          # repeat 改成 99，范围校验
repeat 要在 1 到 10 之间

$ ./build/greet Alice          # greeting 改成空串，必填校验
greeting 不能为空

$ ./build/greet Alice          # repeat 改成“两次”（完整文件，repeat 在第 3 行），类型错误
读配置失败：yaml-cpp: error at line 3, column 9: bad conversion

$ ./build/greet Alice          # 删掉 greeting，缺必填键
读配置失败：invalid node; first invalid key: "greeting"
```

第一组，咱们原样跑。`repeat` 是 2，Alice 打两遍，名单里三个人各一遍，五行。跟上一篇的 main 打出来的输出一样，取值换成了结构体，输出没变。

第二组，咱们把 `repeat` 整行删掉，名单也减到两个人。程序没抛异常，Alice 只打一行，`repeat` 走的是 1，这一组的 1 来自 `decode` 里的三元判式。名单只剩两个人，所以后面跟两行。

咱们对比第一组和第二组，输出差在两处，`repeat` 和名单条数都变了。改配置的人看到行数变了，回头看 greet.yaml 里这两项就明白。

第三组和第四组，咱们改了值，把 `repeat` 写成 99，把 `greeting` 写成空串。两组都没走到 yaml-cpp 的异常，消息是 main 里两条检查给的。这就是把业务校验放在 `decode` 之后的样子：消息由程序自己写，说的是哪条要求不满足。

第五组，咱们把完整 greet.yaml 里 `repeat` 的值换成“两次”（第 1 行是注释，第 2 行是 greeting，repeat 在第 3 行）。类型对不上，`as<int>()` 抛异常，main 的 `catch` 打出一行读配置失败，后面跟着 `yaml-cpp: error at line 3, column 9: bad conversion`。第 3 行是 `repeat` 那一行，第 9 列是值开头的位置：`repeat` 六个字母，接着冒号、空格，值从第 9 列起。行列号给到这么细，咱们不用自己数第几行。

第六组，咱们把 `greeting` 整行删掉。`greeting` 在 `decode` 里没有默认值，`node["greeting"].as<std::string>()` 取不到，异常往上抛，消息是 `invalid node; first invalid key: "greeting"`。这一句不带行列号，带的是键名。程序里写的是 `node["greeting"]`，消息里原样出现 `greeting`，缺的是哪一项，一眼认得出来。

两条消息的差别，咱们摆在一起看。坏类型的消息把出错的位置指到文件里的行列，因为有一个具体的值可以指。缺键的消息给的是键名，键根本不在文件里，没有哪个值可以指。一个回答哪里写错了，一个回答少了什么。

咱们跑完六组，改配置时常见的几类错都碰到了。值写成什么样、键少了哪一个、值在不在范围内、必填项空着，各有各的去处。列一张小表，看每一组是被哪一层拦下的：

| 输入改动                    | 拦下的地方              | 打出来的话                 |
| --------------------------- | ----------------------- | -------------------------- |
| 原样                        | 没有拦                  | 五行问候                   |
| 删掉 `repeat`，名单减到两人 | `decode` 的三元判式补 1 | 一行问候加两行名单         |
| `repeat` 写成 99            | main 的范围检查         | `repeat 要在 1 到 10 之间` |
| `greeting` 写成空串         | main 的非空检查         | `greeting 不能为空`        |
| `repeat` 写成两次           | yaml-cpp 的类型转换     | `bad conversion`，带行列号 |
| 删掉 `greeting`             | `decode` 里的取值       | `invalid node`，带键名     |

## 收进一个类型之后

咱们回头数一遍，这一篇留下的东西。`Settings` 三个成员接住 greet.yaml 里要用的三个键，`output` 这个键这一篇没碰。`repeat` 的默认值写在成员初始值和 `decode` 里，走 `as<Settings>()` 时起作用的是三元判式。`convert<Settings>` 让 `as<Settings>()` 能用，`decode` 查 `IsMap()`，节点不是映射就返回 false，`as` 抛 `bad conversion`。业务校验留在 main，消息自己写。六组输入咱们各跑了一遍，正常、缺键、越界、空串、坏类型、缺必填项，各落在上面表格的一行。

您自己的项目要接一个结构体，路子差不多。成员按配置键起名字，长名字可以缩（示例的 `recipients` 对的是 `default_recipients`），对应关系写进 `decode`。`decode` 里查节点形状，把必填项取出来，没写的补默认值，名单收进 vector。业务规则留在主程序，别塞进 `decode`。

咱们接着往下走，下一篇《写回去》换个方向，把 `Settings` 变回 YAML 文件。`encode` 那一半到那时候补上，写回的文件要跟 greet.yaml 对得上，注释和键的顺序怎么处理，那是下一篇的题目。

这一篇没碰的东西，咱们也交代一句。`encode` 与写回文件留给下一篇。异常类的层级不讲，只看了示例里出现的两种消息。YAML 规范的细节第 1 篇讲过，这里不重复。

## 配套示例

咱们把三份文件放在 `code/examples/vol7/practice-config/03-config-to-struct/`：CMakeLists.txt、main.cpp、greet.yaml，最后一份 greet.yaml 跟第 1 篇《配置文件管什么》和第 2 篇《读进来》用同一份文件，逐字未改。CMakeLists.txt 照上一篇的接法，从 GitHub 拉 yaml-cpp 0.9.0<RefLink :id="3" preview="yaml-cpp README, 官方 FetchContent 接法" />，只留 greet 一个目标。构建还是两条命令：

```console
$ cmake -B build -G Ninja
$ cmake --build build
```

构建好，咱们在示例目录里运行，带一个名字：`./build/greet Alice`。六组输入不用改代码，改 greet.yaml 再跑同一条命令。顺序照上面六组输入的次序：第一组原样，第二组删掉 `repeat` 并把名单减到两个人，第三组 `repeat` 填 99，第四组 `greeting` 填空串，第五组把完整文件里的 `repeat` 填“两次”（它在第 3 行），第六组删掉 `greeting`。跑完一组把文件改回原样，再跑下一组。

您改完 greet.yaml 直接跑，不用重新 configure，也不用重新编译。

::: warning 相对路径按工作目录找
`"greet.yaml"` 里没有目录，程序按工作目录找它。咱们在示例目录里跑，文件就在旁边。您换个目录跑，得把 greet.yaml 带过去，或者把路径改成绝对路径。
:::

## 参考资料

正文引到的外部文献，咱们列在下面的卡里，编号跟正文的引用标记对应。示例源码、构建命令和六组运行实录不在卡里，它们来自仓库里的示例目录和本机实测，位置写在上一节。

<ReferenceCard title="参考文献">
  <ReferenceItem
    :id="1"
    author="Jesse Beder"
    title="yaml-cpp Tutorial (wiki)"
    publisher="GitHub Wiki"
    chapter="Basic Parsing and Node Editing、Converting To/From Native Data Types"
    url="https://raw.githubusercontent.com/wiki/jbeder/yaml-cpp/Tutorial.md"
  />
  <ReferenceItem
    :id="2"
    author="YAML Language Development Team"
    title="YAML Ain't Markup Language (YAML™) Specification, Revision 1.2.2"
    publisher="yaml.org"
    :year="2021"
    chapter="第 1 章 Introduction to YAML"
    url="https://yaml.org/spec/1.2.2/"
  />
  <ReferenceItem
    :id="3"
    author="Jesse Beder"
    title="yaml-cpp README"
    publisher="GitHub"
    chapter="官方 FetchContent 接法"
    url="https://raw.githubusercontent.com/jbeder/yaml-cpp/master/README.md"
  />
</ReferenceCard>
