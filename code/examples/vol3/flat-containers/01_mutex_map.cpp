// 01-history-of-flat-containers 的示例：把 mutex 存进 map，能编能跑

#include <map>
#include <mutex>

int main() {
    std::map<int, std::mutex> locks;
    locks.try_emplace(1);
    locks.try_emplace(2);
    return locks.size() == 2 ? 0 : 1;
}
