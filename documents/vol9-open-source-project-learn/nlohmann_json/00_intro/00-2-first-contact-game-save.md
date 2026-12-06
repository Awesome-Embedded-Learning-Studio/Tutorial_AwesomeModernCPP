---
title: json 库使用案例
description: 用一个游戏存档的例子把 nlohmann/json 用一遍：构造 json 对象、写文件、读文件、取回 C++ 类型，并提炼出这个库的数据流动模型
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
  - 项目简介与约定
related:
  - json 库架构速览
contributors:
  - github: TianShuai-NUIST
    name: S.Tian
    roles: [author]
---

# json 库使用案例

在我们阅读一个项目之前，最好先把这个项目用过一遍。现在来简单地使用一下这个项目。

为了把注意力放在用法上，我们不关心额外的事情，比如**异常**。

你可以阅读 [quick-reference](https://github.com/nlohmann/json#quick-reference) 页面来迅速学习这个项目的使用，这里我不会解释这个项目的所有使用内容。

## 场景

设想一个场景：我们正在做一个游戏，需要一个存档功能，要把玩家的姓名、血量、背包、位置这些信息存下来，该怎么做？

一个简单的例子是，我们用 json 文本保存，比如如下的文件。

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

这意味着，我们最起码要读取玩家的属性，然后保存到一个 `json` 文本中，这是保存存档。读取存档则反过来：程序解析 json 文本，再把属性写回去。

实现以上的效果的代码如下。

下面几段代码我们省略了文件顶部的 `#include <nlohmann/json.hpp>` 和 `using nlohmann::json;`。

## 构造对象

假设这些数据已经读到了。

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

上面我们声明了一个 `json` 对象，这种表示 json 文本的方式，和原生的 json 文本极其相似。

::: tip 为什么是逗号
冒号在 C++ 的花括号初始化里不是合法语法，键值对只能写成逗号。麻烦的地方在于，`{"name", "Knight"}` 单独拿出来看，得到的是一个**二元数组**，不是键值对：

```cpp
json a = {"name", "Knight"};    // ["name","Knight"]，是数组
json b = {{"name", "Knight"}};  // {"name":"Knight"}，是对象
```

外面多套一层花括号，这一项才会被当成对象初始化列表里的一对键值。整个 `json save = { ... }` 之所以能长成对象的样子，靠的就是这条规则。
:::

## 保存存档

```cpp
// 保存游戏存档到文件
{
    std::ofstream file("save.json");
    file << std::setw(4) << save;
}
```

## 读取存档

```cpp
// 从文件读取游戏存档
json loaded;
{
    std::ifstream file("save.json");
    file >> loaded;
}
```

## 取回数据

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

上面四步走完，这个库的用法我们就走过一遍了。从上面的例子来看，我们用的是简单直接的表达方式，一个 `json` 对象就这么初始化出来了。

保存的时候我们用流操作符，`json` 对象直接被写出去了；读取的时候也是流操作符，json 文本直接赋值给 `json` 对象。

取数据的时候我们用了 `[]`，和操作 C++ 原生类型的手感高度一致。

前几行靠的是**隐式转换**：`loaded["player"]["name"]` 返回的是一个 `json` 引用，赋给 `std::string` 时，`json` 会自动转成目标类型。

最后一行用的是显式的 `get<T>()`。`std::vector<std::string> v = loaded["inventory"];` 这种写法其实也成立，但 `get<T>()` 意图更明确。

::: warning `operator[]` 的两个问题
**其一，非 const 的 `operator[]` 会插入。** 键不存在时它不会报错，而是塞一个 `null` 进去：

```cpp
json d = json::object();
d["hp"];              // 只是读了一下
// d 现在是 {"hp":null}，size() 从 0 变成 1
```

判断键在不在要用 `contains()` 或 `find()`，`[]` 不行。对 `const json` 用 `[]` 则是另一回事。键必须存在，否则在带断言的构建里直接触发 `Assertion 'it != m_data.m_value.object->end()' failed`。关掉断言（`NDEBUG`）之后，就是越界解引用，属于未定义行为。

**其二，类型对不上会抛异常。** 把字符串当数字取，运行时抛 `json::type_error`：

```text
[json.exception.type_error.302] type must be number, but is string
```

隐式转换和 `get<T>()` 都会在类型不匹配时抛异常。这个库没有编译期的类型检查，json 值的类型是运行期才知道的。`get_to()`、`adl_serializer` 这些定制入口同样如此，类型对不上还是运行期抛 `type_error`。要提前拦住，得自己先用 `is_number()`、`is_string()` 查一遍。
:::

## 数据流动

用到这一步，我们已经能把这个库的数据流动模型提炼出来了。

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

这就是我在上面说的，**以数据为驱动**。我在后面的文章、下面的架构部分，都会反复提到这一点。

## 完整代码

以下是我们上面拼起来的完整代码，读者可以自行执行体验一下。记得使用 `-I` 参数指定 `json.hpp` 的位置哦。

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

输出如下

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

以上输出在 GCC 16.2.1 + nlohmann/json 3.12.0 上编译实跑得到，零 warning。`save.json` 里的键按字母序写出，`position.y` 仍然是 `48.0`。

代码在仓库里的位置是 `code/volumn_codes/vol9/nlohmann_json_design/00_intro/game_save.cpp`。

如果不想手动指定头文件路径，可以用 CMake 把这个库拉下来。根目录 `CMakeLists.txt` 里跟引入它有关的部分是这样：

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

子目录里把可执行文件连到这个目标上就可以了：

```cmake
add_executable(game_save game_save.cpp)
target_link_libraries(game_save PRIVATE nlohmann_json::nlohmann_json)
```

然后在 `code/volumn_codes/vol9/nlohmann_json_design` 下构建：

```bash
cmake -B build && cmake --build build
./build/00_intro/game_save
```

*FetchContent* 详细的内容在卷七的 [FetchContent 与 CPM](/vol7-engineering/chapter02-dependencies/02-fetchcontent-and-cpm) 里。

## 参考资源

- [quick-reference](https://github.com/nlohmann/json#quick-reference)
- [basic_json API](https://json.nlohmann.me/api/basic_json/)
