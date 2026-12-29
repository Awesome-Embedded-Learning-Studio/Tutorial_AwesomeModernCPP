#include <poll.h>
#include <termios.h>
#include <unistd.h>

#include <iostream>

int main() {
    termios saved{};
    if (tcgetattr(0, &saved) != 0) {
        std::cerr << "需要交互终端\n";
        return 1;
    }
    auto raw = saved;
    cfmakeraw(&raw);
    std::cout << "按一个键，或等三秒。\n" << std::flush;
    if (tcsetattr(0, TCSANOW, &raw) != 0)
        return 1;
    pollfd        input{0, POLLIN, 0};
    unsigned char byte{};
    const bool    got = poll(&input, 1, 3000) > 0 && read(0, &byte, 1) == 1;
    if (tcsetattr(0, TCSANOW, &saved) != 0)
        return 1;
    if (got)
        std::cout << "byte=" << static_cast<int>(byte) << '\n';
    else
        std::cout << "没有读到字节\n";
}
