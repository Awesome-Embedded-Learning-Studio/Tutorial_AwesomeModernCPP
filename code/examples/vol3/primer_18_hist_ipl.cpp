// primer_18_hist_ipl.cpp
// 照 IPL 表处理的思路搭一组最小的原语：cons 造格子，取头、取尾、串接，
// 再演示 P-954 要求里的那一条：同一个格子可以同时出现在多张表上。
#include <cstdio>

struct Cell {
    const char* name; // 这里有格子里存的名字
    Cell* next;       // 写着下一格在哪的纸条，最后一格存 nullptr
};

// cons：造一个新格子，name 放数据，next 接上已有的表
Cell* cons(const char* name, Cell* next) {
    return new Cell{name, next};
}

// 取头：表的第一格
Cell* head(Cell* lst) {
    return lst;
}

// 取尾：去掉头之后剩下的部分
Cell* tail(Cell* lst) {
    return lst->next;
}

// 打印一张表
void print_list(const char* label, Cell* p) {
    std::printf("%s:", label);
    for (; p != nullptr; p = p->next) {
        std::printf(" %s", p->name);
    }
    std::printf("\n");
}

int main() {
    // 造一张两个格子的表 (A B)
    Cell* ab = cons("A", cons("B", nullptr));
    print_list("ab", ab);

    // 取头、取尾
    std::printf("head(ab) = %s\n", head(ab)->name);
    print_list("tail(ab)", tail(ab));

    // 串接：再造一格 (C)，走到 ab 的最后一格，把纸条改写给 C
    Cell* c = cons("C", nullptr);
    Cell* p = ab;
    while (p->next != nullptr) {
        p = p->next;
    }
    p->next = c;
    print_list("ab + C", ab);

    // 同一个格子同时出现在两张表上：新表 (Z A B C) 不复制任何格子，
    // Z 的纸条直接指向 ab 的头，后面的格子是共享的
    Cell* z = cons("Z", ab);
    print_list("z", z);
    print_list("ab unchanged", ab);
    return 0;
}
