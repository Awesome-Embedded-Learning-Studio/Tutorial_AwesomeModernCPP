// Ineffective C++ 26：主线程更新了配置，为什么四个工作线程还读到旧值
// 主线程清空了进程缓存和自己的线程缓存，四个工作线程仍然各自保留着 42。

#include "run_demo.hpp"

#include <mutex>
#include <string>
#include <unordered_map>

std::mutex config_mutex;
int source = 42;
std::unordered_map<std::string, int> process_cache;
thread_local std::unordered_map<std::string, int> thread_cache;

int get_config() {
    auto local = thread_cache.find(kTimeout);
    if (local != thread_cache.end()) {
        return local->second;
    }

    // 首次读取时，几个工作线程可能同时来查这张共享表。
    std::lock_guard<std::mutex> lock(config_mutex);
    auto shared = process_cache.find(kTimeout);
    if (shared == process_cache.end()) {
        shared = process_cache.emplace(kTimeout, source).first;
    }
    thread_cache[kTimeout] = shared->second;
    return shared->second;
}

void update_config(int value) {
    std::lock_guard<std::mutex> lock(config_mutex);
    source = value;
    process_cache.clear();
    thread_cache.clear();
}

int main() {
    // 返回 0 表示复现了旧值，不表示缓存符合业务要求。
    return run_demo(42);
}
