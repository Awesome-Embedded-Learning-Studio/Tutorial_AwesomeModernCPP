# 卷内导航和验证证据

从[卷八首页](../../vol8-domains/index.md)查读者看得见的入口。本页只跟踪卷级导航和证据交接，各主题的实作和审读结果留在原清单。

## 子域入口与姊妹仓库

- [ ] 审[卷八重写大纲](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/documents/todo/vol8-domains/outline.md)的子域处置表，留下逐域决定与出处。汇总[系统编程重写](systems-programming.md)及[候选内容](other-domains.md)的决定时只引用原条目。项目入口分别指向 [STM32 实践](../embedded-f103/README.md)和 [TinyInferCpp](../tiny-infer/README.md)，不在这里重列项目任务。
- [ ] 核对卷首页和嵌入式、AI、系统编程的入口。让读者找得到各项目或专业方向，核对卷七交叉编译、链接器前置能否跳转。尚未写的前置只标状态，不造地址。完成时附导航差异与实际点开的路径。
- [ ] 核对并补齐[操作系统导读](../../vol8-domains/operating-system/index.md)到 Cinux-Book 的交接。记录对方标签或固定提交、入门章节、所需工具、文件映射、重跑命令、预期结果及限制。检查读者按给出的版本能打开代码和正文。
- [ ] 核对并补齐 [visor 导读](../../vol8-domains/gui-graphics/visor/index.md)到姊妹仓库的交接。给一个可跟跑入口、对应标签或固定提交、构建与测试命令、预期结果、缺依赖时的限制。[原入口](../../vol8-domains/gui-graphics/index.md)现在供 CppTUI 和 visor 共用。ST-Forge 的项目互链和 ZerOS 的逐篇互链分别在 [STM32 实践](../embedded-f103/README.md)和 [ZerOS 清单](zeros.md)跟踪。

## 卷内检查与证据交接

- [ ] 用本卷改动跑[元数据检查](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/scripts/validate_frontmatter.py)、[链接检查](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/scripts/check_links.py)和[正文质量检查](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/scripts/check_quality.py)，记录所用命令、目标范围、退出状态和报告地址。确认改动没有断链或新增错误。已有失败另记位置和原因，不报全绿。
- [ ] 核对本卷中文和[英文镜像](../../en/vol8-domains/index.md)的对应关系。记录改过的路径及新增或更名导致的缺口，按中文内容稳定后再做英文更新的年度范围，把该同步的条目交给[验证与发布](../verification-release/README.md)的镜像工作。没有做过的同步不标完成。
- [ ] 汇总本卷供[验证与发布](../verification-release/README.md)引用的记录。对桌面、模拟器、开发板分别附主题证据地址、版本和还能复跑的命令，标出缺口及其归属。只记录引用和交接结果，不在这里复制跨卷环境盘点、持续集成或发布工作。引用项目报告时用项目原地址，不另维护一份通过状态。
