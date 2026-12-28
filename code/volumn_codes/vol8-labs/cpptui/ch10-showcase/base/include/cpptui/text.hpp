#pragma once

#include <string>
#include <string_view>

namespace cpptui {

inline constexpr int kNarrowColumns = 1;
inline constexpr int kWideColumns   = 2;

/// 一个终端字素可以包含多个码点。text 拥有自己的 UTF-8 字节。
struct Glyph {
    std::string text;
    int         columns{};
};

/// 取走开头的一个字素，占一列或两列。只有空输入返回空串和零列。
/// 控制字符、非法字节和孤立的组合标记替换成单列的 U+FFFD。
/// 只合并常见的组合音标、旗帜和 emoji 序列，不覆盖所有 Unicode 字素边界。
[[nodiscard]] Glyph NextGlyph(std::string_view& remaining);

/// 按 NextGlyph 的规则计算单行列宽，宽度超过 int 上限时返回该上限。
[[nodiscard]] int TextWidth(std::string_view text);

}  // namespace cpptui
