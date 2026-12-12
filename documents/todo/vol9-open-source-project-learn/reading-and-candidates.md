# 卷九：源码研读入口与后续选题

[回到卷九](README.md) · [卷九入口](../../vol9-open-source-project-learn/index.md) · [第三方库选型草稿](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/documents/todo/vol7-engineering/lib-selection.md)

## 研读入口

- [ ] 写一份通用的读法，用现有系列做例子。读者从公开接口找到调用方和测试，记录读的是哪个提交，再决定哪些设计能放进自己的小项目。
- [ ] 核对现有的完整教程和进阶指南入口。为初次阅读和已有模板、并发基础的读者各给一条起步路径，不要求所有旧系列增写同样的内容。
- [ ] 让入口页能到达读法和相应小节。刊出时复查新增链接和示例路径。英文缺口统一在[验证与发布](../verification-release/README.md)跟踪，等对应中文稳定再处理，不接手 nlohmann/json 的正文或镜像。

## 候选：没有通过选题审阅

- [ ] 小库候选等选型大纲审完，根据教学目标选一个最小样本。确认能用一篇研读笔记和一个可编译的例子讲清，再决定是否扩成系列。
- [ ] 等卷五对应章节和 Chromium 首批范围明确之后，再评估 Asio、Folly、moodycamel 等并发库。逐个写明读者能学到什么、需要哪一节作前置、准备复做哪一段，再决定是否另开清单。
