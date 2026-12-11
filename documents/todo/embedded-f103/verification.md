# F103：现有示例和验证范围

[八站导航](../../vol8-domains/embedded/f103/index.md)是盘点入口。[libestdx 示例目录](https://github.com/Awesome-Embedded-Learning-Studio/libestdx/tree/802684164def14b0bd901598d15797656c5125e0/examples)是当前代码来源。教程发布、编译成功、模拟器运行、开发板实测是不同的事实，分别记录。

## 已完成，保留证据

- [x] LED 和 UART 示例已有 Renode 运行记录（已发布）。[LED 的 MMIO 实验](../../vol8-domains/embedded/f103/01-led/02-mmio-essence.md)贴了 Renode 读回值，GPIOC 输出数据寄存器在 `0x00002000` 和零之间变化。[UART 阻塞控制台](../../vol8-domains/embedded/f103/03-uart/01-blocking-console.md)有伪终端（PTY）里的 `help`、`ping`、`echo` 会话，[UART 中断控制台](../../vol8-domains/embedded/f103/03-uart/02-interrupt-ring-console.md)有忙碌结束后按原序处理 `ping` 与 `echo` 的记录。[阻塞示例构建文件](https://github.com/Awesome-Embedded-Learning-Studio/libestdx/blob/802684164def14b0bd901598d15797656c5125e0/examples/05_uart/CMakeLists.txt)定义 `check_uart_renode`，[中断示例构建文件](https://github.com/Awesome-Embedded-Learning-Studio/libestdx/blob/802684164def14b0bd901598d15797656c5125e0/examples/08_uart_ring/CMakeLists.txt)定义 `check_ring_renode`。这里保留的是已有模拟器证据，不表示所有分支、持续集成或开发板已经验证。

## 给每种结果标明出处

- [ ] 盘点[起步](../../vol8-domains/embedded/f103/00-env-setup/index.md)和 [LED](../../vol8-domains/embedded/f103/01-led/index.md)。逐篇写出示例路径、工具版本、运行命令及能支撑正文的原始结果。用[时钟门控实验](../../vol8-domains/embedded/f103/01-led/03-rcc-clock-gate.md)检查是否清楚区分了手册、Renode 和开发板证据。
- [ ] 盘点[按键](../../vol8-domains/embedded/f103/02-button/index.md)、[串口](../../vol8-domains/embedded/f103/03-uart/index.md)和[时间](../../vol8-domains/embedded/f103/04-time/index.md)。逐篇注明模拟器能触发的路径、只从源码或手册判断的分支，以及需要开发板复核的现象。引用 UART 已有会话即可，不重记为新完成的实验。
- [ ] 盘点[模式站](../../vol8-domains/embedded/f103/06-patterns/index.md)的现有文章和示例，分别记录桌面测试、Renode 输出和开发板观测。模式站候选内容的去留只在[模式专题](patterns-and-handoff.md)跟踪。
- [ ] 在八站正文补齐验证范围并核对覆盖。没有运行的结果写未测或仅编译，需要开发板的项目写清所需板型与观测方法。实际做了开发板实验才记录板型、连接、工具、操作和原始输出。[I2C](i2c.md)与[迁移](f407-migration.md)未交付时只注明占位，交付后引用它们的原始记录。给[验证与发布](../verification-release/README.md)的环境表提供出处，不在这里复制持续集成条目。
