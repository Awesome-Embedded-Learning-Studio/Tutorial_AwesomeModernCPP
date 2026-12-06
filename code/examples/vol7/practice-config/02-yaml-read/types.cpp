#include <yaml-cpp/yaml.h>

#include <iostream>

void report(const YAML::Node& node, const char* name) {
    std::cout << name << ": IsScalar=" << node.IsScalar() << " IsSequence=" << node.IsSequence()
              << " IsMap=" << node.IsMap() << "\n";
}

int main() {
    YAML::Node config = YAML::LoadFile("greet.yaml");
    report(config, "整份文件");
    report(config["greeting"], "greeting");
    report(config["repeat"], "repeat");
    report(config["default_recipients"], "default_recipients");
    report(config["output"], "output");
    report(config["output"]["color"], "output.color");
    return 0;
}
