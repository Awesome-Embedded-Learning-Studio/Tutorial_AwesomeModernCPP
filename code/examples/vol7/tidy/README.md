# 卷七第 5 章 静态分析配套示例

三个小文件给 clang-tidy 练手，各埋了静态分析能抓、编译器不报的问题。

## 文件

- `dangle.cpp`：`string_view` 绑到临时 `string` 上，悬空。直接编译运行这一次碰巧打出 `hello`，静态分析不用运行就报 `bugprone-dangling-handle`。
- `shapes.cpp`：`Circle::name` 缺 `override`（基类签名一改就悄悄失联），`load` 的 range-for 按值拷贝每个 `string`。
- `bugs.cpp`：`char narrowed = small` 把 300 塞进 `char`，`bugprone-narrowing-conversions` 会报。

## 跑法

```sh
clang-tidy dangle.cpp --checks='-*,bugprone-*,clang-analyzer-*' -- -std=c++20
clang-tidy shapes.cpp --checks='-*,modernize-*,performance-*,bugprone-*' -- -std=c++20
clang-tidy bugs.cpp --checks='-*,bugprone-*' -- -std=c++20
```

CMake 工程里 `set(CMAKE_EXPORT_COMPILE_COMMANDS ON)` 导出 `compile_commands.json`，clang-tidy 用 `-p build` 就能带全编译参数。

进示例目录照上面的命令跑，完整输出与正文贴的一致，行号与警告名可以对上。
