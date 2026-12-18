---
title: "Chapter 0: Before We Start"
description: "What this library is, a walkthrough of using it once, and where the code lives"
translation:
  source: documents/vol9-open-source-project-learn/nlohmann_json/00_intro/index.md
  source_hash: a7b63e978b737eb56fed94eb4b19d4f4b2085922aa7a1824509b1b0bdc7603dc
  translated_at: '2026-12-18T08:40:00+00:00'
  engine: deepseek-flash
  token_count: 349
---

# Chapter 0: Before We Start

Before reading the source, use the library once.

The first article covers what this library is, what you need to know before reading it, and a few conventions. The second builds a game save file to run through the API once, and takes a look at the two problems with `operator[]`. The third follows the official architecture page through the data flow, so terms like `input adapter` and `SAX interface` land on concrete decoupling points; the end covers the repository directory layout.

The code is in `code/volumn_codes/vol9/nlohmann_json_design/`, CMake uses `FetchContent`, and after `cmake --build build` you run it directly.

<ChapterNav variant="sub">
  <ChapterLink href="00-1-before-reading">Project Introduction and Conventions</ChapterLink>
  <ChapterLink href="00-2-first-contact-game-save">nlohmann/json Usage Examples</ChapterLink>
  <ChapterLink href="00-3-architecture-and-repo-map">nlohmann/json Architecture at a Glance</ChapterLink>
</ChapterNav>
