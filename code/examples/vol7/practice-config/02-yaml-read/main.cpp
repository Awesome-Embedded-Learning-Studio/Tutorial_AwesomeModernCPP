#include <yaml-cpp/yaml.h>

#include <iostream>
#include <string>

int main(int argc, char* argv[]) {
    if (argc != 2) {
        std::cerr << "用法：greet <名字>\n";
        return 1;
    }
    const std::string name = argv[1];

    YAML::Node config = YAML::LoadFile("greet.yaml");
    const std::string greeting = config["greeting"].as<std::string>();
    const int repeat = config["repeat"].as<int>();

    for (int i = 0; i < repeat; ++i) {
        std::cout << greeting << "，" << name << "！\n";
    }

    for (YAML::const_iterator it = config["default_recipients"].begin();
         it != config["default_recipients"].end(); ++it) {
        std::cout << greeting << "，" << it->as<std::string>() << "！\n";
    }

    return 0;
}
