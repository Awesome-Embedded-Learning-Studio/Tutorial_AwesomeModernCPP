/*
 * 验证：去掉 Facade 和 Service，存取逻辑仍可共用，入口负责选实现。
 * 在配套根目录用 GCC 16.2.1 编译一次，下面三个入口都链接这个目标文件：
 *   g++ -std=c++17 -O2 -c isolated/client.cpp -o /tmp/ic33_client.o
 *   g++ -std=c++17 -O2 /tmp/ic33_client.o isolated/map_main.cpp layered/disk_storage.cpp -o
 * /tmp/ic33_map g++ -std=c++17 -O2 /tmp/ic33_client.o isolated/env_main.cpp -o /tmp/ic33_env g++
 * -std=c++17 -O2 /tmp/ic33_client.o isolated/test_client.cpp -o /tmp/ic33_test 依次运行
 * /tmp/ic33_map、/tmp/ic33_env 和 /tmp/ic33_test，预期读回 1、1 和 mock。
 * 参考：https://gcc.gnu.org/onlinedocs/gcc/Overall-Options.html#index-c
 */
#include "client.h"

std::string save_and_read(IStorage& storage) {
    storage.put("a", "1");
    return storage.get("a");
}
