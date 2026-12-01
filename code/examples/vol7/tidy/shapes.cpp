#include <cstdio>
#include <memory>
#include <string>
#include <vector>

class Base {
  public:
    virtual ~Base() = default;
    virtual std::string name() const { return "base"; }
};

class Circle : public Base {
  public:
    std::string name() const { return "circle"; } // 缺 override
};

class Collection {
  public:
    void load(const std::vector<std::string>& rows) {
        for (auto row : rows) { // 按值拷贝每个 string
            items_.push_back(row);
        }
    }

  private:
    std::vector<std::string> items_;
};

int main() {
    Base* shape = new Circle(); // 裸 new + 裸指针
    std::printf("%s\n", shape->name().c_str());
    delete shape;

    const std::vector<std::string> rows = {"a", "b"};
    Collection c;
    c.load(rows);
    return 0;
}
