#include <cstdio>
#include <iterator>
#include <type_traits>

void adjusted(int a[]) {
    static_assert(std::is_same_v<decltype(a), int*>);
    std::printf("pointer: bytes=%zu extent=%zu\n", sizeof a, std::extent_v<decltype(a)>);
#ifdef SIZE_POINTER
    (void)std::size(a);
#endif
}

void f(int (&a)[5]) {
    using Array = std::remove_reference_t<decltype(a)>;
    std::printf("reference: bytes=%zu size=%zu raw_extent=%zu extent=%zu\n", sizeof a, std::size(a),
                std::extent_v<decltype(a)>, std::extent_v<Array>);
}

int main() {
    int a[5] = {1, 2, 3, 4, 5};
    std::printf("caller: bytes=%zu size=%zu extent=%zu\n", sizeof a, std::size(a),
                std::extent_v<decltype(a)>);
    adjusted(a);
    f(a);
#ifdef OTHER_BOUND
    int b[4]{};
    f(b);
#endif
}
