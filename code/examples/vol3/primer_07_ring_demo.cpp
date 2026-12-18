// primer_07_ring_demo.cpp
// 容量 8 的环形缓冲区（牺牲一格区分空和满）：入队 1 到 6，出队两次，再入队 7 到 10，每步打印
// head、tail 和整个物理数组

// 实验一：容量 8 的环形缓冲区，牺牲一个格子区分空与满，每步打印下标与物理数组
#include <cstdio>

constexpr int N = 8;
int buf[N];
int head = 0, tail = 0;

bool full() {
    return (tail + 1) % N == head;
}
bool push(int v) {
    if (full())
        return false;
    buf[tail] = v;
    tail = (tail + 1) % N;
    return true;
}
void pop() {
    head = (head + 1) % N;
}

void show(const char* tag) {
    std::printf("%-9s head=%d tail=%d  [", tag, head, tail);
    for (int i = 0; i < N; ++i) {
        bool occupied = head < tail ? (i >= head && i < tail) : (i >= head || i < tail);
        std::printf(" %c", occupied ? '0' + buf[i] % 10 : '.');
    }
    std::printf(" ]\n");
}

int main() {
    int v = 1;
    for (int i = 0; i < 6; ++i, ++v) {
        std::printf("push %2d  ", v);
        push(v);
        show("");
    }
    pop();
    pop();
    std::printf("pop x2\n");
    show("after pop");
    for (int i = 0; i < 4; ++i, ++v) {
        std::printf("push %2d  ", v);
        push(v);
        show("");
    }
    return 0;
}
