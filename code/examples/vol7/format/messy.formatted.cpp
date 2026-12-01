// 一段没排版的代码：缩进乱、空格随意、一行塞太多
#include <cstdio>
#include <string>
#include <vector>
class Inventory {
  public:
    void add(const std::string& name, int count) {
        items.push_back({name, count});
        total += count;
    }
    int total() const { return total; }

  private:
    std::vector<std::pair<std::string, int>> items;
    int total = 0;
};
int main() {
    Inventory inv;
    inv.add(std::string("apple"), 3);
    inv.add(std::string("banana"), 7);
    std::printf("total %d\n", inv.total());
    return 0;
}
