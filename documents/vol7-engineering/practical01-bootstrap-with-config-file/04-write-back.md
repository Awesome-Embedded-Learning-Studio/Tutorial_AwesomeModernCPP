---
title: "写回去"
description: "给 convert<Settings> 补上 encode，把结构体变回节点写进文件：fout 与 Emitter 两条路径、注释与没建模的键去哪了，以及什么时候该由程序写配置"
chapter: 7
order: 4
tags:
  - host
  - cpp-modern
  - intermediate
  - 进阶
difficulty: intermediate
platform: host
cpp_standard: [20]
reading_time_minutes: 15
prerequisites:
  - "vol7 实践话题 03: 对上自己的结构体"
related:
  - "对上自己的结构体"
  - "读进来：用 yaml-cpp 读配置"
  - "配置文件管什么"
---

# 写回去

## 读进来只是半个环

前面两篇咱们一直朝同一个方向走，把 greet.yaml 读进程序。第 2 篇[《读进来：用 yaml-cpp 读配置》](02-read-config-with-yaml-cpp.md)把文件读成节点树，用 `as<T>` 取值，第 3 篇[《对上自己的结构体》](03-struct-mapping.md)把散在 main 里的取值收进 `Settings`，给 `convert<Settings>` 写了 `decode`。

链条上每一步都只朝里走。文件里的字节变成节点，节点变成结构体的成员，咱们在 main 里拿到 `Settings`，改起来就一行，`settings.greeting = argv[1]`。

改完的 `Settings` 停在内存里。程序一退出，改动跟着没了，咱们得把结构体变回节点，再把节点写成文件，把改完的配置存回去。

第 3 篇讲 convert 特化的一节末尾咱们提过一句，`convert` 只写了 `decode` 这一半。缺了 `encode`，`as<Settings>()` 照样能用，因为它只用 `decode`。等到要把 `Settings` 存回文件，才轮到 `encode`。

这一篇把 `encode` 补上，咱们跑一个能写文件的例子，再把写回会丢掉的东西摆出来。存回去这件事有代价，代价落在文件里，看得见。

示例照旧放在 `code/examples/vol7/practice-config/04-write-back/`，三份文件，CMakeLists.txt、main.cpp、greet.yaml。咱们用到的 greet.yaml 跟前三篇逐字一致，下面贴的实录就出自它。

## 给 convert 补上 encode

`Settings` 没变，跟上一篇一模一样。变的只有 `convert<Settings>`，多了一个 `encode`，`decode` 原样留着。main.cpp 第 8 行到第 39 行是结构体和特化，咱们贴全文：

```cpp
struct Settings {
  std::string greeting;
  int repeat = 1;
  std::vector<std::string> recipients;
};

namespace YAML {
template <>
struct convert<Settings> {
  static Node encode(const Settings& settings) {
    Node node;
    node["greeting"] = settings.greeting;
    node["repeat"] = settings.repeat;
    node["default_recipients"] = settings.recipients;
    return node;
  }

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

`encode` 三行赋值，把三个成员写成三个键。咱们看第一行，`node["greeting"] = settings.greeting` 给空节点添一个 `greeting` 键，值从成员复制过来。`repeat` 那一行同理，一个 int 赋进去，节点里就是一个整数标量。

`default_recipients` 那一行的右边是 `std::vector<std::string>`，赋过去之后节点里是一个序列。运行实录里这一项三条名字各占一行，咱们下面就看得到。

咱们看三个键的次序，跟三行赋值的次序一样。`output` 没有对应的成员，`encode` 里也就没有一行去写它。

两个函数的签名不对称。`encode` 收一个 `const Settings&`，返回 `Node`。`decode` 收节点和结构体，返回 bool，把成败交给返回值。咱们拿 `Settings` 数一遍，三个成员都有对应的节点写法，`encode` 也就没有失败的分支，返回值直接是一个节点。

Tutorial 的 `Vec3` 例子里，`encode` 用 `node.push_back` 把三个 double 塞成序列<RefLink :id="2" preview="yaml-cpp Tutorial wiki, Converting To/From Native Data Types" />，因为 `Vec3` 在 YAML 里的形状是序列。咱们的 `Settings` 形状是映射，`encode` 就按名字添键。形状由类型自己定，咱们照着形状改写法。

把 `Settings` 变成节点，调用点还剩一步。有人会写 `YAML::Node node = settings;`，咱们试过，这一行编译不过，编译器报的是 `conversion from 'Settings' to non-scalar type 'YAML::Node' requested`，原文照贴。

报错出在初始化上。带 `=` 的那一行要编译器在 `Settings` 和 `Node` 之间找一个转换，它找不到，就报了这句。示例把两行分开，编译就过了，写出来的文件里三个键都在，咱们能看出 `encode` 被调到过。

示例分两行写，咱们贴出来：

```cpp
  YAML::Node node;
  node = settings;
