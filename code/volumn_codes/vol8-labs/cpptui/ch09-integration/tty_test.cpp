#include <fcntl.h>
#include <poll.h>
#include <signal.h>
#include <termios.h>
#include <unistd.h>

#include <algorithm>
#include <chrono>
#include <cstdlib>
#include <iostream>
#include <string>
#include <sys/ioctl.h>
#include <sys/wait.h>

bool check(char key, const char* executable) {
    int master = posix_openpt(O_RDWR | O_NOCTTY);
    if (master < 0 || grantpt(master) || unlockpt(master))
        return false;
    auto name = ptsname(master);
    if (!name)
        return false;
    int     slave = open(name, O_RDWR | O_NOCTTY);
    winsize size{8, 30, 0, 0};
    termios before{}, after{};
    if (slave < 0 || ioctl(slave, TIOCSWINSZ, &size) || tcgetattr(slave, &before))
        return false;
    auto pid = fork();
    if (pid < 0)
        return false;
    if (pid == 0) {
        close(master);
        if (dup2(slave, 0) < 0 || dup2(slave, 1) < 0)
            _exit(126);
        close(slave);
        execl(executable, executable, static_cast<char*>(nullptr));
        _exit(127);
    }
    using namespace std::chrono;
    auto        end = steady_clock::now() + seconds(3);
    std::string bytes;
    bool        sent = false, exited = false;
    int         status = 0;
    while (steady_clock::now() < end) {
        pollfd input{master, POLLIN, 0};
        if (poll(&input, 1, 30) > 0) {
            char buffer[4096];
            auto n = read(master, buffer, sizeof buffer);
            if (n <= 0)
                break;
            bytes.append(buffer, n);
            if (!sent && bytes.contains("\x1b[?1006h"))
                sent = write(master, &key, 1) == 1;
        }
        if (!exited)
            exited = waitpid(pid, &status, WNOHANG) == pid;
        if (exited && bytes.contains("\x1b[?1049l"))
            break;
    }
    if (!exited) {
        kill(pid, SIGKILL);
        waitpid(pid, &status, 0);
    }
    bool restored = tcgetattr(slave, &after) == 0 && before.c_lflag == after.c_lflag &&
                    before.c_iflag == after.c_iflag && before.c_oflag == after.c_oflag &&
                    before.c_cflag == after.c_cflag && std::ranges::equal(before.c_cc, after.c_cc);
    close(slave);
    close(master);
    return restored && sent && exited && WIFEXITED(status) && WEXITSTATUS(status) == 0 &&
           bytes.contains("\x1b[?1006l") && bytes.contains("\x1b[?25h") &&
           bytes.contains("\x1b[?1049l");
}

int main(int argc, char** argv) {
    const char* executable = argc > 1 ? argv[1] : "./tui";
    if (!check('Q', executable) || !check('\x03', executable))
        return 1;
    std::cout << "Q and Ctrl+C: restored\n";
}
