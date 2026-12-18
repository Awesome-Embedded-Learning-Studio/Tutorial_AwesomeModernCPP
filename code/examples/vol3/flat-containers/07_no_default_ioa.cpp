// 07-flat-map-vs-map-differences 的示例：绕开默认构造的三条插入和访问路径

#include <flat_map>
#include <print>

struct NoDefault {
    int v;
    explicit NoDefault(int x) : v(x) {}
};

int main() {
    std::flat_map<int, NoDefault> m;
    auto [it, ok] = m.insert_or_assign(1, NoDefault(7));
    std::println("ok={} v={}", ok, it->second.v);
    m.at(1) = NoDefault(8);
    m.try_emplace(2, NoDefault(9));
    std::println("at(1)={} at(2)={}", m.at(1).v, m.at(2).v);
}