```

第一行建一个空节点，第二行是赋值。同样的 `Settings` 在赋值这里走得通，`convert<Settings>::encode` 从这一步接上，拿回来的节点再赋给 `node`。咱们把两行分开写，为的就是绕开初始化那道转换。

两行的次序不能倒，第二行写的时候 `node` 得已经存在。这就是那行编译错误换来的写法，`Node` 跟自定义类型之间，咱们用赋值，别用带 `=` 的初始化。

特化的位置照旧有要求。`convert<Settings>` 要排在 `Settings` 的定义后面，`encode` 里读三个成员，特化得看见完整的 `Settings`。咱们把顺序倒过来，编译器会报 `Settings` 不完整。

## 写回文件

节点有了，写文件是下一行。main 从第 41 行开始，全文 23 行，咱们贴出来：

```cpp
int main(int argc, char* argv[]) {
  if (argc != 2) {
    std::cerr << "用法：greet <新问候语>\n";
    return 1;
  }

  Settings settings = YAML::LoadFile("greet.yaml").as<Settings>();
  settings.greeting = argv[1];

  YAML::Node node;
  node = settings;
  {
    std::ofstream fout("greet.out.yaml");
    fout << node; // 这里可以这样用，原因是，咱们的yaml-cpp已经重载好了文件IO流。
  }
  std::cout << "写回 greet.out.yaml，问候语是 " << settings.greeting << "\n";

  YAML::Emitter out;
  out << node;
  std::cout << "Emitter 再发一遍：\n" << out.c_str() << "\n";

  return 0;
}
```

main 里的事排成一串。`LoadFile(...).as<Settings>()` 把文件读成结构体，`settings.greeting = argv[1]` 换掉问候语，`node = settings` 走 `encode`，最后把节点写进 greet.out.yaml。咱们顺着代码看一遍。

写文件有两条路，示例两条都走了。第一条是 `fout << node`，`std::ofstream` 打开 greet.out.yaml，yaml-cpp 给节点重载了 `operator<<`，整棵树一次写进这个流。咱们看那对大括号，它把 `fout` 的作用域收到一块里，出了括号文件就关掉，内容跟着写进去。

第二条是 Emitter，咱们试的是这个对象。`YAML::Emitter out;` 建一个输出流，`out << node` 把同一棵树发出去，`out.c_str()` 取到字符串。官方 How-To-Emit-YAML 讲的就是它<RefLink :id="1" preview="yaml-cpp How-To-Emit-YAML wiki, Emitter 作为输出流" />，写法跟直接写文件一样。

两条路怎么挑，看结果要落在哪里。写文件的时候第一条省得自己写一个 Emitter。要拿字符串，或者要调缩进一类的格式，就走 Emitter。示例把两条都跑了一遍，两份输出逐字相同，咱们下面就看实录。

咱们在示例目录里跑，参数换一个新的问候语：

```console
$ ./build/greet 早上好
写回 greet.out.yaml，问候语是 早上好
Emitter 再发一遍：
greeting: 早上好
repeat: 2
default_recipients:
  - 小明
  - 小红
  - 小刚

$ cat greet.out.yaml
greeting: 早上好
repeat: 2
default_recipients:
  - 小明
  - 小红
  - 小刚
$ head -1 greet.out.yaml   # 写回的文件第 1 行
greeting: 早上好

