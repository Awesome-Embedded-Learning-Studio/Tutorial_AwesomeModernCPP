#include <iostream>
#include <string>

std::string status(int visible, int total) {
    return "通道  " + std::to_string(visible) + '/' + std::to_string(total);
}

int main() {
    std::cout << "\x1b[1;7m SPI \x1b[0m\n\n";
    std::cout << status(3, 4) << '\n';
    for (std::string label : {"SCK", "时钟"}) {
        label.resize(8, ' ');
        std::cout << label << "[x]\n";
    }
}
