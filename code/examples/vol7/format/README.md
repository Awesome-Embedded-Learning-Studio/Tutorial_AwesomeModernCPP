# 卷七第 5 章 格式化与自动化配套示例

`messy.cpp` 是一段没排版的代码，`messy.formatted.cpp` 是同一份代码过完 `clang-format` 之后的样子，两个文件的差异就是格式化工具做的事。`dot-clang-format.example` 是`code/.clang-format` 的副本（点开头文件名在网页上不显示，这里改名存档）。

## 跑法

```sh
# 把乱文件格式化（结果写到标准输出）
clang-format --style=file messy.cpp
# 就地写回
clang-format -i messy.cpp
# 只检查不改（配 --Werror 有违规就报非零退出码）
clang-format --style=file messy.cpp --dry-run --Werror
```

`--style=file` 让 clang-format 从源码目录向上查找 `.clang-format` 配置。
