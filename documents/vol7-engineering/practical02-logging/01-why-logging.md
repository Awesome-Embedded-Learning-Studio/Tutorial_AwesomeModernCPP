---
title: "日志解决什么问题"
description: "std::cerr 已经能报错了，为什么还需要日志？咱们跟着 greet 用 cerr 试四回：存不下来、格式手拼、开关靠重编、过程和错误混在一起。每一处不方便，都对应日志库替您做的一件事"
chapter: 7
order: 1
tags:
  - host
  - cpp-modern
  - intermediate
difficulty: intermediate
platform: host
cpp_standard: [20]
reading_time_minutes: 18
prerequisites:
  - "对上自己的结构体"
related:
  - "对上自己的结构体"
  - "spdlog 入门"
---

# 日志解决什么问题

## cerr 已经能报错了，还缺什么？

大伙一个很经典的疑问就是：欸CharlieChen114514，咱们不是有IOStream嘛？为什么要有日志呢？

好，咱们回来，我们把上一个项目写的 `greet` 放进了定时任务，每天凌晨给小明打个招呼。早上翻任务记录，昨天还有两行问候，今天只剩一句：

```text
greet 以状态码 1 退出
```

何意味我靠，这是后台任务，std::cout或者是std::cerr如果没有重定向，那你这辈子都不知道啥情况了。

那为什么还要专门讲日志？

## 第一回：屏幕上的字，第二天就没了

咱们把 `greet` 跑起来看看。打开[配套工程](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/tree/main/code/examples/vol7/practice-logging/01-why-logging)里的 `main.cpp`，构建方式沿用配置文件示例，用 CMake 的 `FetchContent` 引入 yaml-cpp<RefLink :id="2" preview="yaml-cpp 的 CMake 用法" />。您在示例目录里执行：

```terminal
$ cmake -S . -B build
$ cmake --build build
```

示例目录里的 `greet.yaml` 故意只留一行 `repeat: 2`，没写 `greeting`。咱们直接跑：

```terminal
$ ./build/greet 小明
[error] greet.yaml: 缺少必填项 greeting
$ echo $?
1
```

屏幕上有一行报错，退出码是 1。放在终端里手动跑，这已经够用了。`cerr` 默认开着 `unitbuf`，每次写完都请求刷新缓冲<RefLink :id="1" preview="std::cerr 默认 unitbuf" />，所以报错不会卡在缓冲区里等程序结束才出来。这点它做得很好，下面咱们不说它的坏话，只说它管不到的地方。

可是定时任务不是您坐在屏幕前跑的。任务凌晨三点启动，报错打到了一个没人看的终端上，任务一结束，那几行字跟着没了。第二天早上您能查到的，只有任务记录里的一句 `greet 以状态码 1 退出`。

您大概已经想到办法了：让脚本把标准错误存下来。Bash 里一个 `2>` 就行：

```terminal
$ ./build/greet 小明 2> err.txt
$ echo $?
1
$ cat err.txt
[error] greet.yaml: 缺少必填项 greeting
```

好，字留下来了。这一回 `cerr` 配合重定向，算是过去了。

不过请您留意一下自己刚做的事：您在 `greet` 外面，用 shell 帮它开了个文件，把输出接了过去。程序本身对这件事一无所知，它只知道往标准错误写。文件叫什么、放哪儿、多大该清，全是脚本的事。`greet` 只有一个调用方的时候这样没问题。要是另一个同事用别的方式启动它，忘了加 `2>`，字又没了。

## 第二回：每一行都得自己拼

字存下来了，咱们多看几眼。

现在的报错是 `[error] greet.yaml: 缺少必填项 greeting`。这个方括号、文件名、冒号，您在 `main.cpp` 里能找到对应的一行：

```cpp
std::cerr << "[error] greet.yaml: 缺少必填项 greeting\n";
```

这是咱们故意写成这样的。上一篇文章里的 `greet`，报错只有 `greeting 不能为空` 这几个字。您拿到这行字，得回头翻源码才知道该打开哪个文件。所以咱们加了文件名，又加了 `[error]` 标明这是错误。

