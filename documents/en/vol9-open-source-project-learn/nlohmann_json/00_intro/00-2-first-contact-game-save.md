---
title: "nlohmann/json Usage Examples"
description: "Walk through nlohmann/json with a game save example: build a json object, write a file, read it back, retrieve C++ types, and extract the library's data-flow model"
chapter: 0
order: 2
tags:
  - host
  - cpp-modern
  - beginner
  - 基础
  - 实战
difficulty: beginner
platform: host
cpp_standard: [11]
reading_time_minutes: 10
prerequisites:
  - "Project Introduction and Conventions"
related:
  - "nlohmann/json Architecture at a Glance"
contributors:
  - github: TianShuai-NUIST
    name: S.Tian
    roles: [author]
translation:
  source: documents/vol9-open-source-project-learn/nlohmann_json/00_intro/00-2-first-contact-game-save.md
  source_hash: f20f4c76693b0782efb2264e4bf376e2d6ad16506cce2b17e55aa9044623440c
  translated_at: '2026-12-18T08:40:00+00:00'
  engine: deepseek-flash
  token_count: 2492
---

# nlohmann/json Usage Examples

Before we read a project, it's best to use it once first. So let's give this project a quick try.

To keep our attention on usage, we won't care about side matters such as **exceptions**.

You can read the [quick-reference](https://github.com/nlohmann/json#quick-reference) page to pick up the library's usage quickly. I won't explain everything the project does here.

## The Scenario

Picture a scenario: we're making a game and need a save feature that stores the player's name, health, inventory, and position. How would we do that?

One simple example is to save it as JSON text, like the file below.

```json
{
    "inventory": [
        "Iron Sword",
        "Health Potion",
        "Ancient Key"
    ],
    "player": {
        "health": 85,
        "level": 15,
        "name": "Knight"
    },
    "position": {
        "x": 120.5,
        "y": 48.0
    },
    "quest_completed": false
}
```

That means at minimum we read the player's attributes and write them into a `json` text; that's saving a game. Loading the save works the other way around: the program parses the JSON text and writes the attributes back.

Here's the code that achieves all of the above.

In the snippets below we've omitted `#include <nlohmann/json.hpp>` and `using nlohmann::json;` at the top of the file.

## Building the Object

Assume these data have already been read.

```cpp
// 创建游戏存档
json save = {
    {"player", {
        {"name", "Knight"},
        {"level", 15},
        {"health", 85}
    }},
    {"position", {
        {"x", 120.5},
        {"y", 48.0}
    }},
    {"inventory", {
        "Iron Sword",
        "Health Potion",
        "Ancient Key"
    }},
    {"quest_completed", false}
};
```

Above we declared a `json` object, and this way of representing JSON text looks extremely similar to native JSON text.

::: tip Why a comma
A colon isn't valid syntax in C++ brace initialization, so key/value pairs can only be written with a comma. The tricky part is that `{"name", "Knight"}` on its own gives you a **two-element array**, not a key/value pair:

```cpp
json a = {"name", "Knight"};    // ["name","Knight"]，是数组
json b = {{"name", "Knight"}};  // {"name":"Knight"}，是对象
```

Only when you add one more layer of braces outside does this entry become a key/value pair inside an object's initializer list. The whole `json save = { ... }` manages to take the shape of an object because of that rule.
:::

## Saving the Save

```cpp
// 保存游戏存档到文件
{
    std::ofstream file("save.json");
    file << std::setw(4) << save;
}
```

## Loading the Save

```cpp
// 从文件读取游戏存档
json loaded;
{
    std::ifstream file("save.json");
    file >> loaded;
}
```

## Retrieving the Data

```cpp
// 恢复游戏数据
std::string name = loaded["player"]["name"];
int level = loaded["player"]["level"];
int health = loaded["player"]["health"];

double x = loaded["position"]["x"];
double y = loaded["position"]["y"];

std::vector<std::string> inventory =
    loaded["inventory"].get<std::vector<std::string>>();
```

With those four steps done, we've been through the library's usage once. As the example above shows, we use simple, direct expressions, and a `json` object is initialized just like that.

Saving uses the stream operator, and the `json` object is written straight out; loading uses the stream operator too, with the JSON text assigned straight into a `json` object.

For retrieving data we used `[]`, which feels very close to working with native C++ types.

The first few lines rely on **implicit conversion**: `loaded["player"]["name"]` returns a `json` reference, and when it's assigned to a `std::string`, the `json` converts to the target type automatically.

The last line uses the explicit `get<T>()`. Writing `std::vector<std::string> v = loaded["inventory"];` would actually work too, but `get<T>()` states the intent more clearly.

::: warning Two problems with `operator[]`
**First, non-const `operator[]` inserts.** When the key doesn't exist it won't report an error; it stuffs a `null` in:

```cpp
json d = json::object();
d["hp"];              // 只是读了一下
// d 现在是 {"hp":null}，size() 从 0 变成 1
```

To test whether a key exists you have to use `contains()` or `find()`; `[]` won't do. Using `[]` on a `const json` is a different story. The key must exist, otherwise an assert-enabled build triggers `Assertion 'it != m_data.m_value.object->end()' failed` directly. With assertions turned off (`NDEBUG`), it's an out-of-bounds dereference, which is undefined behavior.

**Second, a type mismatch throws.** Retrieving a string as a number throws `json::type_error` at runtime:

```text
[json.exception.type_error.302] type must be number, but is string
```

Both implicit conversion and `get<T>()` throw when the type doesn't match. The library does no compile-time type checking; the type of a JSON value is only known at runtime. The same goes for customization entry points such as `get_to()` and `adl_serializer`: a type mismatch still throws `type_error` at runtime. To catch it early, you have to check with `is_number()` or `is_string()` yourself first.
:::

## Data Flow

By this point we can extract this library's data-flow model.

```mermaid
flowchart LR
    CPP["<b>C++ 类型世界</b><br/>内置类型、容器"]

    JSON["<b>nlohmann::json</b><br/>类型标记、数据存储<br/>容器、生命周期"]

    TEXT["<b>JSON 文本</b><br/>字符串、文件"]

    CPP -->|"构造 / 赋值<br/>数据输入"| JSON
    JSON -->|"get / get_to<br/>数据输出"| CPP

    JSON -->|"dump / serializer<br/>数据输出"| TEXT
    TEXT -->|"parse / parser<br/>数据输入"| JSON

    classDef world fill:#edf3ff,stroke:#cbd5e1,color:#202936,stroke-width:1.2px
    classDef core fill:#eaf7f2,stroke:#b8e2d1,color:#08744d,stroke-width:1.6px

    class CPP,TEXT world
    class JSON core

    linkStyle default stroke:#94a3b8,stroke-width:1.5px
```

This is what I meant above by **data-driven**. I'll keep coming back to it in later articles and in the architecture section below.

## Full Code

Below is the full code we assembled above; you can run it yourself to see. Remember to use the `-I` flag to point at where `json.hpp` lives.

```cpp
#include <iostream>
#include <fstream>
#include <string>
#include <vector>
#include <iomanip>
#include <nlohmann/json.hpp>

using nlohmann::json;

int main() {
    // 创建游戏存档
    json save = {
        {"player", {
            {"name", "Knight"},
            {"level", 15},
            {"health", 85}
        }},
        {"position", {
            {"x", 120.5},
            {"y", 48.0}
        }},
        {"inventory", {
            "Iron Sword",
            "Health Potion",
            "Ancient Key"
        }},
        {"quest_completed", false}
    };

    // 保存游戏存档到文件
    {
        std::ofstream file("save.json");
        file << std::setw(4) << save;
    }

    std::cout << "Game saved!\n";

    // 从文件读取游戏存档
    json loaded;
    {
        std::ifstream file("save.json");
        file >> loaded;
    }

    // 恢复游戏数据
    std::string name = loaded["player"]["name"];
    int level = loaded["player"]["level"];
    int health = loaded["player"]["health"];

    double x = loaded["position"]["x"];
    double y = loaded["position"]["y"];

    std::vector<std::string> inventory =
        loaded["inventory"].get<std::vector<std::string>>();

    // 展示恢复的游戏数据
    std::cout << "\n=== Game Loaded ===\n";
    std::cout << "Player: " << name << '\n';
    std::cout << "Level: " << level << '\n';
    std::cout << "Health: " << health << '\n';
    std::cout << "Position: (" << x << ", " << y << ")\n";

    std::cout << "Inventory:\n";
    for (const auto& item : inventory) {
        std::cout << "- " << item << '\n';
    }
    return 0;
}
```

The output is as follows.

```text
Game saved!

=== Game Loaded ===
Player: Knight
Level: 15
Health: 85
Position: (120.5, 48)
Inventory:
- Iron Sword
- Health Potion
- Ancient Key
```

This output comes from a real compile and run on GCC 16.2.1 + nlohmann/json 3.12.0, with zero warnings. The keys in `save.json` are written in alphabetical order, and `position.y` is still `48.0`.

The code lives at `code/volumn_codes/vol9/nlohmann_json_design/00_intro/game_save.cpp` in the repository.

If you'd rather not specify the header path by hand, you can pull the library in with CMake. The part of the root `CMakeLists.txt` that pulls it in looks like this:

```cmake
include(FetchContent)
FetchContent_Declare(
    nlohmann_json
    GIT_REPOSITORY https://github.com/nlohmann/json.git
    GIT_TAG v3.12.0
    GIT_SHALLOW TRUE
)
FetchContent_MakeAvailable(nlohmann_json)
```

In a subdirectory, just link the executable against that target:

```cmake
add_executable(game_save game_save.cpp)
target_link_libraries(game_save PRIVATE nlohmann_json::nlohmann_json)
```

Then build from `code/volumn_codes/vol9/nlohmann_json_design`:

```bash
cmake -B build && cmake --build build
./build/00_intro/game_save
```

Volume 7 covers *FetchContent* in detail in [FetchContent and CPM](/vol7-engineering/chapter02-dependencies/02-fetchcontent-and-cpm).

## References

- [quick-reference](https://github.com/nlohmann/json#quick-reference)
- [basic_json API](https://json.nlohmann.me/api/basic_json/)
