#include <spdlog/sinks/basic_file_sink.h>
#include <spdlog/sinks/rotating_file_sink.h>
#include <spdlog/sinks/stdout_sinks.h>
#include <spdlog/spdlog.h>

#include <yaml-cpp/yaml.h>

#include <iostream>
#include <memory>
#include <string>

int main(int argc, char* argv[]) {
    if (argc != 2) {
        std::cerr << "用法：greet <名字>\n"
                  << "      greet --rotate\n";
        return 1;
    }
    const std::string arg = argv[1];

    if (arg == "--rotate") {
        auto sink = std::make_shared<spdlog::sinks::rotating_file_sink_mt>("greet.log", 48, 2);
        spdlog::logger logger("rotate", sink);
        logger.set_pattern("%v");
        for (int i = 1; i <= 10; ++i) {
            char round = static_cast<char>('A' + (i - 1));
            logger.info("msg {:03d} round {}", i, round);
        }
        return 0;
    }

    const std::string name = arg;

    auto stderr_sink = std::make_shared<spdlog::sinks::stderr_sink_mt>();
    stderr_sink->set_level(spdlog::level::warn);

    auto file_sink = std::make_shared<spdlog::sinks::basic_file_sink_mt>("greet.log", true);
    file_sink->set_level(spdlog::level::debug);

    spdlog::logger logger("greet", {stderr_sink, file_sink});
    logger.set_level(spdlog::level::debug);
    logger.set_pattern("[%l] %v");

    logger.debug("正在读配置 greet.yaml");

    YAML::Node config;
    std::string greeting;
    int repeat = 1;
    try {
        config = YAML::LoadFile("greet.yaml");
        if (!config["greeting"] || !config["greeting"].IsScalar()) {
            logger.error("greet.yaml: 缺少必填项 greeting");
            return 1;
        }
        greeting = config["greeting"].as<std::string>();
        if (config["repeat"]) {
            repeat = config["repeat"].as<int>();
        }
        if (greeting.empty()) {
            logger.error("greet.yaml: greeting 不能为空");
            return 1;
        }
        if (repeat < 1 || repeat > 10) {
            logger.error("greet.yaml: repeat 要在 1 到 10 之间");
            return 1;
        }
        for (int i = 0; i < repeat; ++i) {
            std::cout << greeting << "，" << name << "！\n";
        }
        logger.info("问候 {} 次完成", repeat);
    } catch (const YAML::Exception& e) {
        logger.error("读 greet.yaml 失败：{}", e.what());
        return 1;
    }

    return 0;
}
