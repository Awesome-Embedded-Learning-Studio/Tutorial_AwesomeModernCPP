---
title: "STM32 实践大纲"
status: draft
created: 2026-12-11
assignee: charliechen
---

# STM32 实践大纲

本大纲规划 F103 教程站今年的三件事：补上可验证的 I2C 传感器驱动练习，写一个 F103 到 F407 的迁移示例，和 ST-Forge 互链共用例程。模式站补不补对象池、侵入式容器、中断安全三个专题是待定事项。用户 2026-12-11 把 STM32 定为下一代的新项目之一。

## 定位

F103 教程站教的是：在 Blue Pill（STM32F103C8T6）上、在 HAL 之上用现代 C++ 写应用层。ST-Forge 讲芯片和外设怎样工作，本站讲怎么组织应用，两边共用例程、互相链接。Renode 模拟器先行，没有开发板的读者能跟到 I2C。

## Current Assets

- 八站 33 篇（不含 index）：env-setup 8、led 9、button 2、uart 2、time 5、patterns 7，i2c 和 f103-to-f407 是占位页（「状态：规划中」）。
- Renode 覆盖（2026-12-11 逐篇数）：env-setup 8 篇全部、led 9 篇里 7 篇、uart 2 篇全部、time 5 篇里 3 篇、patterns 7 篇里 4 篇、button 2 篇里 1 篇提到 Renode。UART 站正文贴了 PTY 里抓到的 help、ping、echo 实测输出。
- libestdx（`third_party/libestdx`，子模块）有 11 个示例，多数带 `renode.resc` 和 `check_renode.py`：blinky、register_led、gpio、led、button、uart、log、button_events、uart_ring、tim_heartbeat、button_confirm。CMake 目标 `check_uart_renode`、`check_log_renode`、`check_button_renode`、`check_ring_renode` 现成。没有 I2C 驱动，工具链文件只有 `stm32f103c8t6.cmake` 和 `.ld`。
- CI：`.github/workflows/build-examples.yml` 的 STM32 job 装 Renode 1.16.1，只编译 libestdx 示例，没有调用 check 目标。本机 Renode 是 1.17.0。libestdx 的 README 写仿真另需 Renode 1.16 以上。
- Renode 自带的模型（本机 1.17.0 核对）：F103 的 I2C 控制器 `I2C.STM32F1_I2C` 挂在 i2c1 0x40005400、i2c2 0x40005800，传感器有 `I2C.BME280`（温度、湿度、气压可用监视器命令灌入）。F407 有 `platforms/cpus/stm32f4.repl` 和 `stm32f4_discovery` 板级文件，对应 STM32F407VGT6。
- `f407/` 子域只有一页 index，写着接迁移站后的「F407 进阶部分」。

## Gaps

- I2C 站只有概述，没有传感器型号、没有驱动分层、没有验证方式。libestdx 没有 I2C 主机模板。
- F407 迁移站只有占位，仓库里没有写 F407 是哪块板，没有 F407 的工具链文件和链接脚本，libestdx 的引脚映射只在 F103 上验过。
- 模式站七个专题都是日志组件系列，总站第二阶段点名的对象池、侵入式容器、中断安全一个没有。
- 教程没有逐篇标明结果来自模拟器还是开发板。需要开发板的测试没写板型和观测方法。
- 和 ST-Forge 的互链只有总站的一句「对照」，没落到章节。

## Scope

- 在范围内：I2C 练习的篇目、驱动分层、Renode 验证。F407 迁移示例的板型、工具链、配置差异清单。与 ST-Forge 共用例程的链接方式。每篇标明验证范围。
- 不在范围内：完整的 STM32F4 教程，ESP32。对象池等三个专题做不做在待定事项。ZerOS 连载归 `../vol8-domains/`。

## 方案

### I2C 传感器驱动练习

