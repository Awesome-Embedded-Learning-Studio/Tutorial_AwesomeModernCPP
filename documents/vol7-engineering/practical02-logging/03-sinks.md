---
title: "写到哪里去"
description: "给 greet 自己摆 sink：stderr 与 basic file 两路各带一道级别阈值，同一次运行终端只见 error、文件里 debug 到 info 全在，再加 rotating file sink 的按大小轮换，48 字节的小实验把正好满与将超限的差别看清"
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
reading_time_minutes: 16
prerequisites:
  - "spdlog 入门"
  - "日志解决什么问题"
related:
  - "spdlog 入门"
  - "快起来"
---

# 写到哪里去

[《spdlog 入门》](02-spdlog.md)里，您把记录器调到 `warn`，终端上只剩报错。等到有人问起“报错前程序读了哪个文件”，咱们才发现，报文件名的 `debug` 也没了。能不能让终端只报错，文件却保留读配置的过程？

## sink 是输出去向的对象

咱们给记录器配两个负责输出的对象，也就是 sink。一个写标准错误流，另一个写文件。两个对象都实现了 `sink` 接口<RefLink :id="1" preview="sink.h 的 log、flush 和 set_level" />，各有自己的最低级别。记录器按列表逐个检查 `should_log`，消息达到某个目标的最低级别，才调用它的 `log`<RefLink :id="2" preview="sink-inl.h 的级别比较" /><RefLink :id="3" preview="logger.h 中的 sink 列表" />。

咱们在[双路输出示例](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/tree/main/code/examples/vol7/practice-logging/03-sinks)里沿用上篇的 `CMakeLists.txt`，只改 `main.cpp`。

## 给 greet 配两路输出

main.cpp 全文在这里，咱们从上往下读：

```cpp
#include <spdlog/sinks/basic_file_sink.h>
#include <spdlog/sinks/rotating_file_sink.h>
#include <spdlog/sinks/stdout_sinks.h>
#include <spdlog/spdlog.h>

#include <yaml-cpp/yaml.h>

#include <iostream>
#include <memory>
#include <string>

int main(int argc, char* argv[]) {
    if (argc != 2) {
        std::cerr << "用法：greet <名字>\n"
                  << "      greet --rotate\n";
        return 1;
    }
    const std::string arg = argv[1];

    if (arg == "--rotate") {
        auto sink = std::make_shared<spdlog::sinks::rotating_file_sink_mt>(
            "greet.log", 48, 2);
        spdlog::logger logger("rotate", sink);
        logger.set_pattern("%v");
        for (int i = 1; i <= 10; ++i) {
            char round = static_cast<char>('A' + (i - 1));
            logger.info("msg {:03d} round {}", i, round);
        }
        return 0;
    }

    const std::string name = arg;

    auto stderr_sink = std::make_shared<spdlog::sinks::stderr_sink_mt>();
    stderr_sink->set_level(spdlog::level::warn);

    auto file_sink = std::make_shared<spdlog::sinks::basic_file_sink_mt>(
        "greet.log", true);
    file_sink->set_level(spdlog::level::debug);

    spdlog::logger logger("greet", {stderr_sink, file_sink});
    logger.set_level(spdlog::level::debug);
    logger.set_pattern("[%l] %v");

    logger.debug("正在读配置 greet.yaml");

    YAML::Node config;
    std::string greeting;
    int repeat = 1;
    try {
        config = YAML::LoadFile("greet.yaml");
        if (!config["greeting"] || !config["greeting"].IsScalar()) {
            logger.error("greet.yaml: 缺少必填项 greeting");
            return 1;
        }
        greeting = config["greeting"].as<std::string>();
        if (config["repeat"]) {
            repeat = config["repeat"].as<int>();
        }
        if (greeting.empty()) {
            logger.error("greet.yaml: greeting 不能为空");
            return 1;
        }
        if (repeat < 1 || repeat > 10) {
            logger.error("greet.yaml: repeat 要在 1 到 10 之间");
            return 1;
        }
        for (int i = 0; i < repeat; ++i) {
            std::cout << greeting << "，" << name << "！\n";
        }
        logger.info("问候 {} 次完成", repeat);
    } catch (const YAML::Exception& e) {
        logger.error("读 greet.yaml 失败：{}", e.what());
        return 1;
    }

    return 0;
}
```

