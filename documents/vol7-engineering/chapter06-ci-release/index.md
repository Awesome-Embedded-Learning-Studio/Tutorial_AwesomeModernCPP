---
title: "CI/CD 与发布"
description: "第 6 章把第 5 章的本地检查搬上云端：《GitHub Actions 基础》为必读，workflow 的目录、触发、job 与步骤、secrets 都在这一篇；案例精读、版本管理与发布、文档站点质量环三篇进阶，四篇全部就位。"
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

第 5 章的三样检查都在本地手动跑，hook 又只管装了它的人。这一章把检查搬上云端：提交推上去、PR 开出来，检查自动跟着跑，全员过的是同一套。头一篇[《GitHub Actions 基础》](01-github-actions-basics.md)立骨架，workflow 放哪、触发怎么写、job 与步骤怎么组织、敏感信息放哪，读完就能写出第一份 workflow。第二篇[《以本仓库的 workflow 为案例》](02-workflow-case-study.md)带咱们精读仓库自己的三份重头文件，看 paths 过滤、多环境构建线与三段依赖链背后的设计判断。第三篇[《版本管理与发布》](03-versioning-and-release.md)讲合入 main 之后的持续发布与版本化发布。末一篇[《文档站点质量环》](04-doc-quality-loop.md)收环：一篇投稿从 PR 到发布要过的检查，都在里面串成了完整的路线。

<ChapterNav variant="sub">
  <ChapterLink href="01-github-actions-basics">GitHub Actions 基础</ChapterLink>
  <ChapterLink href="02-workflow-case-study">以本仓库的 workflow 为案例</ChapterLink>
  <ChapterLink href="03-versioning-and-release">版本管理与发布</ChapterLink>
  <ChapterLink href="04-doc-quality-loop">文档站点质量环</ChapterLink>
</ChapterNav>
