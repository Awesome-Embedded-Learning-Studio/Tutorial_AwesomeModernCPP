---
title: "Dependencies and Package Management"
description: "How other people's libraries get into your project: what each way in looks like, how to use FetchContent and CPM, how to set up vcpkg and Conan, and how to choose among them"
chapter: 7
order: 0
tags:
  - host
  - cpp-modern
  - intermediate
  - CMake
sidebar_order: 20
translation:
  source: documents/vol7-engineering/chapter02-dependencies/index.md
  source_hash: c9e33c7166cd5d47f4c49d2a41dba710c02dafcfc9c75e4b8c69ebecaa39c586
  translated_at: '2026-12-03T16:13:09+00:00'
  engine: deepseek-flash
  token_count: 160
---

# Dependencies and Package Management

Chapter 1 got our own code under control. This chapter is about other people's libraries: where they come from, what version they are, and who makes sure the headers and binaries work together. The first article lays out the map of the four routes into your project, gives each one its place, and shows you the real thing wherever there's something to show. The later articles follow the plan and work through the routes one at a time: we pull libraries in with FetchContent and CPM.cmake, set up vcpkg and Conan, and settle which route to take.

<ChapterNav variant="sub">
  <ChapterLink href="01-package-landscape">The package management landscape</ChapterLink>
  <ChapterLink href="02-fetchcontent-and-cpm">FetchContent and CPM.cmake</ChapterLink>
</ChapterNav>
