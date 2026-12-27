#include <iostream>

int main() {
    std::cout << "10/10\r9/9\x1b[K\n";
    std::cout << "\x1b[3;5H" << "CppTUI" << '\n';
}