$ head -1 greet.yaml        # 原文件第 1 行，没有被改
# greet 的配置：问候语、重复次数、默认问候名单、输出开关
```

实录一共三段。第一段是程序自己的输出，`写回 greet.out.yaml` 那一行之后，Emitter 把整棵树又发了一遍。第二段是 `cat greet.out.yaml`，文件里六行。第三段用 `head -1` 各看一眼写回的文件和原文件。咱们从这六行对起。

把六行跟原文件对一下，差得清楚。原文件 11 行，写回 6 行，少掉的五行里，一行是注释，两行是空行，两行是 `output` 和它的 `color`。咱们数这五行，写回丢掉的几样东西也就摆出来了。

注释是在读文件的时候就不在的。`LoadFile` 把字节解析成节点树，井号行是给人看的，不进树。树里没有注释，写回自然写不出来。写回文件第 1 行直接是 `greeting: 早上好`，原来那行 `# greet 的配置：…` 只剩在 greet.yaml 里，咱们用 `head -1` 对过。

`output` 这个键整个没了。`Settings` 三个成员对三个键，`encode` 也只写三个，节点里根本没有 `output` 这一枝。结构体里没有成员对应的键，咱们叫它没建模的键。这一点比注释要紧。注释是排版，丢了看得见，咱们扫一眼写回的文件就知道。`output` 是配置项，丢了程序照跑，用到它的那一半却读不到了。

这个例子里没有代码读 `output`，丢了也看不出来。换一个程序，`output.color` 是它要的开关，经结构体写回之后再读，这一项就没了，咱们读回来也找不到它去哪了。

空行也没了，原因还是同一件事。写回的文件按节点的结构排，空行不属于节点，六行连在一起，咱们在 `cat` 的输出里看不到原来那些空当。

原文件一个字节没动。程序写的是 greet.out.yaml，新的文件名，`head -1 greet.yaml` 打出来的还是那行注释。咱们要覆盖原文件，得把输出文件名改成 greet.yaml，改之前把备份留好。

两条路径的差别，咱们摆在一起看：

| 写回的路               | 没建模的键 | 注释 | 类型           |
| ---------------------- | ---------- | ---- | -------------- |
| 直接改节点再写         | 还在       | 丢   | 赋值那一刻定   |
| 走 `convert<Settings>` | 丢         | 丢   | 成员的声明类型 |

表格的第一行是另一条路，代码不经过结构体。咱们在示例旁边另写了几行试它，读进节点，改一个键，直接 `fout << config`：

```cpp
YAML::Node config = YAML::LoadFile("greet.yaml");
config["greeting"] = "早上好";
std::ofstream fout("greet.out.yaml");
fout << config;
```

写出来的文件是这样，`output` 还在，咱们对照上面那六行看：

```yaml
greeting: 早上好
repeat: 2
default_recipients:
  - 小明
  - 小红
  - 小刚
output:
  color: true
```

八行里没有一行是井号，注释照样丢。这一点两条路一样，节点树里就没有注释，咱们翻遍写回的文件也找不着井号。差别在没建模的键：改节点的走法不动树的形状，`output` 原地留着。走结构体的走法按 `Settings` 重建一棵树，没建模的键连地方都没有。

两条路各保一样东西。改节点保结构，走结构体保类型。类型两格的道理在这里：改节点时，`config["greeting"] = "早上好"` 赋的是字符串，值就当字符串存，赋值那一刻类型跟着定。走结构体时，`greeting` 声明成 `std::string`，编译时就按它检查。注释在两条路上都保不住，咱们都试过。

咱们还能让程序自己写一条注释。用 Emitter 带一句 `YAML::Comment("...")`，写在要注的那个键旁边，输出里就多一个井号。那是程序新写的注释，原文件里的注释回不来，节点树里没带着它。

::: warning 覆盖原文件之前把备份留好
程序写回的是整份文件，`fout` 一打开，原来的内容就没了。咱们真要把 greet.yaml 一起覆盖，把原文件复制一份留底，或者让程序写临时文件再改名。后一种做法这一篇没实测，只算一条建议。
:::

## 什么时候该由程序写配置

到这一步，技术上能写回了。接下来是判断，咱们得把界线分清，什么配置该让程序动手写，什么配置不该。

程序自己的状态适合程序写。谁改的、上次运行停在哪、窗口开多大、上次用的目录，这类东西用户不手写，读的人也只有程序自己。咱们让程序整份重写一份这样的文件，没有谁的内容被抹掉，写坏了重跑一遍，文件又是新的。

