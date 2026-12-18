// 05-four-flat-containers-usage 的示例：flat_map 单个插入四种写法各自的行为

#include <flat_map>
#include <print>

int main() {
    std::flat_map<int, int> m;
    auto [it, ok] = m.insert({1, 10});
    std::println("insert 新键: ok={} 值={}", ok, it->second);
    auto [it2, ok2] = m.insert({1, 99});
    std::println("insert 重复键: ok2={} 值={}", ok2, it2->second);

    auto r = m.insert_or_assign(1, 11);
    std::println("insert_or_assign: 是否新插={} 值={}", r.second, m.at(1));

    m.try_emplace(2, 20);
    m.try_emplace(2, 22);
    std::println("try_emplace 两次后 m[2]={}", m[2]);

    std::println("contains(2)={} contains(9)={}", m.contains(2), m.contains(9));
    try {
        (void)m.at(9);
    } catch (const std::out_of_range& e) {
        std::println("at(9) 抛 out_of_range: {}", e.what());
    }
    std::println("erase(2) 返回 {}", m.erase(2));
    return 0;
}
