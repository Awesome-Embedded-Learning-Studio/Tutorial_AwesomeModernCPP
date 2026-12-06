---
title: "干活了干活了第一季 · 配置文件处理"
description: "程序里会变的值为什么该搬到代码外面：改值不用重新编译，一份代码配多份配置，密钥不进仓库。认一认 YAML 与 JSON 两种常见的配置文件，拿一份 greet.yaml 从顶层往下读，再往后把 yaml-cpp 引进工程读写配置"
chapter: 7
order: 0
tags:
  - host
  - cpp-modern
  - intermediate
sidebar_order: 70
---

# 干活了干活了第一季 · 配置文件处理

理论成立，干活开始。

我们把方法，也就是屠龙术（如果配得上的话），讲解的差不多了。只会东西不可以对吧，还要狠狠干活才是。从这里起，咱们把学过的构建、依赖、测试拿到带真依赖的工程上用一遍，话题不占章号，目录里跟各章并列。这一话题回答一个问题：程序里会变的值怎么放到代码外面。头一篇讲配置文件为什么出现，带您认常见的格式，再拿一份 YAML 读到底。按规划，后面三篇把 yaml-cpp 引进工程，读配置、对上自己的结构体、写回去。

<ChapterNav variant="sub">
  <ChapterLink href="01-what-belongs-in-config">配置文件管什么</ChapterLink>
  <ChapterLink href="02-read-config-with-yaml-cpp">读进来：用 yaml-cpp 读配置</ChapterLink>
  <ChapterLink href="03-struct-mapping">对上自己的结构体</ChapterLink>
  <ChapterLink href="04-write-back">写回去</ChapterLink>
</ChapterNav>
