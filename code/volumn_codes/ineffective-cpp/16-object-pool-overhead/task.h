#pragma once

struct Task {
    int id;
    int data[14]; // 60 字节(4+56，对齐 4)
};

void consume(Task* p, int t);
