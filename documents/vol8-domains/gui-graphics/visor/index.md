---
title: "visor 跟跑导读"
description: "导读页：从零搭 GUI 框架的跟跑教程在姊妹仓库 visor，这里交代它是什么、做到哪了、要什么底子、怎么跑起来、从哪一章读起"
platform: host
tags:
  - cpp-modern
  - host
  - intermediate
---

# visor 跟跑导读

> 状态：导读已就位，跟跑正文在姊妹仓库 visor。这一页只给路线，您读完就知道它是什么、适不适合您、怎么跑起来、从哪一章读起。

## 这里讲什么

GUI 框架每一轮在您手上干的活是三样：事件进来，状态跟着变，再把变了的部分画成像素。visor 的 README 把它写成一句话，“事件进，状态变，像素出”。您马上会在教程里反复见到这三步。这条线想讲明白的，就是它们各自怎么用现代 C++ 写出来，以及为什么要这样分层。

如果您想直接拿一个成熟的 GUI 库来用，请去姊妹仓库 Tutorial_AwesomeQt，那边讲怎么用，这条线讲怎么造。跟跑的正文不在 TAMCPP（也就是咱们这个站）里重写，它在 visor 仓库自带的 44 章中文跟跑教程里。

## visor 是什么

[visor](https://github.com/Awesome-Embedded-Learning-Studio/visor) 是一个取模工具加一个跨宿主的 GUI 框架。取模工具把汉字和图片转成点阵数组。框架用 C++23 写，禁异常、禁 RTTI（运行期类型信息）。框架里有一份代码，教程把它叫核心，它不依赖任何第三方库。咱们说的跨宿主，就是同一个核心按构建配置能跑在四类环境里，代码跑到哪类都不变。核心外面的一层叫宿主，它负责把像素送上屏，把输入事件送进核心。四类环境里的前两类是裸机单片机，一块接单色 OLED，一块接 SPI（单片机跟外设之间传数据的一种总线）彩屏。后两类是 Cinux 和普通的桌面宿主，Cinux 也就是工作室另一个从零手搓的 x86-64 教学操作系统。核心和宿主两个叫法，您在教程里会反复见到。

visor 是一个从零教学工程，不 fork 现成仓库当起点，正文写的就是框架从零搭起来的过程本身。它面向想亲眼看一个跨宿主 GUI 框架怎么搭起来的读者。您要是只想要一个能用的库，README 自己就说了，成熟方案更多，visor 的价值在每一层为什么这样设计。工程按批次推进，每一批要等测试全部通过才算完成。

## 现在能跑到哪

截至 2026-12-04，visor 要跑到的四类环境是两类单片机、Cinux 和桌面，进度并不一样，下面咱们按桌面、Cinux、单片机的顺序看。离屏宿主不算在这四类里，它是 PC 上验证用的替身，不往真屏幕上画，把像素导出成 PBM（一种最简的位图文件格式）图片。从事件进、状态变到像素出，完整的一轮管线已经在这个替身上走通了。

- 桌面上有 X11 和 Wayland 两个窗口宿主，X11 宿主 `X11WindowHost` 和 Wayland 宿主都已经做出来，能把窗口开在桌面上。
- Cinux 宿主在 visor 这一侧已经做完。帧展开（把画布上的像素展开成 Cinux 能收的格式）和事件翻译（把内核的输入事件翻成 visor 的事件），都已经在 PC 上验证过，接到内核上的适配层在 Cinux 仓库里另批推进，算在建。
- 单片机只做了纯逻辑的一半。SSD1306（一类 128x64 单色 OLED 屏的驱动芯片）的页布局转换已经实现，也就是把画布按行存放的像素，排成这块芯片显存按页存放的样子。I2C（也是单片机跟外设之间传数据的一种总线）传输与初始化时序还没有写，真实的 OLED 开发板和 SPI 彩屏开发板都还没有接上。

咱们把在建的部分也交代一下。README 的“正在路上的”一栏列着更多控件与布局、真实 OLED 与 SPI 彩屏开发板，以及 Cinux 宿主接内核的适配层。

## 需要什么底子

您会 C++ 基本语法，见过模板，就够读这套教程了。Concepts 和 CTAD（类模板实参推导，让编译器从构造参数推出模板参数）这类机制，教程作者用到的时候当场解释，不另设什么前置课程。命令行要会用，CMake 和 CTest 的命令在教程里都是逐条给出的普通写法。GUI 和嵌入式经验都不需要，第一章里连一行图形代码都还没有。手边要有一台 Linux 电脑，WSL 也行。要装哪几样软件，咱们放到下面“怎么开始”里一起说。

## 选读的深入篇目

下面这些不是入场条件。您读到 visor 里对应的地方，想看更深入的版本，再回来读。

- [位运算与求值顺序](../../../vol1-fundamentals/c_tutorials/03B-bitwise-and-evaluation.md)：visor 的单色画布一个比特就是一个像素，它第三章的位操作库 `BitRange`、`BitMask`、`Bitmap` 管的就是这一层。
- [std::variant：类型安全的联合体](../../../vol2-modern-features/ch04-type-safety/03-variant.md)：visor 里指针和键盘的按下、抬起、移动事件都用 `std::variant` 承载，想弄清 variant 的机制就来读。
- [constexpr 与编译期计算](../../../vol2-modern-features/ch02-constexpr/)：visor 把条带缓冲的字节预算写成 `static_assert`，缓冲的形状在编译期就由光栅 profile（画布尺寸与像素格式配成的一对）定下来。
- [CMake 基础](../../../vol7-engineering/chapter01-cmake-fundamentals/)：visor 教程里的 CMake 和 CTest 命令都是逐条给出的，您想弄懂每条命令背后在做什么，就来读。
- [嵌入式开发](../../embedded/)：visor 的 OLED 与 SPI 彩屏两个宿主最后要落在裸机单片机上，开发板那一半动工以后，外设的底子要在这边找。

## 怎么开始

运行目录是您 clone 下来的 `visor` 仓库根目录。动手之前，咱们把要装的软件过一遍。编译器要支持 C++23，比如 GCC。CMake 要 3.28 以上，再装上 Ninja。要编 X11 宿主，还得有 Xlib 开发库。configure 阶段（CMake 读工程、生成构建系统的那一步）要用 `python3`，版本 3.11 以上，只依赖标准库。clang-format、clang-tidy、Doxygen 您可装可不装，装了才多出格式检查、静态检查和 API 文档三个目标，不装也不影响 configure、构建与测试。ARM 交叉工具链您也可以不装，不过测试里有一道交叉编译的用例要找它，不装的话 ctest 的结果就到不了全部通过。

```bash
git clone https://github.com/Awesome-Embedded-Learning-Studio/visor.git
cd visor
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_CXX_COMPILER=g++
cmake --build build
ctest --test-dir build --output-on-failure
```

机器上没装桌面开发库的话，您把上面第三条命令换成下面这一行。`core-only` 这一档去掉了 X11 与 Wayland 两个宿主，其余照旧。

```bash
cmake -S . -B build -G Ninja -DVISOR_PROFILE=core-only
```

测试全部通过时，ctest 的汇总里会出现 `100% tests passed`，您看到这一行，构建这一步就算过去了。不过机器上一个 ARM 交叉工具链都没有时，测试里那道交叉编译的用例会因为找不到工具链而报失败，汇总里也就看不到 100%。这道用例优先找 `/opt/arm-gnu-toolchain` 下的 armv7 编译器，PATH 或系统里的 ARM 工具链兜底。

::: tip 把窗口弹到桌面上
X11 宿主编好以后，您在仓库根目录运行 `DISPLAY=:0 ./build/examples/x11_window`，窗口会直接弹在桌面上，README 的作者在 WSLg 下验证过，WSLg 是 WSL 里管开窗口的那一层。示例里还有会动的信号台 `examples/signal` 和贪吃蛇 `examples/snake`，两个都带 `--demo` 与 `--self-test`。`--self-test` 在离屏宿主上跑验证，不需要显示服务，没有桌面的机器上您也能跑，命令是 `./build/examples/signal --self-test` 和 `./build/examples/snake --self-test`。
:::

## 跟跑路线

教程要按顺序读，每一章的验收请您亲手跑一遍。验收里的红绿实验也做一遍，把断言改错，看测试转红，再复原。章节之间是依赖关系，第四章的画布用第三章的位操作库，第六章用第四章的位布局公式，第七章把前六章全部串起来。跳着读会缺上下文。

完整的 44 章从 [visor 跟跑教程的导览页](https://github.com/Awesome-Embedded-Learning-Studio/visor/blob/main/document/tutorials/README.md)进。下面咱们按内容分段，每段链到它的第一章。

- 第一章到第七章，从[起步与骨架](https://github.com/Awesome-Embedded-Learning-Studio/visor/blob/main/document/tutorials/01-skeleton.md)读起：从空仓库搭起构建与测试的骨架，写出单色画布和笔，再用一张宿主表（核心和外界之间只此一张的表）把两边隔开，最后在离屏宿主上画出第一张能拿参考图做像素差分的图。
- 第八章到第十二章，从[事件与时钟](https://github.com/Awesome-Embedded-Learning-Studio/visor/blob/main/document/tutorials/08-events-clock.md)读起：事件和时钟进了宿主表，核心有了第一棵控件树（把按钮这些控件按父子关系挂起来的树），按钮按下变色走通，焦点链让 Tab 键在控件之间挪动焦点、把键盘带进树，`run_dirty` 把取事件和重画串成完整的一轮，控件哪块变了就报上来，这一轮不用整幅重画，只重画变了的那几块。
- 第十三章到第十九章，从[取模工具 fontgen](https://github.com/Awesome-Embedded-Learning-Studio/visor/blob/main/document/tutorials/13-fontgen.md)读起：框架外的取模工具把 PBM 图片切成画布同款的点阵头文件，SSD1306 的页布局在这一段只做了纯逻辑部分，位图原语（画位图的基本绘制操作）、字形、文本测量和 `Label` 标签控件上了屏，BDF（一种点阵字体文件格式）的比例字模切进了生成的头文件。
- 第二十章到第二十五章，从[手势与按压归属](https://github.com/Awesome-Embedded-Learning-Studio/visor/blob/main/document/tutorials/20-gestures.md)读起：教程在这里定了指针按下去算哪个控件的、拖动时跟着谁走，排列盒和滑块让控件能排布、能拖拽，文本框让键盘能输入文字，Cinux 宿主在 visor 这一侧的部分做完了。单选组、下拉框、主题与圆角是这一段最后补上的几样。
- 第二十六章到第三十一章，从[X11 起步](https://github.com/Awesome-Embedded-Learning-Studio/visor/blob/main/document/tutorials/26-x11-start.md)读起：PC 上的窗口宿主开工，X11 宿主第一个把窗口开到真正的桌面上，示例从静态面板变成会动的信号台和贪吃蛇，颜色分成角色、墨水、像素三层，也就是控件只说自己要哪种用途的颜色，主题给出墨水，画布只存像素。
- 第三十二章到第四十四章，从[滚轮、修饰键与时间](https://github.com/Awesome-Embedded-Learning-Studio/visor/blob/main/document/tutorials/32-wheel-modifiers-time.md)读起：滚轮和双击这些输入细节补上了，下拉列表展开时能越过窗口边界，像素格式从单色扩到三档，多了 RGB565 和 XRGB8888 两种彩色格式，Wayland 宿主跟在 X11 之后做了出来。

## 相邻内容

- [手搓操作系统](../../operating-system/)：Cinux 是 visor 的四个宿主之一，visor 的位操作库 `BitRange`、`BitMask`、`Bitmap` 就是从 Cinux 移植过来的。
- [系统编程](../../systems-programming/)：窗口宿主要跟操作系统打交道，evdev（Linux 内核的输入事件接口）的翻译层只镜像内核事件的三个字段，`/dev/input` 的打开与 ioctl 留在宿主侧。那边 Linux 侧的文件 I/O 一章讲 open、read、write，终端和守护进程那几篇里用过 ioctl，您补系统调用的底子可以来这边。
- [Tutorial_AwesomeQt](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeQt)：工作室的另一个姊妹仓库，教您把成熟的 GUI 框架直接用起来，和 visor 讲的从零造正好互补。

## 许可

您要是打算把 visor 的代码拿去用，它的许可是 MIT。

## 现在还没有的内容

如果您是冲着 ImGui 或者 2D、3D 渲染点进来的，那这里现在还没有内容。旧的占位页曾把它们列在简介里，这一页不替它们做预告。