可这个格式是手拼的。请您数一数 `main.cpp` 里一共有几处 `std::cerr`：用法一处，正在读取一处，缺必填项一处，`greeting` 的值一处，`repeat` 范围一处，问候次数一处，`catch` 里一处。七处，每一处都要自己写一遍 `"[error] "` 或者 `"[info] "`，自己记得加换行，自己记得文件名写对。哪天您想把时间戳加到每行前面，七处都得改。哪天新来一个同事，在第八处写了 `[Error]`，大小写就跟前面七个不一样了。

再看内容。`catch` 里那一处，咱们写的是：

```cpp
std::cerr << "[error] greet.yaml: " << e.what() << "\n";
```

`e.what()` 是 yaml-cpp 给的异常文本，里面有行列号，挺好。可另外几处报错，行列号是没有的。`repeat 要在 1 到 10 之间` 这一句，您得自己翻文件找 `repeat` 在第几行。同一个程序里，有的报错带位置，有的不带，全看写那一行的人当时有没有想起来。

这就是第二处别扭：每一行消息长什么样，靠的是每处代码各写一遍。

## 第三回：想临时多看几眼，只能重编

现在 `greet` 的报错已经能存文件、格式也统一了。您把任务重新挂上，过了几天，小明说问候语不对，打出来的是旧配置里的那句。您想看看 `greet` 到底读到了什么。

它读到了什么，程序没说。您只能加一行：

```cpp
std::cerr << "[info] greeting = " << greeting << "\n";
```

然后重新构建，重新跑。看到了输出，再把这行注释掉，再重新构建。这就是咱们这次配套工程里 `--verbose` 开关的来历：

```cpp
bool verbose = false;
// ...
if (std::strcmp(argv[i], "--verbose") == 0) {
    verbose = true;
}
// ...
if (verbose) {
    std::cerr << "[info] 正在读取 greet.yaml\n";
}
```

咱们把三处过程信息都套上了 `if (verbose)`。您加 `--verbose` 跑一次：

```terminal
$ cp good.yaml greet.yaml
$ ./build/greet 小明 --verbose
[info] 正在读取 greet.yaml
[info] greeting = 你好
你好，小明！
你好，小明！
[info] 一共问候了 2 次
```

能看到读到了什么，问题很快查清了。

可是您回想一下这个开关是怎么来的。它是您在代码里手写的：一个 `bool`，一个 `strcmp`，三处 `if`。要是不写这些，每加一行过程信息，您就得手动注释、重编。而且这个开关只有两档，开和关。您要是想看“正在读取”但不想看“一共问候了几次”，两处都套着同一个 `bool`，没法单独关。

再往后想一步。您的程序长到二十个函数，每个函数进出都想记一笔。每个 `if (verbose)` 都是您自己敲的，每个开关只管一个程序。这还是一个小工程，已经有点照看不过来了。

## 第四回：过程和错误，存进同一个文件

`--verbose` 开着是方便，可定时任务不能天天开。您把它关了，任务跑一周，`err.txt` 里攒了七天的报错。您打开一看：

```text
[error] greet.yaml: 缺少必填项 greeting
[error] greet.yaml: repeat 要在 1 到 10 之间
[error] greet.yaml: yaml-cpp: error at line 2, column 9: bad conversion
...
```

全是 `[error]`。您想找周二那次到底是因为什么，只能一行行读。

要是开着 `--verbose` 呢？咱们把两股流都接进同一个文件试试：

```terminal
$ printf 'repeat: 2\n' > greet.yaml
$ ./build/greet 小明 --verbose > run.log 2>&1
$ echo $?
1
$ cat run.log
[info] 正在读取 greet.yaml
[error] greet.yaml: 缺少必填项 greeting
```

坏配置这一次还好，只有一行 `[info]`。咱们把配置修好再跑，然后连跑两百次：

