---
title: "发布 ZerOS v0.1.0：从桌面测试到开发板点灯"
description: "咱们从 ZerOS v0.1.0 的独立副本跑完 15 项桌面测试，在 Renode 和 QEMU 里对照两块板的串口心跳，再给 Blue Pill 编译点灯固件。这次没烧录，文中另附烧录方法和 PC13 指示灯的预期表现。"
chapter: 9
order: 4
tags:
  - stm32f1
  - intermediate
  - 嵌入式
  - 工具链
difficulty: intermediate
platform: stm32f1
cpp_standard: [23]
reading_time_minutes: 7
prerequisites:
  - "睡着就调慢心跳:tickless、读清竞态与 24 位分期续杯"
related:
  - "跑五秒,说出你的台词:CI 冒烟、include 防火墙与体积闸门"
current_status:
  title: v0.1.0 挂牌出门
  detail: ZerOS的篇章正在打磨ing
  variant: polishing
  icon: 🎉
---

# 发布 ZerOS v0.1.0：从桌面测试到开发板点灯

上一篇咱们让任务睡了四回，每回 500 毫秒。关掉 tickless，两秒钟里数到 2000 次周期中断。打开以后，周期中断一次也没来，单次定时器响了 12 回，任务倒是每回都准点醒了。

内核写到这儿，咱们要把 ZerOS 发出去了。您看看旧版 `README.md` 里怎么教大伙跑示例的，下面节选自原文：

> ````markdown
> # ZerOS: A toy C++23 written OS
>
> for fun!
>
> ```shell
> # configure (cross toolchain, once)
> cmake -B build -DCMAKE_TOOLCHAIN_FILE=cmake/arch/arm-none-eabi.cmake
>
> # build & run in Renode
> cmake --build build --target renode-bluepill
> ```
> ````

