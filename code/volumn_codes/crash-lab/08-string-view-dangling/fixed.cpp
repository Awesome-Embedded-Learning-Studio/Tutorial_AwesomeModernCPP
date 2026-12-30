// 06 - string_view 接了一个临时 string 的修法
//
// 思路:string_view 只是借用,不拥有字符。被借的那份 string 必须是一个有名字的对象,
// 而且活得比借用它的 string_view 久。

#include <cstdio>
#include <string>
#include <string_view>
#include <vector>

// 修法一:给 string 一个名字,再用 string_view 去借,销毁顺序就有保证了
static void fix_named_owner() {
    std::string owner = "hi";    // 有名字的 string,离开作用域才销毁
    std::string_view sv = owner; // 借用
    std::printf("fix 1: sv = [%.*s], still alive after the statement\n",
                static_cast<int>(sv.size()), sv.data());
}

// 修法二:函数要交出一段文本时,返回拥有字符的 string,不返回 string_view
static std::string make_text() {
    return "hi";
}

// 修法三:确实要返回一段借用时,让调用方把拥有者传进来,函数只往里写
static std::string_view borrow_from(const std::string& owner) {
    return std::string_view{owner}.substr(0, 2);
}

int main() {
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    fix_named_owner();

    std::string text = make_text();
    std::string_view sv = text;
    std::printf("fix 2: function hands out an owner, sv = [%.*s]\n", static_cast<int>(sv.size()),
                sv.data());

    std::vector<std::string> owners{"hello", "world"};
    std::string_view part = borrow_from(owners[0]);
    std::printf("fix 3: borrow with the owner in sight, part = [%.*s]\n",
                static_cast<int>(part.size()), part.data());

    std::printf("every view has its owner alive, exit code will be 0\n");
    return 0;
}
