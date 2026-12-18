// 栈的来历复现：拿一端进出的栈记住括号嵌套的层数。
// 编译：g++ -std=c++23 -O2 primer_19_hist_stack.cpp -o primer19
#include <iostream>
#include <string>
#include <vector>

int main() {
    const std::string expr = "(a + (b * (c - d))) + e";
    std::vector<int> keller; // Bauer 与 Samelson 管它叫 Keller，地窖
    int depth = 0;

    std::cout << "expr: " << expr << "\n";
    for (char c : expr) {
        if (c == '(') {
            ++depth;
            keller.push_back(depth);
            std::cout << "read '(' push " << depth << "   top = " << keller.back() << "\n";
        } else if (c == ')') {
            std::cout << "read ')' pop  " << keller.back() << "   top = ";
            keller.pop_back();
            if (keller.empty()) {
                std::cout << "empty\n";
            } else {
                std::cout << keller.back() << "\n";
            }
        }
    }
    std::cout << "nesting balanced: " << (keller.empty() ? "yes" : "no") << "\n";
    return 0;
}
