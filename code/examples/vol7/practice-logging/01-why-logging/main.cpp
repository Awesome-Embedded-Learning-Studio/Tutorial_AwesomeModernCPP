#include <yaml-cpp/yaml.h>

#include <cstring>
#include <iostream>
#include <string>

// 系列延续：greet 从 greet.yaml 读问候语，按 repeat 次数向命令行里的名字问好。
// 这一篇只用 std::cerr，把“没有日志库”时的几处不方便留在代码里给读者看：
// 级别和来源靠 << 手拼，过程信息要靠 --verbose 开关，格式每处各写一遍。

int main(int argc, char* argv[]) {
    bool verbose = false;
    const char* name = nullptr;
    for (int i = 1; i < argc; ++i) {
        if (std::strcmp(argv[i], "--verbose") == 0) {
            verbose = true;
        } else {
            name = argv[i];
        }
    }
    if (name == nullptr) {
        std::cerr << "用法：greet <名字> [--verbose]\n";
        return 1;
    }

    try {
        if (verbose) {
            std::cerr << "[info] 正在读取 greet.yaml\n";
        }
        const YAML::Node config = YAML::LoadFile("greet.yaml");
        // greeting 要是非空标量：缺键、空值（YAML null）和空串都算缺必填项，
        // 不做这个判断，`greeting:` 后面空着会被 as<std::string> 读成字面 "null"。
        const YAML::Node& greetingNode = config["greeting"];
        // 判断从左往右短路：IsDefined 接住缺键，IsScalar 排除空值 null，
        // 都过了才转字符串查空串。
        if (!greetingNode.IsDefined() || !greetingNode.IsScalar() ||
            greetingNode.as<std::string>().empty()) {
            std::cerr << "[error] greet.yaml: 缺少必填项 greeting\n";
            return 1;
        }

        const std::string greeting = greetingNode.as<std::string>();
        if (verbose) {
            std::cerr << "[info] greeting = " << greeting << "\n";
        }
        const int repeat = config["repeat"] ? config["repeat"].as<int>() : 1;
        if (repeat < 1 || repeat > 10) {
            std::cerr << "[error] greet.yaml: repeat 要在 1 到 10 之间\n";
            return 1;
        }
        for (int i = 0; i < repeat; ++i) {
            std::cout << greeting << "，" << name << "！\n";
        }
        if (verbose) {
            std::cerr << "[info] 一共问候了 " << repeat << " 次\n";
        }
    } catch (const YAML::Exception& e) {
        std::cerr << "[error] greet.yaml: " << e.what() << "\n";
        return 1;
    }

    return 0;
}
