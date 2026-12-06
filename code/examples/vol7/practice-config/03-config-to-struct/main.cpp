#include <yaml-cpp/yaml.h>

#include <iostream>
#include <string>
#include <vector>

struct Settings {
    std::string greeting;
    int repeat = 1;
    std::vector<std::string> recipients;
};

namespace YAML {
template <> struct convert<Settings> {
    static bool decode(const Node& node, Settings& rhs) {
        if (!node.IsMap()) {
            return false;
        }
        rhs.greeting = node["greeting"].as<std::string>();
        rhs.repeat = node["repeat"] ? node["repeat"].as<int>() : 1;
        if (const Node& list = node["default_recipients"]; list && list.IsSequence()) {
            for (std::size_t i = 0; i < list.size(); ++i) {
                rhs.recipients.push_back(list[i].as<std::string>());
            }
        }
        return true;
    }
};
} // namespace YAML

int main(int argc, char* argv[]) {
    if (argc != 2) {
        std::cerr << "用法：greet <名字>\n";
        return 1;
    }

    try {
        Settings settings = YAML::LoadFile("greet.yaml").as<Settings>();
        if (settings.greeting.empty()) {
            std::cerr << "greeting 不能为空\n";
            return 1;
        }
        if (settings.repeat < 1 || settings.repeat > 10) {
            std::cerr << "repeat 要在 1 到 10 之间\n";
            return 1;
        }
        for (int i = 0; i < settings.repeat; ++i) {
            std::cout << settings.greeting << "，" << argv[1] << "！\n";
        }
        for (const std::string& name : settings.recipients) {
            std::cout << settings.greeting << "，" << name << "！\n";
        }
    } catch (const YAML::Exception& e) {
        std::cerr << "读配置失败：" << e.what() << "\n";
        return 1;
    }

    return 0;
}
