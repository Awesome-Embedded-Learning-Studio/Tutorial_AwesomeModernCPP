---
title: Nlohmann JSON
description: nlohmann/json 的源码阅读笔记：先会用，再往实现里看
---

# Nlohmann JSON

`nlohmann/json` 是 C++ 里用得最多的 json 库之一，一个头文件，`operator[]` 加上 `json::parse()`，就把 json 文本和 C++ 类型接上了。

这个专题从用法开始，一路往实现里看：数据怎么在文本和 C++ 类型之间流动，类型内部怎么存值，然后读解析器、序列化器和各个访问接口。

顺着读下来，也能看到一批现代 C++ 的手法：`variant` 式判别联合、模板特化、`operator[]` 的重载设计、SAX 式的解析解耦。

代码在 `code/volumn_codes/vol9/nlohmann_json_design/`，CMake 配 `FetchContent` 拉官方 v3.12.0。

## 文章目录

<ChapterNav variant="sub">
  <ChapterLink href="00_intro/">第零章：开始之前</ChapterLink>
</ChapterNav>
