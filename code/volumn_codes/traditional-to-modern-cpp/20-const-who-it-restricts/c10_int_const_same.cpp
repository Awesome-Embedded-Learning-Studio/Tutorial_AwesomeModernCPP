#include <type_traits>
int main() {
    static_assert(std::is_same_v<const int*, int const*>);
    return 0;
}
