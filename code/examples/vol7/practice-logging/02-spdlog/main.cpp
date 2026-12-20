#include <spdlog/sinks/stdout_sinks.h>
#include <spdlog/spdlog.h>

#include <yaml-cpp/yaml.h>

#include <iostream>
#include <string>

int main(int argc, char* argv[]) {
    if (argc != 3) {
        std::cerr << "用法：greet <名字> <日志级别>\n"
                  << "日志级别只认 debug 和 warn\n";
        return 1;
    }
    const std::string name = argv[1];
    const std::string level_arg = argv[2];

    auto logger = spdlog::stderr_logger_mt("greet");
    logger->set_pattern("[%l] %v");

    if (level_arg == "debug") {
        logger->set_level(spdlog::level::debug);
    } else if (level_arg == "warn") {
        logger->set_level(spdlog::level::warn);
    } else {
        std::cerr << "不认识的日志级别：" << level_arg << "\n";
        return 1;
    }

    logger->debug("正在读配置 greet.yaml");

    YAML::Node config;
    std::string greeting;
    int repeat = 1;
    try {
        config = YAML::LoadFile("greet.yaml");
        if (!config["greeting"] || !config["greeting"].IsScalar()) {
            logger->error("greet.yaml: 缺少必填项 greeting");
            return 1;
        }
        greeting = config["greeting"].as<std::string>();
        if (config["repeat"]) {
            repeat = config["repeat"].as<int>();
        }
        if (greeting.empty()) {
            logger->error("greet.yaml: greeting 不能为空");
            return 1;
        }
        if (repeat < 1 || repeat > 10) {
            logger->error("greet.yaml: repeat 要在 1 到 10 之间");
            return 1;
        }

        for (int i = 0; i < repeat; ++i) {
            std::cout << greeting << "，" << name << "！\n";
        }
    } catch (const YAML::Exception& e) {
        logger->error("读 greet.yaml 失败：{}", e.what());
        return 1;
    }

    return 0;
}
