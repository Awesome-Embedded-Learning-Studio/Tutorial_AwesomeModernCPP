# STM32 实践

从 [总 TODO](../index.md) 或[卷八](../vol8-domains/README.md)进入。本项目教读者在硬件抽象层（HAL）之上组织 C++ 应用。F103 的 LED 和串口（UART）已有 Renode 练习。年度目标还要补一个不用开发板的传感器总线（I2C）练习，模拟方案和支持的 Renode 版本仍待核对。F407 只做一个迁移示例，不扩成 STM32F4 教程或 ESP32 第二平台。

[项目大纲](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/documents/todo/embedded-f103/outline.md)保留提案和设计验收条件，不用来更新进度。其中的传感器、迁移板型和驱动放置位置仍待定。已有 F103 教程采用 Blue Pill 作为示例环境，这不等于选定了新增实验的实体板或批准了任何板端测试。

## 主题清单

| 主题 | 从哪里开始 |
|---|---|
| [现有示例和验证范围](verification.md) | 从已发布的 LED、UART Renode 记录开始，按站复核结果来自哪种环境。 |
| [I2C 传感器练习](i2c.md) | 查候选传感器的 Renode 版本支持，定型号和驱动归属，再做复跑示例和教程。 |
| [F103 到 F407 迁移](f407-migration.md) | 比较候选板型与模拟平台，确定实际要换的配置，再验证应用层能否原样使用。 |
| [模式专题和 ST-Forge 交接](patterns-and-handoff.md) | 评估三个专题，核对点灯和 UART 共享例程的入口。 |

只在主题清单勾选。完成项保留，把版本、日志或文章入口附在原条目下。模拟器通过不等于开发板实测。仓库持续集成由 [验证与发布](../verification-release/README.md) 跟踪。
