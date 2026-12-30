#include <algorithm>
#include <concepts>
#include <cstdio>
#include <format>

template <class First, class... Rest>
    requires std::same_as<First, int> && (std::same_as<Rest, int> && ...)
int max_list(First first, Rest... rest) {
    ((first = std::max(first, rest)), ...);
    return first;
}

int main() {
    int best = max_list(3, 7, 9);
    auto text = std::format("max={:d}", best);
    std::printf("C++: %s length=%zu\n", text.c_str(), text.size());
#ifdef WRONG_TYPE
    return max_list(3, 7.5);
#elif defined(WRONG_FORMAT)
    (void)std::format("{:d}", "bad");
#endif
}
