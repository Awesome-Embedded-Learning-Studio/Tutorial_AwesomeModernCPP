#include <yaml-cpp/yaml.h>

#include <fstream>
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
    static Node encode(const Settings& settings) {
        Node node;
        node["greeting"] = settings.greeting;
        node["repeat"] = settings.repeat;
        node["default_recipients"] = settings.recipients;
        return node;
    }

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
        std::cerr << "用法：greet <新问候语>\n";
        return 1;
    }

    Settings settings = YAML::LoadFile("greet.yaml").as<Settings>();
    settings.greeting = argv[1];

    YAML::Node node;
    node = settings;
    {
        std::ofstream fout("greet.out.yaml");
        fout << node;
    }
    std::cout << "写回 greet.out.yaml，问候语是 " << settings.greeting << "\n";

    YAML::Emitter out;
    out << node;
    std::cout << "Emitter 再发一遍：\n" << out.c_str() << "\n";

    return 0;
}
