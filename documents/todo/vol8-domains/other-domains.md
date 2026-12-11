# 其他子域：续写、候选内容与占位页

这里管卷八的 ETL、语言语义、网络和候选子域。[第三方库选型稿](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/documents/todo/vol7-engineering/lib-selection.md)仍是库选型的讨论处，本页只记录卷八是否接收和接收后要交什么。旧规划的出处是 Git 历史中的 `0764b2c9:todo/000-legacy-session.md`。

## 延续已有内容

- [ ] 复核 ETL 的[固定容量向量、队列和对象池三个示例](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/examples/chapter08/10_etl/README.md)。记录库版本、工具链、构建命令和输出，各示例都交可重跑的结果。若有依赖或溢出处理差异，给出对应测试及现象。
- [ ] 等[第三方库选型](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/documents/todo/vol7-engineering/lib-selection.md#待定事项)确认 ETL 归卷八后，用三个示例写一篇新文，接到卷八嵌入式导航。正文说清为什么选固定容量、容量不足时相应接口怎么处理。附选型决定、正文、源码和复跑记录。旧文章已删，不能用旧文章当作新文的验证依据。
- [ ] 给[语言语义深入](../../vol8-domains/cpp-deep-dives/index.md)的值类别与对象生命周期拟定读者入口和专题顺序。它是六月规划里排在前面的后续系列，以已经上线的 6 篇[指针语义](../../vol8-domains/cpp-deep-dives/pointer-semantics/index.md)为起点，列明重复处、每篇的示例和适用的 C++ 标准版本。
- [ ] 按已审顺序交语义系列首篇，写清值类别和对象生命周期各自回答什么问题。正文附带标准版本的编译或运行证据。后续各篇按已审目录另列到本主题，逐篇附证据，不能用一个勾选代表整组。

## 决定是否扩展

- [ ] 决定网络阶段 B 做不做。对照现有[网络编程 5 篇](../../vol8-domains/networking/index.md)和[迷你 Reactor 配套工程](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/lab0-mini-reactor/CMakeLists.txt)，把六月提出的 14 篇与三个实战分为已有、重复、候选。记录是否纳入，获批再列第一批文章和可重跑的实战。系统编程的接口复核在[系统编程清单](systems-programming.md)。
- [ ] 决定[数据存储](../../vol8-domains/data-storage/index.md)占位页去留。六月稿的序列化与持久化共 15 篇，当前未纳入。记录保留占位、调整入口或纳入及其理由。若改入口，给出旧地址的去向。
- [ ] 决定[算法](../../vol8-domains/algorithms/index.md)占位页去留。比对[现有 mini STL 5 篇](../../vol8-domains/data-structure/index.md)和六月稿提出的六个工程数据结构主题，包括小缓冲优化、侵入式容器和环形缓冲。记录是否合并、保留占位或纳入和理由，别把其他项目的模式专题移到本页跟踪。
- [ ] 审嵌入式 GUI 的 LVGL C++ 封装候选（挂起）。记录是否做本卷内容。桌面模拟、将来的板端演示和暂不跑板是不同选项，任何一种都需要单列目标和环境。F407 迁移示例不以 LVGL 为前提。
- [ ] 审桌面 GUI 候选（挂起）。记录 Dear ImGui、备选 Nana 或继续只保留 visor 导读三种处置中的选择及理由。现有导读的固定版本链接由[卷内导航](navigation-evidence.md)负责。
- [ ] 分别记录科学计算、计算机视觉、语言互操作的去向（挂起）。在选型稿审过后，写清 Eigen、OpenCV、语言互操作所选库和稿内提到的 ggml 对照内容各由哪卷或哪座仓接。若不在本轮，记录延后或外部归属。不因为候选存在就新建子域。ESP32 已排除，Qt 归 Tutorial_AwesomeQt。