两个 sink 咱们直接 `std::make_shared` 建出来。`stderr_sink->set_level(spdlog::level::warn)` 给这一路单独定阈值，上一篇的 `set_level` 用在记录器上，这里用在 sink 上，机制一样，够不着的当场拦下。debug 下面还有 trace 一档，greet 用不到，实际发出的消息只有 debug、info、error 三种。文件那一路定在 debug，debug、info、error 它全收，两个 sink 对着同一列消息各自挑拣。

咱们再看装进记录器的那一行，`spdlog::logger logger("greet", {stderr_sink, file_sink})` 直接在栈上把记录器建出来，花括号列表把两个 sink 一并接上，logger.h 里能数到这个接收 sink 列表的构造函数<RefLink :id="3" preview="logger.h, sinks_init_list 构造函数" />。此后记日志一律点调用。

`logger.set_level(spdlog::level::debug)` 这一行容易漏。记录器自己也带一道阈值，缺省在 info，不把它降到 debug，`logger.debug(...)` 的消息在记录器那里就被拦下，两个 sink 一个都见不着。greet 的过滤链一共三道，记录器一道，sink 各一道，实验里咱们逐道看它们怎么分工。

咱们看 pattern 那一行。`set_pattern("[%l] %v")` 用在记录器上，两个 sink 的格式一起改，仍是级别加正文。

读配置那一大段与上一篇一致，greeting 要非空标量，repeat 缺省 1 次、取值限 1 到 10，越线都报 error 退出 1，咱们不再展开。正常问候打完，咱们添了一句 `logger.info("问候 {} 次完成", repeat)`，它报的是结果之外的一件小事，正好给实验当素材，级别卡在两个 sink 的门槛之间。

工程入口就在 main 的参数检查里：`./build/greet <名字>` 走双 sink 的正常路径，`./build/greet --rotate` 进轮换实验。构建咱们在示例目录里做，两条命令：

```terminal
$ cmake -S . -B build
$ cmake --build build
```

构建时留意 file sink 构造的第二个参数，true 的意思是每次运行把 greet.log 清空重写，咱们反复跑正常路径，文件里不会堆上几轮的旧内容。

## 控制台与文件各记各的

greet.yaml 还是缺 greeting 的坏配置。咱们跑一次，终端上只有 error 一行：

```terminal
$ ./build/greet 小明
[error] greet.yaml: 缺少必填项 greeting
$ echo $?
1
```

同一个目录下有 greet.log，咱们打开它：

```terminal
$ cat greet.log
[debug] 正在读配置 greet.yaml
[error] greet.yaml: 缺少必填项 greeting
```

同一次运行的两条日志，终端收下一条，文件收下两条，debug 行只在文件里。这个实验还顺带验了一把流的分离，咱们把标准错误流丢掉再看：

```terminal
$ ./build/greet 小明 2>/dev/null
$ echo $?
1
```

终端一个字都不剩，退出码还是 1。被拦下的只是终端这一路，greet.log 里那两行照旧，咱们重定向之后打开文件就能看到。问候语走标准输出流，跟日志这一路互不打扰。

咱们补上问候语再跑一遍：

```terminal
$ cp good.yaml greet.yaml
$ ./build/greet 小明
你好，小明！
你好，小明！
$ cat greet.log
[debug] 正在读配置 greet.yaml
[info] 问候 2 次完成
```

终端上连 error 都没有，问候语是 `std::cout` 打的，与日志无关。文件里多出 info 一行，报告问候了几次。这一行在终端看不见，因为 info 低于 stderr sink 的 warn 门槛，而文件 sink 定在 debug，照收。咱们把两次运行收进一张表：

| 配置 | 终端看到   | greet.log 里         | 退出码 |
| ---- | ---------- | -------------------- | ------ |
| 坏的 | error 一行 | debug 加 error，两行 | 1      |
| 好的 | 问候两行   | debug 加 info，两行  | 0      |

您要是也想在终端看见问候次数，只把 `stderr_sink` 的最低级别降到 `info` 就行。咱们没动文件的设置，文件仍会保留 `debug`。

## 48 字节的轮换实验

您也许已经注意到了，示例每次启动都清空普通日志文件。想保留前几次的记录，又不想让文件无限增长，咱们可以按大小轮换。

咱们在 `--rotate` 模式下把 `greet.log` 的大小上限定为 48 字节，另留两份备份。格式只用 `%v`，每行连换行符共 16 字节。您看 `msg {:03d} round {}` 里的 `:03d`，它让序号补足三位，写到 10 号也不会多占一个字节。

备份编号放在哪里呢？咱们在 `calc_filename` 里能看到，spdlog 把编号放在扩展名前面<RefLink :id="4" preview="rotating_file_sink-inl.h 的 calc_filename" />，所以备份叫 `greet.1.log` 和 `greet.2.log`。

