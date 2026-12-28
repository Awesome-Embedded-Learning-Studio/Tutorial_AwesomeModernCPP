---
title: "用户界面与图形"
description: "导读页：CppTUI 在终端字符格里搭界面框架，visor 在像素上搭跨宿主 GUI 框架，都从零构造，互不要求前置，按需选读"
platform: host
tags:
  - cpp-modern
  - host
  - intermediate
---

# 用户界面与图形

## 这里讲什么

您想让程序在终端里画出界面，还是想逐个控制屏幕上的像素？咱们从两种不同的画布出发，各自搭一个界面框架。

- [CppTUI](./cpptui/)：从空文件夹开始，用 C++23 把一行通道状态变成可交互的终端界面。课程正文在本站，配有九个单元的示例工程、四个成品和随课练习。
- [visor](./visor/)：在像素上搭跨宿主 GUI 框架，跟跑正文在姊妹仓库 visor 的 44 章中文教程里，导读交代它是什么、做到哪了、要什么底子、怎么跑起来、从哪一章读起。

## 想直接用成熟的 GUI 库

如果您要的是拿一个现成的 GUI 框架来用，请去姊妹仓库 [Tutorial_AwesomeQt](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeQt)，那边教怎么用。这边只讲从零造。

## 现在还没有的内容

冲着 ImGui 或者 2D、3D 渲染来的，这里现在还没有内容，这一页不替它们做预告。
