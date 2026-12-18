---
title: "Time to get to work, Season One · Handling configuration files"
description: "Why values that change in a program should move out of the code: a changed value no longer needs a recompile, one codebase can serve several configurations, and secrets stay out of the repository. Get to know the two common configuration formats YAML and JSON, read a greet.yaml from the top down, and later bring yaml-cpp into the project to read and write configuration"
chapter: 7
order: 0
tags:
  - host
  - cpp-modern
  - intermediate
sidebar_order: 70
translation:
  source: documents/vol7-engineering/practical01-bootstrap-with-config-file/index.md
  source_hash: 991b1943b433bce8eacb3ba38af396b69738121de363aa226b44378072f4ddd3
  translated_at: '2026-12-18T08:40:00+00:00'
  engine: deepseek-flash
  token_count: 494
---

# Time to get to work, Season One · Handling configuration files

Theory holds. Now the work starts.

We've covered most of the methods — dragon-slaying arts, if they deserve the name. Knowing things isn't enough, is it? You have to put in hard work too. From here on, we take the builds, dependencies, and tests we've learned and apply them to a project with real dependencies.

This topic answers one question: how do you move the values that change in a program out of the code. The first article explains why configuration files appeared, gets you familiar with common formats, and reads a YAML file all the way down. As planned, the next three articles bring yaml-cpp into the project, read configuration, map it onto your own struct, and write it back.

<ChapterNav variant="sub">
  <ChapterLink href="01-what-belongs-in-config">What configuration files are for</ChapterLink>
  <ChapterLink href="02-read-config-with-yaml-cpp">Reading it in: reading configuration with yaml-cpp</ChapterLink>
  <ChapterLink href="03-struct-mapping">Mapping onto your own struct</ChapterLink>
  <ChapterLink href="04-write-back">Writing it back</ChapterLink>
</ChapterNav>
