#include "tasks.hpp"

#if __has_include("viewer.hpp")
#    include "viewer.hpp"
int main() {
    Viewer view;
    return check_viewer(view);
}
#else
int main() {
    for (auto task : tasks)
        std::cout << task.label << ' ' << task.percent << "%\n";
    std::cout << "仅展示模拟数据，请实现 viewer.hpp 再验收。\n";
    return 77;
}
#endif