轮换模式会接着已有的文件写。咱们在示例目录下另建一个空目录，免得前面运行留下的 `greet.log` 改变轮换时机。您要重复实验，换个新目录名即可。

```terminal
$ mkdir rotate-run
$ cd rotate-run
$ ../build/greet --rotate
$ echo $?
0
$ cat greet.log
msg 010 round J
$ cat greet.1.log
msg 007 round G
msg 008 round H
msg 009 round I
$ cat greet.2.log
msg 004 round D
msg 005 round E
msg 006 round F
$ wc -c greet.log greet.1.log greet.2.log
 16 greet.log
 48 greet.1.log
 48 greet.2.log
112 total
```

咱们写了 10 行，合计 160 字节，怎么只剩 112 字节了？您从最老的 `greet.2.log` 读起，开头已经是 4 号。写入 10 号时发生了第三次轮换，1 到 3 号所在的备份让出了位置，正好少了 48 字节。

轮换的判断咱们到源码里找。v1.17.0 的 `sink_it_` 在写每条消息以前，把当前大小加上新行的字节数，加完将超限、而且磁盘上文件本身确实非空，才轮换<RefLink :id="4" preview="rotating_file_sink-inl.h, sink_it_ 的轮换判断" />。新行 16 个字节是这么来的：正文 15 个 ASCII 字符，Linux 上换行 LF 占一个字节。咱们拿上限 48 过一遍：

| 写入哪条 | 加完的大小 | 与 48 比 | 动作                                                                                                |
| -------- | ---------- | -------- | --------------------------------------------------------------------------------------------------- |
| 1 号     | 16         | 未到     | 留在 greet.log                                                                                      |
| 2 号     | 32         | 未到     | 留在 greet.log                                                                                      |
| 3 号     | 48         | 相等     | 留在 greet.log，文件停在 48 字节                                                                    |
| 4 号     | 64         | 超过     | 轮换，1 到 3 号改名 greet.1.log，4 号进新的 greet.log                                               |
| 5 号     | 32         | 未到     | 留在 greet.log                                                                                      |
| 6 号     | 48         | 相等     | 留在 greet.log                                                                                      |
| 7 号     | 64         | 超过     | 轮换，旧的 greet.1.log 改名 greet.2.log，4 到 6 号改名 greet.1.log，7 号进 greet.log                |
| 8 号     | 32         | 未到     | 留在 greet.log                                                                                      |
| 9 号     | 48         | 相等     | 留在 greet.log                                                                                      |
| 10 号    | 64         | 超过     | 第 3 次轮换，7 到 9 号进 greet.1.log，4 到 6 号进 greet.2.log，1 到 3 号被顶掉，10 号留在 greet.log |

您在下面的演示里写到 3 号停一下。文件已经占了 48 字节，名字还是 `greet.log`。再写一行才会超限，所以 4 号成了新文件的第一行。

<LoggingLab mode="rotate" />

如果写文件很慢，咱们调用 `logger.info(...)` 的线程也得等文件输出操作完成。下一篇[《快起来》](04-async.md)把写入交给后台线程，看调用方什么时候能继续干活。

## 参考资料

<ReferenceCard title="参考文献">
  <ReferenceItem
    :id="1"
    author="Gabi Melman"
    title="sink.h"
    publisher="GitHub"
    chapter="sink 接口，v1.17.0"
    url="https://github.com/gabime/spdlog/blob/v1.17.0/include/spdlog/sinks/sink.h"
  />
  <ReferenceItem
    :id="2"
    author="Gabi Melman"
    title="sink-inl.h"
    publisher="GitHub"
    chapter="should_log 与 set_level，v1.17.0"
    url="https://github.com/gabime/spdlog/blob/v1.17.0/include/spdlog/sinks/sink-inl.h"
  />
  <ReferenceItem
    :id="3"
    author="Gabi Melman"
    title="logger.h"
    publisher="GitHub"
    chapter="sinks_init_list 构造函数，v1.17.0"
    url="https://github.com/gabime/spdlog/blob/v1.17.0/include/spdlog/logger.h"
  />
  <ReferenceItem
    :id="4"
    author="Gabi Melman"
    title="rotating_file_sink-inl.h"
    publisher="GitHub"
    chapter="sink_it_ 与 calc_filename，v1.17.0"
    url="https://github.com/gabime/spdlog/blob/v1.17.0/include/spdlog/sinks/rotating_file_sink-inl.h"
  />
</ReferenceCard>
