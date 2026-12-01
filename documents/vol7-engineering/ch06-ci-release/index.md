---
title: "CI/CD 与发布"
description: "第 6 章把第 5 章的本地检查搬上云端：《GitHub Actions 基础》为必读，workflow 的目录、触发、job 与步骤、secrets 都在这一篇，其余三篇按规划更新。"
chapter: 7
order: 0
tags:
  - host
  - cpp-modern
  - intermediate
  - 实战
sidebar_order: 60
---

# CI/CD 与发布

第 5 章的三样检查都在本地手动跑，hook 又只管装了它的人。这一章把检查搬上云端：提交推上去、PR 开出来，检查自动跟着跑，全员过的是同一套。头一篇[《GitHub Actions 基础》](01-github-actions-basics.md)已经就位，workflow 放哪、触发怎么写、job 与步骤怎么组织、敏感信息放哪，读完就能写出第一份 workflow。其余三篇按规划更新，方向是把 Sanitizer 与覆盖率接进 CI，再把构建好的站点发布出去。

<ChapterNav variant="sub">
  <ChapterLink href="01-github-actions-basics">GitHub Actions 基础</ChapterLink>
</ChapterNav>
