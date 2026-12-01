#include "greet.h"

std::string greet(const std::string& name) {
    const std::string hello = "你好，";
    // 名字以句点结尾的当作缩写，句尾不加感叹号。ends_with 是 C++20 才有的。
    if (name.ends_with('.')) {
        return hello + name;
    }
    return hello + name + "！";
}
