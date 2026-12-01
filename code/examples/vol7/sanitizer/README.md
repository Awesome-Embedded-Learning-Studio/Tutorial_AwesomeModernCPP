# 卷七第 5 章 Sanitizer 配套示例

两个小程序各埋一类 Sanitizer 能抓、编译器和普通运行都不报的问题。

## 文件

- `heapbug.cpp`：`new int[4]` 之后读 `data[4]`，越界一格。裸跑打出垃圾值 `0`、退出码 0；开 `-fsanitize=address` 重跑，ASan 报 `heap-buffer-overflow`，退出码 1。
- `ubbug.cpp`：`INT_MAX + 1` 有符号溢出，是未定义行为。`-O2` 裸跑回绕成 `-2147483648`；开 `-fsanitize=undefined` 报 `signed integer overflow`；加 `-fno-sanitize-recover=all` 则报完即停（退出码 1），不加就报完接着跑。

## 跑法

```sh
# 裸跑对照（heapbug）
g++ -std=c++20 -O0 heapbug.cpp -o heapbug && ./heapbug
# 开 ASan
g++ -std=c++20 -O0 -fsanitize=address heapbug.cpp -o heapbug_asan && ./heapbug_asan
# ubbug 裸跑（-O2，看回绕）
g++ -std=c++20 -O2 ubbug.cpp -o ubbug && ./ubbug
# 开 UBSan（报错即停）
g++ -std=c++20 -O0 -fsanitize=undefined -fno-sanitize-recover=all ubbug.cpp -o ubbug_ubsan && ./ubbug_ubsan
# 开 UBSan（默认 recover，报完接着跑）
g++ -std=c++20 -O0 -fsanitize=undefined ubbug.cpp -o ubbug_recover && ./ubbug_recover
```

完整输出对照见正文。
