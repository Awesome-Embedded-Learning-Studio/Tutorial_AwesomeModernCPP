# CppTUI：连载示例和四个成品

前九站保留了[连载][series]写到各章末尾的工程。想直接试用四个成品，您可以从第十站开始。文章里为了单独观察一种行为，往往只接了几个按键，请以相应文章里的说明为准。

| 内容 | 连载篇号 | 工程目录 |
| --- | --- | --- |
| 终端、光标与第一行状态 | 01–07 | [ch01-terminal][terminal] |
| 字节、字素与中文排版 | 08–12 | [ch02-text][text] |
| 画布和差量渲染 | 13–17 | [ch03-canvas][canvas] |
| 终端会话与事件循环 | 18–23 | [ch04-events][events] |
| TinyScope：通道和波形 | 24–28 | [ch05-scope][scope] |
| TinyCounter：控件与布局 | 29–36 | [ch06-widgets][widgets] |
| TinyBoard：表单与窗口 | 37–43 | [ch07-board][board] |
| TinyMonitor：动态仪表盘 | 44–50 | [ch08-monitor][monitor] |
| 框架复用与构建任务查看器 | 51–56 | [ch09-integration][integration] |
| 四个成品程序 | — | [ch10-showcase][showcase] |

十站都是独立的 CMake 工程。您可以任选一站，用 `run` 启动示例，用 `check` 构建并运行测试，不用先编译前几站。

## 试跑波形示例

请您先按[项目导读][series]的“实验环境”一节准备好开发环境，再进入本说明所在的 `cpptui` 目录。每组命令请在同一个终端里执行，这样后面的命令就能用 `$build` 找到刚建好的临时目录。

```bash
build=$(mktemp -d /tmp/cpptui-canvas-XXXXXX)
cmake -S ch03-canvas -B "$build"
cmake --build "$build" --target run
cmake --build "$build" --target check
```

执行 `run` 后，您会看到一帧波形，`MOSI 发送` 旁写着“通道已关闭”。执行 `check` 后，请确认 `status.line`、`text.width` 和 `tui.preview` 都显示 `Passed`。

## 运行同一章里较早的示例

中途换过的主程序放在该站的 `examples/` 目录里。连载加了几篇讨论界面设计的文章，原有的构建目标没改名。比如[第 14 篇「让终端画出整张画布」](../../../../documents/vol8-domains/gui-graphics/cpptui/03-canvas/14-full-frame.md)用的是 [lesson13.cpp](./ch03-canvas/examples/lesson13.cpp)。沿用刚才的构建目录，您可以单独构建并运行 `lesson13`：

```bash
cmake --build "$build" --target lesson13
"$build/lesson13"
```

您可以对比末行的两个数字。程序把同一幅画面完整地画了两遍，两次输出的字节数相同。

如果您想试别的示例，把波形示例命令里的 `ch03-canvas` 换成表中的工程目录名，从 `mktemp` 那行重新执行，让每站用自己的构建目录。

## 预览第十站的四个成品

您不用连接开发板，四个程序都使用模拟数据。在 `cpptui` 目录下构建第十站，四个可执行文件都会生成在构建目录的根目录。下面的命令会运行测试，再用 `--plain` 依次打印每个程序的一帧画面：

```bash
build=$(mktemp -d /tmp/cpptui-showcase-XXXXXX)
cmake -S ch10-showcase -B "$build"
cmake --build "$build" --parallel 2
cmake --build "$build" --target check
"$build/tinyscope" --plain
"$build/tinycounter" --plain
"$build/tinyboard" --plain
"$build/tinymonitor" --plain
```

如果您想操作其中一个程序，建议把终端调到至少 88 列、26 行，再运行下表中的命令。按 `Ctrl+C` 退出。第十站的 `cmake --build "$build" --target run` 默认启动逻辑分析仪 `tinyscope`。

| 交互命令 | 可以试的操作 |
| --- | --- |
| `"$build/tinyscope"` | 在逻辑分析仪里拖动分隔条，按空格开关通道 |
| `"$build/tinycounter"` | 按回车让计数器加一，按 Tab 再按回车清零 |
| `"$build/tinyboard"` | 在开发板配置器里改项目名，应用配置后拖动记录窗口 |
| `"$build/tinymonitor"` | 在仪表盘里切换通道、暂停曲线或改变时间窗 |

## 检查自己的构建任务查看器

第九站提供了构建任务的模拟数据和检查程序 `tasks_test`，您可以自己在 `ch09-integration` 里写 `viewer.hpp`。如果还没有这个文件，`check` 会把 `graduation.viewer` 标为 `Skipped`，其余测试仍会运行。写好后，请您在 `cpptui` 目录里单独构建并运行检查程序：

```bash
build=$(mktemp -d /tmp/cpptui-viewer-XXXXXX)
cmake -S ch09-integration -B "$build"
cmake --build "$build" --target tasks_test
"$build/tasks_test"
echo $?
```

您看到的最后一个数字是 `tasks_test` 的退出码。返回 `0` 表示验收通过。如果编译时还没有 `viewer.hpp`，程序只会显示模拟数据和实现提示，然后返回 `77`。

[series]: ../../../../documents/vol8-domains/gui-graphics/cpptui/index.md
[terminal]: ./ch01-terminal/
[text]: ./ch02-text/
[canvas]: ./ch03-canvas/
[events]: ./ch04-events/
[scope]: ./ch05-scope/
[widgets]: ./ch06-widgets/
[board]: ./ch07-board/
[monitor]: ./ch08-monitor/
[integration]: ./ch09-integration/
[showcase]: ./ch10-showcase/
