#include <cerrno>
#include <cstdio>
#include <expected>
#include <system_error>
extern "C" int read_config_errno(const char* path);
int read_config_throw(const char* path) {
    int v = read_config_errno(path);
    if (v < 0)
        throw std::system_error(errno, std::generic_category());
    return v;
}
std::expected<int, int> read_config_expected(const char* path) {
    int v = read_config_errno(path);
    if (v < 0)
        return std::unexpected(errno);
    return v;
}
int main(int argc, char** argv) {
    if (argc != 2)
        return 1;
    const char* path = argv[1];
    // begin throw
    try {
        (void)read_config_throw(path);
    } catch (const std::system_error& e) {
        std::printf("throw=%d\n", e.code().value());
    }
    // end throw
    // begin expected
    auto r = read_config_expected(path);
    if (!r)
        std::printf("expected=%d\n", r.error());
    // end expected
    try {
        (void)r.value();
    } catch (const std::bad_expected_access<int>& e) {
        std::printf("value() error=%d\n", e.error());
    }
    return !r && r.error() == ENOENT ? 0 : 1;
}
