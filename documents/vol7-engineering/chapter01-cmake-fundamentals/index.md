---
title: "CMake 基础"
description: "CMake 的定位、两段式流水线、target 心智模型、find_package 与 C++ 标准、CMakePresets——从照抄到看懂"
chapter: 7
order: 0
tags:
  - host
  - cpp-modern
  - intermediate
  - CMake
sidebar_order: 10
---

# CMake 基础

我本来想了想，是不计划讲最简单的CMake的，但是后来发现这是不可能的。

C++不管如何，已经成为了事实上的C++构建系统标准，大家基本上五花八门的程序和项目，基本都是使用 CMake 来组织自己的项目，所以，为了可以继续下去我们的讲解，我认为掌握最基本最基本的CMake势在必得。总结了一下这五篇是不错的。

> PS: preset 笔者不喜欢用，因为堆一个文件在根上把工程结构搞得很复杂。

<ChapterNav variant="sub">
  <ChapterLink href="01-what-is-cmake">CMake 是什么——构建系统生成器的两段式流水线</ChapterLink>
  <ChapterLink href="02-target-and-usage-requirements">Target 心智模型——把 target 当对象，PUBLIC/PRIVATE/INTERFACE 是使用需求</ChapterLink>
  <ChapterLink href="03-find-package-and-cxx-standard">依赖与 C++ 标准——find_package 和 cxx_std_NN 的现代写法</ChapterLink>
  <ChapterLink href="04-cmake-presets">CMakePresets.json——从 cmake -D 老式到 --preset 可复现</ChapterLink>
  <ChapterLink href="05-modern-project-structure">Modern CMake 项目结构：目录怎么摆，CMakeLists 怎么分</ChapterLink>
</ChapterNav>
