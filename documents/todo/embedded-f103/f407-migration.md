# STM32：从 F103 迁移到 F407

[F103 迁移站](../../vol8-domains/embedded/f103/07-f103-to-f407/index.md)还在占位，[F407 区](../../vol8-domains/embedded/f407/index.md)只有首页。交付一个迁移示例，用 LED 和 UART 验证同一份应用层。不扩写 F4 全套教程。Discovery（STM32F407VGT6）和 Renode 的 `stm32f4_discovery` 是大纲候选，须验证后再定。

## 板型与配置

- [ ] 核对候选板型、芯片型号、Renode 板级配置、可用的 LED 引脚和 UART。交一份板卡资料与 Renode 版本、平台加载日志和外设支持对照。提议自制平台文件时，列出需要补的外设及验证成本。记录板型批准和实体板取得情况，未选择或未取得就写清楚。
- [ ] 对照 [F103 工具链](https://github.com/Awesome-Embedded-Learning-Studio/libestdx/blob/802684164def14b0bd901598d15797656c5125e0/cmake/arch/stm32f103c8t6.cmake)和[链接脚本](https://github.com/Awesome-Embedded-Learning-Studio/libestdx/blob/802684164def14b0bd901598d15797656c5125e0/cmake/arch/stm32f103c8t6.ld)，为获批目标准备 F407 工具链与链接配置。核对时钟树、引脚、浮点与编译器参数、HAL 初始化、启动代码和内存布局。以所选板资料、编译命令与链接映射为证据，不把草案里的频率或浮点选项当默认值。

## 复跑同一份应用

- [ ] 将 [libestdx LED 示例](https://github.com/Awesome-Embedded-Learning-Studio/libestdx/tree/802684164def14b0bd901598d15797656c5125e0/examples/03_led)迁到所选 F407 配置。在 Renode 校验同一应用的 LED 变化，留下 F103 与 F407 的构建命令、各自的模拟平台与观测输出。提交差异须能定位所有改动在板级配置，应用层用同一源文件或用差异记录证明内容相同。
- [ ] 将 [libestdx UART 示例](https://github.com/Awesome-Embedded-Learning-Studio/libestdx/tree/802684164def14b0bd901598d15797656c5125e0/examples/05_uart)用同一方式迁移。保存 F103 与 F407 的串口会话和共同检查项，附应用层未改的证据。Renode 能复跑就只标模拟器验证。如果做实体板实验，另附板型、接线、串口设置和原始输出，没有就明写未测。

## 迁移站两篇

- [ ] 写迁移清单。逐项说明板级设置为什么要换，指出 F103 和 F407 对应的配置文件及应用层不改的边界。附实际提交或文件差异。
- [ ] 写迁移复跑篇。读者能按版本复做 LED 和 UART，正文给出命令、预期输出、实跑日志以及[验证范围](verification.md)。更新两篇在迁移站的导航，给 F407 首页留明确入口。
