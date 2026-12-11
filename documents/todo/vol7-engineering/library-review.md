# 第三方库选型审阅

本页收待用户审阅的跨卷选型与转交。库的规模、维护状态和调研办法留在[选型大纲](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/documents/todo/vol7-engineering/lib-selection.md)。调查完成只表示有材料可审。卷七 spdlog 归[日志清单](practices.md#日志)，通用包规范的复查归[依赖与包管理所在清单](chapters.md#补写与旧稿取舍)。

- [x] 2026-11-26 的选型调查已收尾。[原调研验收记录](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/documents/todo/vol7-engineering/lib-selection.md#acceptance)有规模重计、OpenCV 官方材料和源码、LVGL 需求与 Cortex-M3/M4 的 Eigen 编译记录。这里保留当时的完成证据，不把它当作目前已复测或已批准选型。
- [ ] 请用户审阅[待定事项](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/documents/todo/vol7-engineering/lib-selection.md#待定事项)，逐项记下决定、延后或不做的理由。审阅包含优先候选、桌面 GUI、语言互操作、LVGL 开发环境和现有嵌入式 GUI 路线、卷八领域划分、Eigen 在卷四的位置、小库在卷九的安排、这轮优先级。Eigen、ggml、OpenCV、Dear ImGui、LVGL 的候选顺序与归卷仍待定。
- [ ] 审完后，由对应各卷的维护者接收已批准的条目，记录实际接收位置，再更新选型大纲的状态。旧 `todo/013` 等路径只作历史线索，不恢复旧索引，也不在卷七另开卷四、卷八或卷九的执行任务。卷九 nlohmann/json 由 S.Tian 负责，相关内容只链接，不接手或调整现有安排。
- [ ] 转交时附上仍需核实的材料边界，例如 OpenCV DNN 引擎枚举须按写作时采用的版本核，LVGL 的板端候选须查具体型号的数据手册。只有对应选题获准后才由负责的卷验收，不把这些核查写成卷七承诺。
