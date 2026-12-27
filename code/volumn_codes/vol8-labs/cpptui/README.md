# CppTUI：课程增量、成品与 24 个动手关卡

这个目录里有三份东西，[CppTUI 课程](../../../../documents/vol8-domains/gui-graphics/cpptui/index.md)会用到其中两份：

- `course/`：每课的文件夹里只有新增和改动的文件。您可以从空目录跟着写，也可以用导出脚本还原任意一课结束时的工程。
- `checkpoints/`：24 个独立选做的练习关，每关配任务卡、练习和参考答案，跟不跟课都可以挑一关练。
- 四个成品程序（`tinyscope`、`tinycounter`、`tinyboard`、`tinymonitor`）：更完整的参考工程，课程里写的教学精简版是它们的裁剪，按键和功能不完全一样。

三份东西都不用复制到您的工程里。

## 环境要求

Linux 或 WSL。CMake 3.20 或更新，编译器和标准库需要支持 C++23。编译报错提到 C++23 支持时，先把 WSL 里的编译器升到新版本再继续。

## 构建四个成品

咱们先看成品长什么样。下面的命令都在本 README 所在目录执行，构建目录放进 /tmp，仓库保持干净：

```bash
build=$(mktemp -d /tmp/cpptui-build-XXXXXX)
cmake -B "$build" -S .
cmake --build "$build" --parallel 2
ctest --test-dir "$build" --output-on-failure
```

四个程序生成在构建目录根部。程序里的数据全是模拟的，不连任何开发板：

| 程序 | 是什么 |
| --- | --- |
| `"$build/tinycounter"` | 键盘计数器，按回车加一，按 Tab 再回车清零 |
| `"$build/tinyscope"` | 逻辑分析仪，拖动分隔条，空格开关通道 |
| `"$build/tinyboard"` | 开发板配置器，改项目名、应用配置、拖动记录窗口 |
| `"$build/tinymonitor"` | 动态仪表盘，切换通道、暂停曲线、改变时间窗 |

这几条命令要在同一个终端里执行，`$build` 变量才有效。重开终端的话，重新 mktemp 一个目录再构建一次。直接运行程序就进交互界面，按 `Ctrl+C` 退出，终端建议开到 88 列、26 行。只想看一眼画面就加 `--plain`，输出一帧就结束，不进交互，例如 `"$build/tinyboard" --plain`。

## 把关卡导出到您家目录

练习关要导出到您家目录里一个**还不存在**的文件夹，脚本拒绝覆盖已存在的路径：

```bash
cmake -DOUT="$HOME/cpptui-checkpoints" -P checkpoints/export.cmake
```

想先试一关，只导出第 1 关：

```bash
cmake -DSTEP=01 -DOUT="$HOME/cpptui-cp01" -P checkpoints/export.cmake
```

导出结果里每关一个文件夹，含任务卡 `TASK.md`、练习目录 `practice`、参考答案 `solution`，根目录的 `START.md` 列出全部关卡。全量导出还会把仓库里的 [checkpoints/index.html](checkpoints/index.html) 原样复制一份，放在 `START.md` 旁边，浏览器打开这份副本就能离线浏览全部关卡。用 `-DSTEP` 只导一关时不带这份 HTML。目的地别放在本仓库里，也别放进上面那个 /tmp 构建目录，临时目录清掉时练习文件会跟着丢。

## 从第 1 关走一遍

咱们从第 1 关开始，您走完就知道每关的节奏了。下面的路径按全量导出写，只导了单关就把 `cpptui-checkpoints` 换成 `cpptui-cp01`，其余命令不变。命令逐行复制执行，第一次的测试失败是预期内的，逐行跑才不会把后面的步骤拦掉：

```bash
cd "$HOME/cpptui-checkpoints/cp01-status/practice"
cmake -B build -S .
cmake --build build --parallel 2
ctest --test-dir build --output-on-failure
```

`lesson.run` 会失败，因为斜线左边印成了通道总数。请打开 `user/lesson/main.cpp`，搜索 `TODO CP01`，把下一行 `std::format` 的实参从 `total, visible` 改成 `visible, total`，保留两次 `status(…)` 调用。改完重新构建，跑同一组测试，再看画面：

```bash
cmake --build build --parallel 2
ctest --test-dir build --output-on-failure
./build/lesson --plain
```

测试通过，画面里有这样的两行：

```text
通道  3/4
通道  1/2
```

想对照参考答案，在关卡的 `solution` 目录单独构建，练习和答案不要共用构建目录：

```bash
cd ../solution
cmake -B build -S .
cmake --build build --parallel 2
ctest --test-dir build --output-on-failure
./build/lesson --plain
```

后面 23 关照各自文件夹里的 `TASK.md` 走就行。跳关不需要搬文件，改动留在本关目录里。

## 从 course 导出某一课的完整项目

`course/01` 到 `course/53` 每个文件夹只放当课的增量。`course/export.cmake` 会把第 1 课到您指定那一课的增量按顺序叠加，拼出那一课结束时的完整项目。输出目录必须是一个**还不存在**的路径，比如导出第 16 课：

```bash
cmake -DLESSON=16 -DOUT="$HOME/cpptui-lesson16" -P course/export.cmake
```

请在本说明所在的目录运行导出命令。第 1 到第 5 课在导出目录里用 `g++ -std=c++23 main.cpp -o tui` 编译，再执行 `./tui`。第 6 课起改用 CMake。以第 16 课为例：

```bash
cd "$HOME/cpptui-lesson16"
cmake -B build -S .
cmake --build build --parallel 2
ctest --test-dir build --output-on-failure
./build/tui
```

第 16 课的程序会直接印出一帧波形，`MOSI` 旁写着“通道已关闭”。到第 22 课咱们才给交互程序加上 `--plain` 预览选项。

第 53 课只提供毕业题的数据和验收程序，`viewer.hpp` 留给您自己写。还没写这个文件时，`tasks_test` 会显示模拟数据并返回 77。此前几课的 CTest 即使全过，也不代表毕业题完成了。
