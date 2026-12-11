# 系统编程：盘点与重写

入口是[系统编程首页](../../vol8-domains/systems-programming/index.md)，示例在[系统编程配套代码](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/tree/main/code/volumn_codes/vol8/systems-programming)。原清单将逐篇审读标为进行中、验证到草稿层。现有实验不代表对应正文已经审过。

## 盘点现状与确定重写方式

- [ ] 逐篇盘点 Windows 侧 12 篇现有记录：文件 I/O 5、内存 2、进程 2、异步 I/O 2、控制台 1。从[示例中的环境探测](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8/systems-programming/windows/process/02-console-apc/00-env-probe/README.md)和[文件映射实验说明](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8/systems-programming/windows/file-io/02-file-mapping/README.md)开始。交一张逐篇表，标出已找到的 Windows 运行日志、系统与编译器版本、复跑命令，以及只有源码或无记录的示例。WSL 里运行 Linux 程序的记录另列，不能填入 Windows 一栏。
- [ ] 审[重写大纲](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/documents/todo/vol8-domains/outline.md)的系统编程部分，记录是重排篇目还是逐篇改写，以及采用 Linux 与 Windows 按主题对照、从 Linux 开始还是其他顺序。附批准记录和首批篇目。从 Windows 盘点表挑出需要补跑的示例。没有现成记录的主题仍可独立调查，不受改写顺序影响。

## 按主题审现有 41 篇

每批审完留一张逐篇记录表。表里写明正文改了什么、示例在哪儿，还要附环境、命令和原始输出。没有示例的篇目注明不适用，缺当前平台结果的注明待补，不能用另一平台的输出代替。核对适用的 `cpp_standard`、`prerequisites`、`related` 和跨平台链接。只给审过的正文摘掉 `current_status.variant: polishing`。中文改动稳定后，再按卷级[镜像约定](navigation-evidence.md#卷内检查与证据交接)交接英文镜像。

- [ ] 总纲与思维基石（3 篇）：审[总纲](../../vol8-domains/systems-programming/00-overview.md)、[资源生命周期与错误处理](../../vol8-domains/systems-programming/thinking/index.md)。批次记录附资源管理、错误码与重试示例的原始输出，确认导读能进入各自的系统专题。
- [ ] Linux 文件 I/O（6 篇）：审[文件读写、映射、页缓存、文件系统、锁与通知](../../vol8-domains/systems-programming/linux/file-io/index.md)。给读写、竞争和变更通知留下可复跑的输入及结果。
- [ ] Windows 文件 I/O（5 篇）：审[Win32 文件读写、映射、异常、枚举与锁](../../vol8-domains/systems-programming/windows/file-io/index.md)。给映射、共享访问或锁冲突示例附 Windows 日志和运行参数。
- [ ] Linux 内存（4 篇）：审[进程地址空间、映射、共享内存与大页](../../vol8-domains/systems-programming/linux/memory/index.md)。运行记录包含页大小和映射参数，区分只编译与实际分配成功的情况。
- [ ] Windows 内存（2 篇）：审[虚拟内存与共享内存](../../vol8-domains/systems-programming/windows/memory/index.md)。给分配和进程间共享的例子留下 Windows 环境和观测结果。
- [ ] Linux 进程与信号（5 篇）：审[进程创建、守护进程、进程通信与信号](../../vol8-domains/systems-programming/linux/process/index.md)。可复用[基础信号七组实验存档](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8/systems-programming/linux/process/04-signal-basic/README.md)，核对环境及日志对应段。
- [ ] Windows 进程（2 篇）：审[进程创建和控制台事件](../../vol8-domains/systems-programming/windows/process/index.md)，留下创建、退出或控制台事件的复跑记录，注明是否依赖特定启动方式。
- [ ] Linux 多路复用（3 篇）：审[多路复用与异步接口](../../vol8-domains/systems-programming/linux/io-multiplexing/index.md)，给复跑记录带上内核及接口前置，核对[网络编程 epoll 篇](../../vol8-domains/networking/02-epoll-io-multiplexing.md)的跳转。
- [ ] Windows 异步 I/O（2 篇）：审 [Overlapped 与 IOCP](../../vol8-domains/systems-programming/windows/async-io/index.md)。附提交请求与收到完成事件的实跑记录，注明触发条件。
- [ ] Linux 终端（2 篇）：审[终端模式与伪终端录制](../../vol8-domains/systems-programming/linux/terminal/index.md)，把终端、启动方式和捕获到的输入输出对应起来。
- [ ] Windows 控制台（1 篇）：审[控制台 API](../../vol8-domains/systems-programming/windows/console/01-console-api.md)，每种验证过的终端写明启动方式与观察结果。
- [ ] Linux 时间（3 篇）：审[时钟、日历和定时器](../../vol8-domains/systems-programming/linux/time/index.md)。输出带单位，注明时区、时钟或定时参数里会改变结果的那部分。
- [ ] 跨平台专题（3 篇）：审[跨平台异步 I/O、抽象层与 SysKit](../../vol8-domains/systems-programming/cross-platform/index.md)。核对各平台的构建入口、共同接口与不同表现。如果只在一侧跑过，稿件和审读表都明写。

## Windows 候补

- [ ] 审安全描述符与访问控制列表（ACL）、注册表两篇候补的去留。记录是否纳入和原因。若批准，分别列受众、操作权限、可重跑示例和 Windows 验收方法。这两篇不计入现有 41 篇。
