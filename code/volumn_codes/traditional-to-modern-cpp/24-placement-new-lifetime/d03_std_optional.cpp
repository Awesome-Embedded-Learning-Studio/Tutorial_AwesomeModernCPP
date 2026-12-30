// std::optional 是 placement new 的封装，生存期由 engage/disengage 管
#include <cstdio>
#include <optional>
#include <string>

struct Tracer {
    std::string name;
    explicit Tracer(const char* n) : name(n) { std::printf("  construct %s\n", name.c_str()); }
    ~Tracer() { std::printf("  destruct  %s\n", name.c_str()); }
};

int main() {
    std::optional<Tracer> opt; // 没有对象，只有原始内存
    std::puts("default constructed: no Tracer");
    opt.emplace("first"); // 生存期开始
    std::puts("after emplace: Tracer lives in opt");
    opt.reset(); // 生存期结束
    std::puts("after reset: no Tracer");
    opt.emplace("second");
    opt = std::nullopt; // 另一种销毁
    std::puts("after nullopt: no Tracer");
    return 0;
}