- 传感器选 BME280（待定事项 1）。理由：Renode 自带模型，没板也能验。寄存器级的读法（校准参数、温度补偿）比只读一个寄存器更有教学价值，也接得上模式站的「资源生命周期」话题。
- 分三层写：libestdx 加一个 I2C 主机模板（配置写进类型，和 Gpio、Uart 模板同款），教程里写 BME280 的寄存器级驱动（读 ID、读校准、读原始值、补偿），应用层把温度湿度打到 UART。
- 验证：Renode 脚本挂 `I2C.BME280@ i2c1 0x76`，用监视器命令灌固定的温度湿度，`check_i2c_renode` 核对 UART 输出。正文贴出命令和输出。
- 篇目提议四篇：总线时序与 HAL 的 I2C 怎么对上、驱动分层与错误向上传播、BME280 寄存器级读取、资源生命周期与超时。占位页概述里写的三件事（总线时序封装、错误与超时向上传播、资源生命周期）正好是后三篇。

### F103 到 F407 的迁移示例

- 板型是待定事项 2。建议 STM32F407 Discovery（VGT6），Renode 有现成板级文件，没板也能复做。是别的板就要自己写一份 `.repl`。
- 要换的东西写成清单：时钟树（F103 的 72MHz 对 F407 的 168MHz 和 PLL 配置）、引脚映射、FPU 与编译选项（`-mfpu=fpv4-sp-d16 -mfloat-abi=hard`）、HAL 的初始化、链接脚本和 Flash 大小。不换的是应用层：libestdx 的 Gpio、Uart、Log 模板和模式站攒下的代码。
- 工具链：libestdx 加 `stm32f407vgt6.cmake` 和 `.ld`，在 Renode 的 stm32f4_discovery 上跑 LED 和 UART 两个现成示例，作为「应用层一行不改」的证据。
- 篇目提议两篇：迁移清单（换什么、留什么）、在 F407 上跑通 F103 的应用。

### 与 ST-Forge 互链

- 共用的例程：点灯模板和 UART。各自讲清本路线的重点，ST-Forge 讲芯片和外设怎样工作，本站讲怎么在 HAL 之上组织应用。
- 链接按总站的交接约定写：对方仓库的 Tag 或 SHA、前置、文件映射、构建测试命令、预期结果。

### 标明验证范围

每篇在正文开头标一行：桌面电脑、Renode 模拟器、开发板（板型与观测方法）。没测过的写明。和 `../verification-release/` 的「核心示例写清环境」共用一张表。

## 工作顺序

1. 盘点八站的验证范围，先标出哪些是 Renode、哪些是开发板实测。
2. libestdx 加 I2C 主机模板和 `check_i2c_renode`，先在 Renode 上跑通 BME280 读取。
3. 写 I2C 四篇。
4. 定 F407 板型，libestdx 加工具链，Renode 上跑通 LED 和 UART。
5. 写迁移两篇。
6. 和 ST-Forge 对接互链，按交接约定补 Tag 或 SHA。
7. 对象池、侵入式容器、中断安全三个专题，做了再排。

## Dependencies

- I2C 依赖 libestdx 新驱动和 Renode 的 `I2C.BME280` 模型。教程声明的 Renode 版本是 1.16 以上，CI 是 1.16.1，BME280 模型在 1.16.1 里有没有要先查发布说明。
- F407 依赖板型决定，和 lib-selection.md 待定事项第 4 条（LVGL 板端等 f407）相关但不阻塞。
- 互链依赖 ST-Forge 那边的点灯模板稳定，总站写的是「不等 ST-Forge 的点灯模板调整」。

## Acceptance

- [ ] I2C 四篇上线，`check_i2c_renode` 在 CI 里跑，正文贴的 UART 输出与 Renode 实际输出一致。
- [ ] 迁移两篇上线，F407 的 LED 和 UART 示例在 Renode 跑通，应用层代码与 F103 版逐字相同。
- [ ] 与 ST-Forge 的互链双向可达，按交接约定写了 Tag 或 SHA。
- [ ] 八站每篇标明验证范围。
- [ ] 本大纲待定事项逐条有定论，从 draft 转 active。

## 待定事项

1. **传感器型号。** 建议 BME280。备选是 Renode 测试里出现过的 LSM6DSO。
2. **F407 板型。** 建议 STM32F407 Discovery（VGT6）。
3. **对象池、侵入式容器、中断安全三个专题做不做、先做哪个。** 总站第二阶段写「按例程需要补」。
4. **驱动分层放在 libestdx 还是教程自带的示例里。** 建议 libestdx，和其他模板一致，ST-Forge 的 C 主课不依赖它。
5. **BME280 模型在 Renode 1.16.1 里有没有。** 没有的话要么升 CI 的 Renode，要么换一个模型。
