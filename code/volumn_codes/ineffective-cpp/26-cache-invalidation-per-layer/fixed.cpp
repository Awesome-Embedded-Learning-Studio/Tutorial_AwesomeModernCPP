// Ineffective C++ 26：主线程更新了配置，为什么四个工作线程还读到旧值
// 只保留线程缓存。版本不匹配时，工作线程在锁内一起复制值和版本号。

#include "run_demo.hpp"

#include <atomic>
#include <cstdint>
#include <mutex>
#include <string>
#include <unordered_map>

struct Config {
    int value;
    std::uint64_t version;
};

std::mutex config_mutex;
Config source{42, 0};
std::atomic<std::uint64_t> published_version{source.version};
thread_local std::unordered_map<std::string, Config> thread_cache;

int get_config() {
    auto local = thread_cache.find(kTimeout);
    auto now = published_version.load(std::memory_order_acquire);
    if (local != thread_cache.end() && local->second.version == now) {
        return local->second.value;
    }

    // 等锁期间可能又有更新，不能拿锁外读到的 now 给新值标版本。
    std::lock_guard<std::mutex> lock(config_mutex);
    thread_cache[kTimeout] = source;
    return source.value;
}

void update_config(int value) {
    std::lock_guard<std::mutex> lock(config_mutex);
    source.value = value;
    ++source.version;
    published_version.store(source.version, std::memory_order_release);
}

int main() {
    return run_demo(99);
}
