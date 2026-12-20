---
title: "spdlog 入门"
description: "把 spdlog 拉进 greet 工程：FetchContent 引库、stderr 记录器、set_level 按参数切级别、set_pattern 定格式，同一份配置在 debug 与 warn 两个级别下的真实输出，以及过滤发生在哪一层"
chapter: 7
order: 2
tags:
  - host
  - cpp-modern
  - intermediate
difficulty: intermediate
platform: host
cpp_standard: [20]
reading_time_minutes: 16
prerequisites:
  - "读进来：用 yaml-cpp 读配置"
  - "日志解决什么问题"
related:
  - "日志解决什么问题"
  - "写到哪里去"
---

# spdlog 入门

上一篇[《日志解决什么问题》](01-why-logging.md)说了日志管什么：程序跑的时候想告诉人的话，交给日志，正常输出只留程序该产出的结果。这一篇把这件事做进 greet，日志库选 spdlog，配置还是上一篇的 yaml-cpp。您跟着敲下来，会看到 debug 级别把读配置的动作也报出来，warn 级别把它滤掉，报错的话两级都在。

## 把 spdlog 拉进工程

spdlog 是一个 C++ 日志库，咱们在它的 README 里能读到定位，Fast C++ logging library<RefLink :id="1" preview="spdlog README, Fast C++ logging library" />。版本用 v1.17.0，发布于 2026 年 1 月 4 日<RefLink :id="2" preview="spdlog v1.17.0, GitHub releases, 2026-01-04" />，它随库带了一份 {fmt}，日志正文里的 `{}` 格式化就交给它。

打开[配套工程](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/tree/main/code/examples/vol7/practice-logging/02-spdlog)里的 `CMakeLists.txt`，您会看到咱们沿用了[《读进来：用 yaml-cpp 读配置》](../practical01-bootstrap-with-config-file/02-read-config-with-yaml-cpp.md)里的 `FetchContent`，在 yaml-cpp 后面加了 spdlog：

```cmake
cmake_minimum_required(VERSION 3.20)
project(greet LANGUAGES CXX)

include(FetchContent)
FetchContent_Declare(
    yaml-cpp
    GIT_REPOSITORY https://github.com/jbeder/yaml-cpp.git
    GIT_TAG yaml-cpp-0.9.0
    GIT_SHALLOW TRUE
)
FetchContent_MakeAvailable(yaml-cpp)

FetchContent_Declare(
    spdlog
    GIT_REPOSITORY https://github.com/gabime/spdlog.git
    GIT_TAG v1.17.0
    GIT_SHALLOW TRUE
)
FetchContent_MakeAvailable(spdlog)

add_executable(greet main.cpp)
target_compile_features(greet PRIVATE cxx_std_20)
target_link_libraries(greet PRIVATE yaml-cpp::yaml-cpp spdlog::spdlog)
```

两个库各占一段 `FetchContent_Declare` 加 `FetchContent_MakeAvailable`，咱们对照着看，写法一模一样，换的只有名字、地址和版本号。`target_link_libraries` 里多了一项 `spdlog::spdlog`，这是 spdlog 自己定义的目标名，链接它，头文件路径和库文件都跟着到位。

构建咱们在示例目录里做，两条命令：

```terminal
$ cmake -S . -B build
$ cmake --build build
```

## 建一个记录器，认级别

示例的 main.cpp 全文在这里，咱们从上往下读：

```cpp
#include <spdlog/sinks/stdout_sinks.h>
#include <spdlog/spdlog.h>

#include <yaml-cpp/yaml.h>

#include <iostream>
#include <string>

int main(int argc, char* argv[]) {
    if (argc != 3) {
        std::cerr << "用法：greet <名字> <日志级别>\n"
                  << "日志级别只认 debug 和 warn\n";
        return 1;
    }
    const std::string name = argv[1];
    const std::string level_arg = argv[2];

    auto logger = spdlog::stderr_logger_mt("greet");
    logger->set_pattern("[%l] %v");

    if (level_arg == "debug") {
        logger->set_level(spdlog::level::debug);
    } else if (level_arg == "warn") {
        logger->set_level(spdlog::level::warn);
    } else {
        std::cerr << "不认识的日志级别：" << level_arg << "\n";
        return 1;
    }

    logger->debug("正在读配置 greet.yaml");

    YAML::Node config;
    std::string greeting;
    int repeat = 1;
    try {
        config = YAML::LoadFile("greet.yaml");
        if (!config["greeting"] || !config["greeting"].IsScalar()) {
            logger->error("greet.yaml: 缺少必填项 greeting");
            return 1;
        }
        greeting = config["greeting"].as<std::string>();
        if (config["repeat"]) {
            repeat = config["repeat"].as<int>();
        }
        if (greeting.empty()) {
            logger->error("greet.yaml: greeting 不能为空");
            return 1;
        }
        if (repeat < 1 || repeat > 10) {
            logger->error("greet.yaml: repeat 要在 1 到 10 之间");
            return 1;
        }

        for (int i = 0; i < repeat; ++i) {
            std::cout << greeting << "，" << name << "！\n";
        }
    } catch (const YAML::Exception& e) {
        logger->error("读 greet.yaml 失败：{}", e.what());
        return 1;
    }

    return 0;
}
```

