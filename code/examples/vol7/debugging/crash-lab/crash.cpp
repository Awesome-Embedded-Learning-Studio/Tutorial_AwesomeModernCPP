#include <cstddef>
#include <iostream>

int first_value(const int* data, std::size_t n) {
    return data[0];
}

int run_report(const int* data, std::size_t n) {
    const int value = first_value(data, n);
    std::cout << "第一项是 " << value << '\n';
    return 0;
}

int main() {
    const int* data = nullptr;
    const std::size_t n = 0;
    return run_report(data, n);
}
