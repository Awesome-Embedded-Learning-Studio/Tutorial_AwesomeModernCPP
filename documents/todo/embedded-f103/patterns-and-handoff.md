# F103：模式专题和 ST-Forge 交接

[模式站](../../vol8-domains/embedded/f103/06-patterns/index.md)现有七篇是日志组件系列。本主题可单独做现状调查和互链，不必等 I2C 或 F407 交付。

## 模式站候选

- [ ] 决定对象池、侵入式容器、中断安全三个专题是否补写及顺序（挂起）。对每项指出哪一个教程示例需要它、能否独立复跑和不写的影响。列出做、延后或不做的决定及出处，与现有日志系列和卷八 ETL 的分工一并记录。
- [ ] 获批的专题按篇在本页补列后续交付。各篇给出用到它的实际示例、边界条件与复跑证据，区分桌面测试与模拟器或开发板观察。若本轮全不做，记下决定，不另开实施任务。

## 共用例程与读者入口

- [ ] 和 [ST-Forge](https://github.com/Awesome-Embedded-Learning-Studio/ST-Forge)核对点灯例程。附双方固定标签或提交、章节和对应文件，验证读者从 ST-Forge 的 C 和外设教学能进入 F103 的 HAL 之上应用路线，回链也能打开。双方不必等模板同步改动才开始核对。
- [ ] 用同样的方式核对 UART 例程。留两端入口、版本、前置、构建与测试命令、预期串口输出和已知限制。libestdx 是本路线的 C++ 驱动来源，不能写成 ST-Forge C 主课的前置依赖。
- [ ] 核对从 EmbedBox 学工具后到 [F103 起步站](../../vol8-domains/embedded/f103/00-env-setup/index.md)的入口，保留去 [ZerOS 连载](../../vol8-domains/embedded/zeros/index.md)跟写实时内核的去向。附实际链接与前置检查，说明没有开发板的读者从哪里启动 Renode。ZerOS 自身改稿和源码互链留在[卷八 ZerOS 清单](../vol8-domains/zeros.md)。
