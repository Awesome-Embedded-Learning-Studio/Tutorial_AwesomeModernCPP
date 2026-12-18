---
title: "nlohmann/json Architecture at a Glance"
description: "Walk through the data flow of nlohmann/json following the official architecture page: the input adapter and the SAX interface decouple two layers, and how the code in each part of the GitHub repository divides the work"
chapter: 0
order: 3
tags:
  - host
  - cpp-modern
  - intermediate
  - 进阶
  - 工程实践
difficulty: intermediate
platform: host
cpp_standard: [11]
reading_time_minutes: 8
prerequisites:
  - "nlohmann/json Usage Examples"
related:
  - "Project Introduction and Conventions"
contributors:
  - github: TianShuai-NUIST
    name: S.Tian
    roles: [author]
translation:
  source: documents/vol9-open-source-project-learn/nlohmann_json/00_intro/00-3-architecture-and-repo-map.md
  source_hash: ff791ad59428f6cadaef93078ca965277627a415fabd29093b4783d2dee9ab32
  translated_at: '2026-12-18T08:40:00+00:00'
  engine: deepseek-flash
  token_count: 2203
---

# nlohmann/json Architecture at a Glance

The [official documentation](https://json.nlohmann.me/home/architecture/) is very thorough, and it gives a very clear, concise explanation of the architecture. Here we only walk through that page quickly; for the details, we strongly recommend reading it carefully yourself. To understand this project, reading that page is **essential**.

In the previous part we gave the data-flow diagram, and the core comes down to one sentence: **the json library introduces a json object to act as the bridge between json text and C++ types**.

But that was read from the user's point of view. Switching to the developer's point of view, the perspective naturally cannot be that simple, so here is another one, more detailed, more low-level, and closer to the truth.

```mermaid
flowchart LR
    input[/"input<br>(string, stream,<br>iterator range, file)"/]
    ia["input adapter"]
    lexer["lexer"]
    parser["parser"]
    breader["binary_reader"]
    sax["SAX interface"]
    value[("basic_json<br>value tree")]
    serializer["serializer"]
    bwriter["binary_writer"]
    oa["output adapter"]
    output[/"output<br>(string, stream,<br>vector)"/]

    input --> ia
    ia --> lexer --> parser --> sax
    ia --> breader --> sax
    sax --> value
    value --> serializer --> oa
    value --> bwriter --> oa
    oa --> output
```

The diagram above is the official data-flow diagram. It exposes a great deal of information, so let's explain it briefly.

## Where the Data Comes From

First we've expanded where the data comes from. The earlier diagram only said the data comes from the C++ world; here it goes further, saying it may come from `string`, a type the STL provides; from a `stream`; from an `iterator range`; or even from a `file`.

That is only natural: it really spells out all the places the data might come from. All four of these directions eventually need to be converted into the `json` type.

Both the `string` and container sources end up at the `iterator adapter`.

Here we use an `input adapter` to gather them up: no matter where the data comes from, after it passes through the adapter, it is all one kind.

Its output corresponds to two parts, one for parsing text and one for parsing binary.

Another benefit of using an `input adapter` is that we only need to specify one spec. We don't have to maintain multiple data flows: no more `4*2=8` data flows, only `4+2=6` to maintain.

## Parsing json

We won't expand on this part for now. All you need to know is that there is some magic, or rather a function, that turns the json it receives into a **json object** automatically.

## Flowing into the json Object

Here, flowing into the json object, another intermediate layer is introduced: the `SAX interface`. Remember what I said at the end of the previous section? It automatically becomes a `json` object. Does that mean every parsing method has to operate directly on the internals of `basic_json`? For example, giving the binary parsing part a storage method of its own?

The answer is no. That is why we use the `SAX interface`. All that is needed is to convert into something the `SAX interface` understands; the interaction with `basic_json` is handed to the `SAX interface`.

This is another point worth making: it achieves **decoupling**, just like the `input adapter`. It also avoids having the parsed result operate directly on the `basic_json` type.

This is the **interface-based decoupling** in the architecture design (**Interface-based Decoupling**): we make **components depend on contracts, rather than on the concrete implementations of other components**.

### A Question

If we now need to add a new parsing method, say `XML`, which parts should we modify?

The answer is that we only need to add **a component that parses XML**.

We don't need to modify the `input adapter`, nor the `SAX interface`.

The reason is that the `input adapter` handles different data sources. Even if our data format is `XML`, its data source doesn't change.

What about the `SAX interface`? If our `XML` can generate the corresponding SAX events, then the SAX Consumer needs no modification at all.

That is the advantage of the two decoupled interfaces: you only need to modify one component, with no chained changes to the others.

This is the so-called **Open-Closed Principle** (OCP): open for extension, closed for modification.

## Storing the Data

The core of this library's storage is a single class template, `nlohmann::basic_json`. We won't explain it in detail here; you only need to understand that there is a special data structure that stores the json.

## Flowing out of the json Object

For data flowing out of the json object, we only need to **serialize** it. Two serialization paths are kept here: one to json text, one to a json binary format such as BJData.

**About binary formats**

json doesn't only mean json text; it more broadly means the specification json is stored under. That means json can be stored not only as text but also in binary, though performance and size are not necessarily better than json text — that depends on the encoding format.

## Where the Data Goes

This part mirrors where the data comes from. We use an `output adapter` to gather things up and hand the types to be output to their various destinations, such as streams and strings.

## Summary

The overall architecture is quite clear by this point. The core is the `basic_json` type, and we used a symmetric structure to handle data flowing in and out.

All of the above only explains one sentence from the architecture page:

> This library is built around a single class template, [`nlohmann::basic_json`](https://json.nlohmann.me/api/basic_json/). A `basic_json` value is a node in a json value tree. Everything else either creates such a tree from input (parsing), writes that tree to output (serialization), or provides ways to access it (iterators, JSON Pointer, type conversion).

For more detail, see the dedicated explanations later, or go read the relevant pages.

## Explaining the GitHub Directories

When reading a project, we need to understand the GitHub repository's directory structure. The author of the architecture page has in fact already explained part of it; here we give an overall explanation, which also lays the groundwork for reading the code later.

Although this library is a single-header library, in actual development it is not developed as a single header. In fact, it is assembled programmatically, and a single-header library is produced at the end.

**include/nlohmann**

Where we read the code. This part is modular code, and this is the directory whose code we will mainly read.

The `detail` directory is the internal implementation. We'll spend a lot of time in this directory next; each directory under it implements a specific feature.

**single_include**

This directory holds usable single headers. When we develop, this is where we take the code from.

**tests**

Contains the repository's unit tests, performance tests, and so on.

What follows is engineering infrastructure, which we may explain in a separate chapter.

- **tools**: helper tools; the single header in `single_include` is produced by `amalgamate`
- **src**: C++20 module interface (`src/modules/json.cppm`), only present on the `develop` branch; the v3.12.0 release package has no such directory
- **FILES.md**: the official explanation of the auxiliary files in the repository that are not part of the library itself
- **docs**: documentation, no need to explain
- **cmake**: CMake configuration
- Plus `meson.build`, `BUILD.bazel`, and `Package.swift`, entry points for different build systems

Part zero ends here. Next, following the architecture diagram, we start reading the `input adapter` code.

## References

- [nlohmann/json architecture page](https://json.nlohmann.me/home/architecture)