咱们调用 `spdlog::stderr_logger_mt("greet")` 创建名为 `greet` 的记录器<RefLink :id="3" preview="stdout_sinks.h 中的 stderr_logger_mt 声明" />。名称里的 `stderr` 指标准错误流，`mt` 表示支持多线程使用。

记录器手里拿着一个 sink。sink 是真正把日志写到目标的对象，控制台是一种，文件是另一种，greet 用的是 `stderr_logger_mt` 替咱们选好的控制台 sink，目标只有标准错误流一处。

读文件和取值咱们整段包进同一个 try。greeting 的要求是非空标量，键不在，或者写成了序列、映射，都按缺少必填项报，退出 1。`repeat` 不写按 1 次跑，写了就按 int 取，值填成“两次”这样的非数字，yaml-cpp 在 `as<int>()` 那里抛异常，`catch` 接住报一句读失败，带行列号。取到的值还得过 greet 自己的两条：greeting 空串不行，repeat 得在 1 到 10 之间，越线的同样退出 1，消息由 `logger->error` 给出。

`logger->debug(...)` 和 `logger->error(...)` 是往记录器里交消息的两个调用。级别在源码的 `common.h` 里排成一列，枚举值从低到高是 trace、debug、info、warn、err、critical，再加一个 off 表示全关<RefLink :id="4" preview="spdlog v1.17.0, common.h, level 枚举与级别文本" />。同一处源码里还挨着定义了级别文本，枚举叫 `warn`，打出来是 `warning`，枚举叫 `err`，打出来是 `error`。每条消息带一档级别，记录器自己带一个阈值，`set_level` 定的就是这个阈值，阈值以下的消息进不了输出，咱们后面的实录全靠这一下过滤。

您在命令行里传 `debug` 或 `warn`，程序就把相应的枚举值传给 `set_level`。注意两次运行都会执行 `logger->debug("正在读配置 greet.yaml")`，改变的是记录器的最低级别。

::: tip 编译期开关只管宏
源码里 `SPDLOG_ACTIVE_LEVEL` 这个开关配合 `SPDLOG_DEBUG` 之类的宏做编译期裁剪，级别不够时宏展开成空语句<RefLink :id="6" preview="spdlog v1.17.0, spdlog.h, SPDLOG_DEBUG 宏与 SPDLOG_ACTIVE_LEVEL" />。`logger->debug()` 是普通成员函数，咱们要留意，宏的裁剪不作用于它，它每次编译都在，出不出去由运行时的 `set_level` 说了算。greet 的级别全在运行时定。
:::

## 定一个格式

`logger->set_pattern("[%l] %v")` 管日志长什么样。改格式推荐走 pattern 字符串，源码在 `pattern_formatter-inl.h` 里处理它<RefLink :id="5" preview="spdlog v1.17.0, pattern_formatter-inl.h, %l %v 与默认格式" />。pattern 是一串普通字符加 `%` 开头的占位符，咱们数一数，这里用了两个：`%l` 换成消息的级别文本，`%v` 换成消息正文。方括号原样照印。

您要给日志加上时间戳，可以试试 `[%Y-%m-%d %H:%M:%S.%e] [%l] %v`，这里 `%e` 表示毫秒。咱们在示例里省去了时间，方便逐行比较。

## 同一份输入，两个级别

示例目录里放了两份配置。greet.yaml 只有 `repeat: 2` 一行，缺必填项 greeting，是坏配置。good.yaml 补上 `greeting: 你好`，是好的。咱们把两份配置乘两个级别，跑四组，输出逐字贴在下面：

第一组，咱们拿坏配置加 debug 级别跑：

```terminal
$ ./build/greet 小明 debug
[debug] 正在读配置 greet.yaml
[error] greet.yaml: 缺少必填项 greeting
$ echo $?
1
```