```terminal
$ cp good.yaml greet.yaml
$ ./build/greet 小明 --verbose > run.log 2>&1
$ for i in $(seq 200); do ./build/greet 小明 --verbose >> run.log 2>&1; done
$ wc -l run.log
1005 run.log
$ grep -c '\[error\]' run.log
0
$ grep -c '\[info\]' run.log
603
```

一千零五行，六百多行是过程信息，错误一行都没有。您要是想从里面找一次报错，`grep` 能帮您把 `[error]` 挑出来，因为咱们前缀写得好。可 `grep` 挑出来之后呢？您拿到一行孤零零的 `[error] greet.yaml: 缺少必填项 greeting`，它前后的 `[info]` 在哪，是哪一次运行的，还是得翻回去找。

咱们试过用两个文件分开存。`2> err.txt 1> out.txt`，标准错误一个文件，标准输出一个文件。问候语是分开了，可 `[info]` 和 `[error]` 都走标准错误，还是在同一个文件里。`cerr` 只有一条流，它分不出“这是过程”和“这是错误”。

这就是第四处别扭。您能用 `grep` 事后挑，能靠 `--verbose` 事前全开全关，可没办法说“过程信息我要，但别跟错误混在一起，最好各去各的文件”。

## 四处别扭，各对应日志库的一件事

看到我们如果没有日志库的窘迫了吧！是的，我们拿到标准库的东西，的确最后能报错，能配合 shell 存文件，能靠手拼统一格式，能靠手写开关控制显示。走到第四回，每一步都要您自己写代码、自己维护约定。但是方便嘛？**不方便，我们把记录程序行为的事情叫做打日志**。需要的就是日志库这种东西。

存文件这件事，日志库有 sink，控制台、文件、按大小滚动的文件，都是现成的，程序自己管，不用调用方记得加 `2>`。

拼格式这件事，日志库有 pattern。您写一次 `[%l] %v`，级别 `%l` 和正文 `%v` 由库填，所有消息自动长一个样，想加时间戳改一处就行。

开关这件事，日志库有级别。每条消息在代码里就带着自己的级别，`info` 还是 `debug` 是写代码时定的，显示到哪一级是运行时定的。您不用给每个程序手写 `bool verbose`，更不用为了一行过程信息重编。

分流这件事，还是 sink 和级别。控制台一个 sink 只收 `warn` 以上，文件一个 sink 从 `debug` 起全收，同一个记录器往两边送。过程和错误自然分了家，还不用改程序。

咱们用一个小面板模拟最后这件事。从低到高，`trace`、`debug`、`info`、`warn`、`error`、`critical`，每条消息带一个级别，您调最低级别看哪些留得下：

<LoggingLab mode="levels" />

您把最低级别调到 `error`，前四行都标成了过滤。调到 `debug`，只有 `trace` 低于门槛。`off` 表示全部关闭。这就是日志库给您的开关，不用重编，不用注释代码。

## 对应到 greet

咱们把四回里用的代码对照着看一遍。`main.cpp` 全文在这里：

