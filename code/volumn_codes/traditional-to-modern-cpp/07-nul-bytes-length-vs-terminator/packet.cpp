#include <cstdio>
#include <string_view>

int main() {
    char data[sizeof "ab\0cd"]{};
    auto n = std::fread(data, 1, sizeof data - 1, stdin);
    if (n != sizeof data - 1 || std::ferror(stdin))
        return 1;
    std::string_view text(data);
    std::string_view bytes(data, n);
    std::string_view other("ab\0cX", 5);
    std::printf("C++: text=%zu bytes=%zu tail=%c equal=%d\n", text.size(), bytes.size(),
                bytes.back(), bytes == other);
}
