---
title: "CMake Fundamentals"
description: "Where CMake fits, the two-stage pipeline, the target mental model, find_package and the C++ standard, and CMakePresets — from copy-pasting to actually understanding"
chapter: 7
order: 0
tags:
  - host
  - cpp-modern
  - intermediate
  - CMake
sidebar_order: 10
translation:
  source: documents/vol7-engineering/chapter01-cmake-fundamentals/index.md
  source_hash: 9636355dfcadabfa84fcc1bc9ef8dc44877a104bd0aa7bce4c0e04fa68c9e667
  translated_at: '2026-12-29T06:42:49+00:00'
  engine: anthropic
  token_count: 306
---

# CMake Fundamentals

I originally planned to skip the CMake basics. Then I realised there was no getting around them.

Like it or not, CMake has become the de facto standard for C++ builds. People use it to organise just about every kind of C++ project you can think of. To follow along with the rest of this volume, we'll need at least the bare essentials. I think these five articles cover them nicely.

> P.S. I don't much like using presets myself. One more file in the project root makes the layout feel cluttered to me.

<ChapterNav variant="sub">
  <ChapterLink href="01-what-is-cmake">What is CMake — the two-stage pipeline of a build system generator</ChapterLink>
  <ChapterLink href="02-target-and-usage-requirements">The target mental model — treat a target as an object, PUBLIC/PRIVATE/INTERFACE are usage requirements</ChapterLink>
  <ChapterLink href="03-find-package-and-cxx-standard">Dependencies and the C++ standard — modern ways to write find_package and cxx_std_NN</ChapterLink>
  <ChapterLink href="04-cmake-presets">CMakePresets.json — from the old cmake -D way to reproducible --preset builds</ChapterLink>
  <ChapterLink href="05-modern-project-structure">Modern CMake project structure — where directories go and how to split CMakeLists</ChapterLink>
</ChapterNav>