```cpp
#include <yaml-cpp/yaml.h>

#include <cstring>
#include <iostream>
#include <string>

// 系列延续：greet 从 greet.yaml 读问候语，按 repeat 次数向命令行里的名字问好。
// 这一篇只用 std::cerr，把“没有日志库”时的几处不方便留在代码里给读者看：
// 级别和来源靠 << 手拼，过程信息要靠 --verbose 开关，格式每处各写一遍。

int main(int argc, char* argv[]) {
    bool verbose = false;
    const char* name = nullptr;
    for (int i = 1; i < argc; ++i) {
        if (std::strcmp(argv[i], "--verbose") == 0) {
            verbose = true;
        } else {
            name = argv[i];
        }
    }
    if (name == nullptr) {
        std::cerr << "用法：greet <名字> [--verbose]\n";
        return 1;
    }

    try {
        if (verbose) {
            std::cerr << "[info] 正在读取 greet.yaml\n";
        }
        const YAML::Node config = YAML::LoadFile("greet.yaml");
        // greeting 要是非空标量：缺键、空值（YAML null）和空串都算缺必填项，
        // 不做这个判断，`greeting:` 后面空着会被 as<std::string> 读成字面 "null"。
        const YAML::Node& greetingNode = config["greeting"];
        // 判断从左往右短路：IsDefined 接住缺键，IsScalar 排除空值 null，
        // 都过了才转字符串查空串。
        if (!greetingNode.IsDefined() || !greetingNode.IsScalar() ||
            greetingNode.as<std::string>().empty()) {
            std::cerr << "[error] greet.yaml: 缺少必填项 greeting\n";
            return 1;
        }

        const std::string greeting = greetingNode.as<std::string>();
        if (verbose) {
            std::cerr << "[info] greeting = " << greeting << "\n";
        }
        const int repeat = config["repeat"] ? config["repeat"].as<int>() : 1;
        if (repeat < 1 || repeat > 10) {
            std::cerr << "[error] greet.yaml: repeat 要在 1 到 10 之间\n";
            return 1;
        }
        for (int i = 0; i < repeat; ++i) {
            std::cout << greeting << "，" << name << "！\n";
        }
        if (verbose) {
            std::cerr << "[info] 一共问候了 " << repeat << " 次\n";
        }
    } catch (const YAML::Exception& e) {
        std::cerr << "[error] greet.yaml: " << e.what() << "\n";
        return 1;
    }

    return 0;
}
```

请您再数一遍 `std::cerr`。七处，三处套着 `if (verbose)`，四处是报错和用法。每处前缀都是手写的，每处 `if` 都是手写的。这还是 `greet` 这种只有几十行的程序。

`greetingNode` 后面的判断，咱们在上一篇讲过。找不到 `greeting`，`IsDefined()` 返回假。键在，值是 YAML 的空值 `null`，`IsScalar()` 把它排除。空字符串仍是标量，转成字符串后再用 `empty()` 查一次。

剩下几种坏配置，您自己跑一遍就能看到：

```terminal
$ printf 'greeting: 你好\nrepeat: 两次\n' > greet.yaml
$ ./build/greet 小明
[error] greet.yaml: yaml-cpp: error at line 2, column 9: bad conversion
$ echo $?
1
$ printf 'greeting: 你好\nrepeat: 99\n' > greet.yaml
$ ./build/greet 小明
[error] greet.yaml: repeat 要在 1 到 10 之间
$ echo $?
1
```

这两条报错都带 `[error]` 前缀，格式一样。您注意到了吗，第一条有行列号，第二条没有。这不是咱们疏忽，是 `e.what()` 里碰巧有，而 `repeat` 范围那条是咱们自己拼的句子。同一个程序里，报错的详细程度都不统一，这就是第二回讲的事。

## 把手工活交出去

四回试下来，`cerr` 每次都能靠您多写几行代码过去。存文件靠 shell，统一格式靠手拼，开关靠 `bool`，分流靠 `grep`。每一样都行，每一样都要您自己照看。

[《spdlog 入门》](02-spdlog.md)里，咱们把 `greet` 里这七处 `std::cerr` 换成 spdlog 的调用。您会看到级别、格式、开关是怎么从您的代码里搬到库里的，而 `greet` 的 `main.cpp` 反而比现在短。

## 参考资料

<ReferenceCard title="参考文献">
  <ReferenceItem
    :id="1"
    author="cppreference 社区"
    title="std::cerr"
    publisher="cppreference.com"
    chapter="对象定义与 unitbuf 标志"
    url="https://en.cppreference.com/w/cpp/io/cerr"
  />
  <ReferenceItem
    :id="2"
    author="Jesse Beder"
    title="yaml-cpp README"
    publisher="GitHub"
    chapter="官方 FetchContent 接法"
    url="https://github.com/jbeder/yaml-cpp/blob/yaml-cpp-0.9.0/README.md"
  />
</ReferenceCard>
