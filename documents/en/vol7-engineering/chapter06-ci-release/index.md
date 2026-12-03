---
title: "CI/CD and Release"
description: "Chapter 6 moves Chapter 5's local checks into the cloud: GitHub Actions Basics is required reading — where workflows live, how triggers are written, jobs and steps, and secrets are all in that piece; the case study, version management and release, and the documentation site quality loop are three advanced follow-ups. All four are in place."
chapter: 7
order: 0
tags:
  - host
  - cpp-modern
  - intermediate
  - 实战
sidebar_order: 60
translation:
  source: documents/vol7-engineering/chapter06-ci-release/index.md
  source_hash: 340b12f037cadb9b55c1d4324e94bb350ae6228ff6d48977b26639cd29d0fd7a
  translated_at: '2026-12-03T16:19:54Z'
  engine: deepseek-flash
  token_count: 279
current_status:
  title: Polishing in progress
  detail: This is an early LLM-written draft, published to gather feedback
  variant: polishing
---

# CI/CD and Release

Chapter 5's three checks all run by hand locally, and the hook only covers the people who installed it. This chapter moves the checks into the cloud: push a commit, open a PR, and the checks run along automatically, so everyone goes through the same set. The first piece, [GitHub Actions Basics](01-github-actions-basics.md), sets up the skeleton — where a workflow goes, how to write a trigger, how to organize jobs and steps, where to keep secrets — and by the time you finish it you can write your first workflow. The second, [This Repo's Workflow as a Case Study](02-workflow-case-study.md), walks us through the repository's own three heavyweight files, to see the design judgment behind the paths filters, the multi-environment build matrix, and the three-stage dependency chain. The third, [Version Management and Release](03-versioning-and-release.md), covers continuous deployment and versioned releases after merging into main. The last, [Documentation Site Quality Loop](04-doc-quality-loop.md), closes the loop: the checks a submission goes through from PR to release are all strung into one complete route in there.

<ChapterNav variant="sub">
  <ChapterLink href="01-github-actions-basics">GitHub Actions Basics</ChapterLink>
  <ChapterLink href="02-workflow-case-study">This Repo's Workflow as a Case Study</ChapterLink>
  <ChapterLink href="03-versioning-and-release">Version Management and Release</ChapterLink>
  <ChapterLink href="04-doc-quality-loop">Documentation Site Quality Loop</ChapterLink>
</ChapterNav>
