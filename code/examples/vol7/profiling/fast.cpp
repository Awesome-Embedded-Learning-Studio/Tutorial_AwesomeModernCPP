#include <cstdint>
#include <cstdio>
#include <string>

[[gnu::noinline]] std::string repeat(char c, std::size_t n) {
    std::string out;
    out.reserve(n);
    for (std::size_t i = 0; i < n; ++i) {
        out.push_back(c);
    }
    return out;
}

int main() {
    std::uint64_t total = 0;
    for (int round = 0; round < 200; ++round) {
        const std::string s = repeat('x', 1'000'000);
        total += s.size();
    }
    std::printf("total %llu\n", static_cast<unsigned long long>(total));
}
