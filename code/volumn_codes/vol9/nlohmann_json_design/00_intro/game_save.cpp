// 用 nlohmann/json 实现一个游戏存档的写入与读取。
// 对应文章：documents/vol9-open-source-project-learn/nlohmann_json/00_intro/00-2-first-contact-game-save.md

#include <fstream>
#include <iomanip>
#include <iostream>
#include <string>
#include <vector>

#include <nlohmann/json.hpp>

using nlohmann::json;

int main() {
    // 创建游戏存档
    json save = {
        {"player", {{"name", "Knight"}, {"level", 15}, {"health", 85}}},
        {"position", {{"x", 120.5}, {"y", 48.0}}},
        {"inventory", {"Iron Sword", "Health Potion", "Ancient Key"}},
        {"quest_completed", false},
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

    std::vector<std::string> inventory = loaded["inventory"].get<std::vector<std::string>>();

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
