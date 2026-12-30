#include <type_traits>
int *a, b;
static_assert(std::is_same_v<decltype(a), int*>);
static_assert(std::is_same_v<decltype(b), int>);
static_assert(std::is_same_v<decltype("x"), const char (&)[2]>);
