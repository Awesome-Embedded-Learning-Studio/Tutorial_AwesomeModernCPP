# 卷九：Chromium 任务调度研读候选

[回到卷九](README.md) · [待审大纲](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/documents/todo/vol9-open-source-project-learn/outline.md) · [Chromium 的线程与任务文档](https://chromium.googlesource.com/chromium/src/+/6f690bb325622a76b3d8d726483a195075a911c9/docs/threading_and_tasks.md)

**状态：挂起，主线待审。** 如果选 TaskRunner，我们就从任务如何交给执行者开始读，再看任务执行序列（sequence）。上面的参考文档用于预读，正式研读的源码版本还没定。

## 首批范围

- [ ] 确认下一条主线是否选 TaskRunner，确定首批读到接口、测试还是实现，是否同时交付动手练习。
- [ ] 从一个 `PostTask` 调用点出发，列出找到的接口、实现入口和测试的路径，记下使用的 Chromium 提交。指出测试的哪项断言能解释接口约定，并注明是只读了源码，还是实际跑过测试。
- [ ] 对照卷五并发主线，写清读者需要先懂的线程、队列和同步基础。卷五的内容未就绪时可以做文档和接口走读，不把后续的调度内部研读写成已开工。
- [ ] 若首批含动手练习，做一个独立可编译的最小示例，只覆盖选定的投递或执行顺序问题。提供构建命令、一个可判定的测试和预期输出，同时注明它省略了 Chromium 的哪些条件。

## 后续范围

- [ ] 首批验收后再决定要不要读 SequenceManager。若继续，选一条有测试可追的路径，并写清它跟首批案例的关系。
- [ ] 再决定是否加入 MessagePump 和平台层。跨平台行为只写已核实的版本和环境，不把不同平台的实现混成一个。

首批只用一个调用路径说明一件事。卷十的导读可当入口，源码细节和配套实现仍在卷九。