用户手写的配置是另一回事。像 greet.yaml 这样的文件，注释是写给人看的，空行把几组键隔开，`output` 这一类键可能还没进结构体。程序一整份重写，注释没了，排版平了，没建模的键整个消失。上面那段实录就是一次完整的示范，咱们看过一遍。

所以判断落在文件归谁管上。程序管的文件，整份重写没问题。用户管的文件，程序只读，或者只改它认识的那几个键，别整份覆盖。咱们动手写回之前，得把这个归属分清。

用户管的文件怎么处理，咱们手里有几条路：

1. 只写程序自己管的文件，用户的配置只读。两边分开，各管各的。
2. 把没建模的键也建进结构体，`encode` 里多写几行，重建出来的树就完整了。代价是结构体跟着配置文件的形状走，文件加一个键，代码跟着改。
3. 用改节点的走法，读进来改一个键再写回，没建模的键原地不动。代价是类型由运行时看着，写错一个值，编译器不管。

三条路的代价不一样。后两条路都要重写用户的文件，注释都保不住。写回这件事没有不付代价的版本，咱们挑路之前问一句自己要保什么。

代价由谁承担，咱们也要看。程序管的文件写坏了，重新跑一遍就回来了。用户手写的文件被抹掉，丢的是他写下去的那几行注释和没建模的键，程序跑得再对也补不回来。咱们动手之前把这一层算进去。

## 读、改、写回走完一圈

咱们回头数一遍这一篇留下的东西。`convert<Settings>` 补上了 `encode`，三个成员写成三个键。`YAML::Node node; node = settings;` 两行走 `encode`，写成一行编译不过。文件用 `fout << node` 写，也可以用 Emitter 发一遍，两份输出一样。

丢掉的东西也数清楚了。注释读进来就没有，写回自然没有。没建模的键在 `encode` 里没有位置，写回就整个不见。原文件没有被碰，咱们要覆盖得自己动手，备份也要自己留。

咱们从 `LoadFile` 走到 `as<Settings>`，从 `decode` 走到改成员，从 `encode` 走到文件，读、改、写回这一圈到这儿走完。一个程序能读自己的配置、能改、能存回去，读写两头就接上了。配置文件这个话题的篇目到这一篇为止，卷七后面还有日志话题，跟配置不是一回事。

## 配套示例

示例在 `code/examples/vol7/practice-config/04-write-back/`，CMakeLists.txt、main.cpp、greet.yaml 三份。CMakeLists.txt 15 行，只留一个 greet 目标，yaml-cpp 0.9.0 还是从 GitHub 拉<RefLink :id="3" preview="yaml-cpp README, 官方 FetchContent 接法" />。构建两条命令，咱们在示例目录里敲：

```console
$ cmake -B build -G Ninja
$ cmake --build build
```

跑法跟上一篇不同，参数换了意思。上一篇传的是收信人的名字，这一篇传的是新的问候语，咱们看：

```console
$ ./build/greet 早上好
```

程序读 greet.yaml，把问候语换成 早上好，写进 greet.out.yaml，再用 Emitter 打一遍。核对写回的文件，`cat greet.out.yaml` 一眼看完六行，`head -1 greet.yaml` 看一眼原文件，第 1 行还是注释，咱们跑一遍就核对完。

咱们换一个参数再跑，greet.out.yaml 第 1 行跟着换，`repeat` 和名单还是 greet.yaml 里的值。

## 参考资料

正文引到的外部文献，咱们列在下面的卡里，编号跟正文的引用标记对应。示例源码、构建命令和运行实录不在卡里，它们来自仓库里的示例目录和本机实测，位置写在上一节。

<ReferenceCard title="参考文献">
  <ReferenceItem
    :id="1"
    author="Jesse Beder"
    title="How-To-Emit-YAML (wiki)"
    publisher="GitHub Wiki"
    chapter="Emitter 作为输出流、c_str 取字符串"
    url="https://raw.githubusercontent.com/wiki/jbeder/yaml-cpp/How-To-Emit-YAML.md"
  />
  <ReferenceItem
    :id="2"
    author="Jesse Beder"
    title="yaml-cpp Tutorial (wiki)"
    publisher="GitHub Wiki"
    chapter="Converting To/From Native Data Types"
    url="https://raw.githubusercontent.com/wiki/jbeder/yaml-cpp/Tutorial.md"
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
