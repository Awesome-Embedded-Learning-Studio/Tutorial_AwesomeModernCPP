---
title: Nlohmann JSON
description: "Source-reading notes on nlohmann/json: learn to use it first, then look inside the implementation"
translation:
  source: documents/vol9-open-source-project-learn/nlohmann_json/index.md
  source_hash: 2771e137940a0968b00063f601366d9a05609c80465af5f9ecf9c23979acaa66
  translated_at: '2026-12-18T08:40:00+00:00'
  engine: deepseek-flash
  token_count: 309
---

# Nlohmann JSON

`nlohmann/json` is one of the most widely used JSON libraries in C++. A single header, `operator[]`, and `json::parse()` connect JSON text to C++ types.

This series starts with usage and works its way into the implementation: how data flows between text and C++ types, how values are stored inside the type, and then the parser, serializer, and the various access interfaces.

Reading through, you'll also see a set of modern C++ techniques: variant-style discriminated unions, template specialization, the overload design of `operator[]`, and SAX-style parsing decoupling.

The code is in `code/volumn_codes/vol9/nlohmann_json_design/`, with CMake pulling official v3.12.0 via `FetchContent`.

## Articles

<ChapterNav variant="sub">
  <ChapterLink href="00_intro/">Chapter 0: Before We Start</ChapterLink>
</ChapterNav>