第二组，坏配置不变，咱们换 warn 级别：

```terminal
$ ./build/greet 小明 warn
[error] greet.yaml: 缺少必填项 greeting
$ echo $?
1
```

第三组，咱们用 `cp good.yaml greet.yaml` 把配置修好，debug 级别再跑：

```terminal
$ cp good.yaml greet.yaml
$ ./build/greet 小明 debug
[debug] 正在读配置 greet.yaml
你好，小明！
你好，小明！
```

第四组，修好的配置换 warn 级别，咱们再跑一遍：

```terminal
$ ./build/greet 小明 warn
你好，小明！
你好，小明！
```

差别集中在 debug 行上，咱们逐组看过去。第一组和第二组用的是同一份坏配置、同一处 `logger->error`，报错行一字不差，退出码都是 1。debug 级别下前面多一行 `[debug] 正在读配置 greet.yaml`，warn 级别下它没了：消息的级别是 debug，记录器的阈值是 warn，warn 比 debug 高，消息在记录器那里就被拦下了，连格式化都不用做。error 档在 warn 之上，照常出门。

问候语两行是 `std::cout` 打的，走标准输出，跟日志无关，所以两个级别下都是两行。您把 `2>/dev/null` 加到命令后面，debug 行和 error 行全消失，问候语照打，标准输出交结果，标准错误交日志，重定向时两边互不打扰。

<LoggingLab mode="dispatch" />

面板里咱们多接了一个文件。开头消息和记录器都是 `debug`，文件收得到，控制台要求至少 `warn`，所以不显示。您把记录器调到 `warn`，两个目标就都收不到这行 `debug` 了。保持各处门槛不变，把消息换成 `error`，两边都会写入。

::: warning 相对路径按工作目录找
`"greet.yaml"` 里没有目录，程序按工作目录找它。您在示例目录里跑，文件就在旁边。换个目录跑，得把配置文件带过去，或者把路径改成绝对路径。
:::

## 写到哪里去

greet 的日志只有一个去处，一个 sink。哪天您想让日志同时进终端和文件，或者给文件单独设一道阈值，就得自己摆弄 sink，让记录器带着几个目标各走各的。下一篇[《写到哪里去》](03-sinks.md)就讲这个。

## 参考资料

<ReferenceCard title="参考文献">
  <ReferenceItem
    :id="1"
    author="Gabi Melman"
    title="spdlog: Fast C++ logging library"
    publisher="GitHub"
    chapter="README"
    url="https://github.com/gabime/spdlog/blob/v1.17.0/README.md"
  />
  <ReferenceItem
    :id="2"
    author="Gabi Melman"
    title="Release v1.17.0"
    publisher="GitHub Releases"
    :year="2026"
    chapter="2026-01-04 发布"
    url="https://github.com/gabime/spdlog/releases/tag/v1.17.0"
  />
  <ReferenceItem
    :id="3"
    author="Gabi Melman"
    title="spdlog v1.17.0 源码"
    publisher="GitHub"
    chapter="include/spdlog/sinks/stdout_sinks.h，stderr_logger_mt 与 mt、st 后缀"
    url="https://github.com/gabime/spdlog/blob/v1.17.0/include/spdlog/sinks/stdout_sinks.h"
  />
  <ReferenceItem
    :id="4"
    author="Gabi Melman"
    title="spdlog v1.17.0 源码"
    publisher="GitHub"
    chapter="include/spdlog/common.h，level 枚举与 SPDLOG_LEVEL_NAME 级别文本"
    url="https://github.com/gabime/spdlog/blob/v1.17.0/include/spdlog/common.h"
  />
  <ReferenceItem
    :id="5"
    author="Gabi Melman"
    title="spdlog v1.17.0 源码"
    publisher="GitHub"
    chapter="include/spdlog/pattern_formatter-inl.h，%l 与 %v 占位符、默认格式 %+"
    url="https://github.com/gabime/spdlog/blob/v1.17.0/include/spdlog/pattern_formatter-inl.h"
  />
  <ReferenceItem
    :id="6"
    author="Gabi Melman"
    title="spdlog v1.17.0 源码"
    publisher="GitHub"
    chapter="include/spdlog/spdlog.h，SPDLOG_DEBUG 宏与 SPDLOG_ACTIVE_LEVEL 编译期开关"
    url="https://github.com/gabime/spdlog/blob/v1.17.0/include/spdlog/spdlog.h"
  />
</ReferenceCard>