您要是拿旧 README 里的第二条命令去跑 [ZerOS v0.1.0](https://github.com/Awesome-Embedded-Learning-Studio/ZerOS/tree/v0.1.0)，CMake 已经找不到 `renode-bluepill` 这个目标了。现在每个示例都有自己的名字，您想看串口心跳，就用 `run-heartbeat`。

您翻开发布版的中文 README，页头有五枚徽章，点 English 就能读到 `README.en.md`。其中一枚写着 MIT，咱们再翻到文末的许可说明看一眼：ZerOS 用 MIT，`third_party/` 下 ST 的 CMSIS 器件头另列为 Apache-2.0。

## 换一份干净的代码，跑桌面测试

您前面做实验的目录留着，咱们另找个地方，把发布版单独取回来。进了 `zeros-release`，后面的命令都在这个副本的根目录里敲。

```shell
git clone --branch v0.1.0 https://github.com/Awesome-Embedded-Learning-Studio/ZerOS.git zeros-release
cd zeros-release
git rev-parse HEAD
```

您核对一下，最后一行应当打出 `6c0a4f73314513d6326fe4b5cc56fe00c3eb325b`。这会儿还用不着开发板，咱们在 Linux 下跑单元测试，用的是支持 C++23 的 GCC。项目要求 CMake 至少为 3.20 版，头一回配置时还得联网，因为 CMake 会用 `FetchContent` 从 GitHub 下载测试框架 Catch2。

```shell
cmake -S . -B build-host -DZEROS_BUILD_TESTS=ON -DCMAKE_BUILD_TYPE=Debug
cmake --build build-host -j 4
ctest --test-dir build-host --output-on-failure
```

您在 CTest 的输出里还能找到内存池那一项 `test_bitmap_pool`，往下看，最后一项轮到了栈水位：

```text
15/15 Test #15: test_stack_watermark .............   Passed    0.01 sec

100% tests passed out of 15
```

## 两块板子，串口里同样的两句话

刚才咱们打开了 `ZEROS_BUILD_TESTS`，CMake 就只生成桌面测试的构建目标。要给 Cortex-M3 编固件，咱们另外用一个 `build` 目录，免得沿用 `build-host` 里那套桌面编译器配置。

请您在 `zeros-release` 根目录里，只执行内存池实验[准备设备头](../01-heapless-memory/05-pool-on-blue-pill.md#device-headers)一节里的三条命令，取回子模块，确认能找到 `stm32f1xx.h`。咱们留在 v0.1.0，不切换版本，也不用找旧版的 `example/main.cpp`。备好 `arm-none-eabi-gcc` 14 或更新版本和 Renode，咱们就能跑 Blue Pill 的心跳了：

```shell
cmake -S . -B build -DCMAKE_TOOLCHAIN_FILE=cmake/arch/arm-none-eabi.cmake
cmake --build build --target run-heartbeat -j 4
```

如果您看到 `E04: Could not resolve type: 'I2C.STM32F4_I2C'`，Renode 在读板子的描述文件时就停了。这回咱们用 Renode 1.17.1，只在实验副本里改了 `src/board/stm32f103_bluepill/sim/renode/bluepill.repl`。给第 44 到 50 行加上 `//`，把 `i2c1` 和 `i2c2` 连同各自的中断映射一起注释掉，再跑一遍 `run-heartbeat`。咱们这回看的是串口，没测 I2C。

您在 Renode 的日志里找 `usart1`，咱们把时间戳和日志前缀略掉，串口打出来的是这几行：

```text
ZerOS demo: heartbeat
Hello! ZerOS
A heartbeat example!
```

换到 QEMU 的 MPS2-AN385，咱们还用刚才那个 `build`。您确认终端里能用 `qemu-system-arm` 和 `timeout`，就可以直接跑第二块板的示例：

```shell
cmake --build build --target run-mps2-heartbeat -j 4
```

```text
ZerOS demo: heartbeat (mps2)
Hello! ZerOS
A heartbeat example!
```

您看，只有头一行多了个 `(mps2)`。底下那两句话，咱们交给了两个任务各说一句，各自睡上 500 毫秒，醒了再说。等您看到 `timeout - normal exit for a resident demo`，是启动脚本到点关掉了 QEMU，两个任务自己可不会退出来。

## 给 Blue Pill 编一份点灯固件

您看 README 里快速上手的最后一条命令，`flash-heartbeat` 烧进去的还是串口心跳。咱们想看板载 LED 闪，就得换成示例表里的 `blink`。手边没有板子也能编，`zeros-demo-blink` 不会烧录：

```shell
cmake --build build --target zeros-demo-blink -j 4
```

咱们编出了 `zeros-demo-blink.elf`，链接器报出来的用量如下：

```text
Memory region         Used Size  Region Size  %age Used
           FLASH:        4180 B        64 KB      6.38%
             RAM:        2596 B        20 KB     12.68%
```

::: warning 烧录会覆盖板上原有的固件
这次咱们只验证到交叉编译和链接成功，没有烧录，也没在开发板上验证 LED。您确认可以覆盖原固件，装好 OpenOCD，用 ST-Link 接好 Blue Pill，再执行 `flash-blink`：

```shell
cmake --build build --target flash-blink
```

:::

您对照[点灯任务的源码](https://github.com/Awesome-Embedded-Learning-Studio/ZerOS/blob/v0.1.0/src/board/stm32f103_bluepill/example/blink/main.cpp#L22-L31)看，PC13 拉低时灯亮。咱们每翻转一次电平，便让任务睡 1000 毫秒，所以预期是亮一秒、灭一秒。

## 尾声：从超级循环到 v0.1.0

刚搭好工程那会儿，咱们在 `main` 的超级循环里等中断，串口每秒报一声 `tick`，连个任务都没有。后来咱们[在 Blue Pill 的裸机程序里试了内存池](../01-heapless-memory/05-pool-on-blue-pill.md)，把时钟和调度器写起来，才有了两个任务轮流跟您打招呼。如今换到 QEMU 里的第二块板，咱们又听到了那句 `Hello! ZerOS`。

v0.1.0 的 README 里列了 12 个示例。您要是还想把开头那四次小睡跑一遍，咱们就留在 `zeros-release` 根目录里，沿用[上一篇做 Renode 对照实验](./03-tickless-idle.md)时的前两条配置命令。后两条构建命令里的 `zeros-demo-tickless` 只编译固件，您把目标都换成 `run-tickless`，才能启动 Renode。咱们今天就走到这里。
