#include <climits>
#include <cstdio>
#include <type_traits>
int main() {
    std::printf("CHAR_MIN=%d signed=%d\n", CHAR_MIN, std::is_signed_v<char>);
}
