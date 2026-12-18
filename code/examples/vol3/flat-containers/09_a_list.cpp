// 09-custom-underlying-container 的示例：底层容器换成 list，插入编译过不去

#include <flat_set>
#include <list>

int main() {
    std::flat_set<int, std::less<int>, std::list<int>> s;
    s.insert(1);
    return 0;
}
