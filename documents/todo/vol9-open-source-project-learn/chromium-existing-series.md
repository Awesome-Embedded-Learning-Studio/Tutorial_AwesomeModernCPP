# 卷九：Chromium 现有系列与参考版本

[回到卷九](README.md) · [Chromium 研读大纲](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/documents/todo/vol9-open-source-project-learn/outline.md)

**状态：未开始。** 核对资料和代码不依赖新主线。读者已经能从四个系列的首页找到完整教程和进阶指南，示例的实跑记录还要逐个核对。

- [ ] 核对 [OnceCallback](../../vol9-open-source-project-learn/chrome/01_once_callback/index.md) 使用的接口、关键路径和源码片段。给能对上的源码补固定提交链接，记录与本站教学实现的差异。
- [ ] 核对 [WeakPtr](../../vol9-open-source-project-learn/chrome/02_weak_ptr/index.md) 的引用版本和示例入口。查清卷八指针语义和本系列各讲哪一段，缺链接就补，避免两处重复解释实现。
- [ ] 核对 [flat_map](../../vol9-open-source-project-learn/chrome/03_flat_map/index.md) 文章里的 `flat_tree` 引用，按同一参考版本检查源码位置和相关测试。
- [ ] 核对 [NoDestructor](../../vol9-open-source-project-learn/chrome/04_no_destructor/index.md) 文章里的源码与测试入口，检查读者能否从首页找到精简实现和使用边界。
- [ ] 给能核实的系列补 Chromium 提交号。历史版本无法确定时，标明原始版本未核实，另附本次复核用的提交。不要猜里程碑版本，也不要把 `main` 当作精确出处。
- [ ] 核对 [OnceCallback 测试和性能篇](../../vol9-open-source-project-learn/chrome/01_once_callback/full/01-6-once-callback-testing-and-perf.md)与[现有测试](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol9/chrome_design/test/test_once_callback.cpp)的对应关系。比较前记录构建配置、输入和计时方法，数据拿不到就注明，测试通过也不等于性能已复核。

## 怎么验收

读者能从四个系列的入口找到本站例子和上游源码。已核过的引用能打开到同一提交，尚未核清的版本有标记。OnceCallback 的实跑记录单独附在对应条目上。
