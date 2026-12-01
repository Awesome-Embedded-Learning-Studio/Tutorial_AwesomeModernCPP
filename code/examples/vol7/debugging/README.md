# 卷七第 3 章 调试配套示例：两个有病的小程序

两个程序都是给调试器练手用的，都不用 CMake，直接用带 `-g` 的命令编译。

## vowel-count/：逻辑病

`vowels.cpp` 数一段英文里的元音字母，程序跑起来不报错，只是结果不对（visualization 报 6 个，实际 7 个）。病在 `is_vowel` 漏了一个字母。调试器能做的事：断点设在 `is_vowel`，条件 `c == 'u'`，停下来的那一刻看函数返回什么。

```sh
g++ -std=c++20 -g -O0 -Wall -o vowels vowels.cpp
gdb -q ./vowels
```

## crash-lab/：崩溃

`crash.cpp` 按三层调用传了一个空指针，程序段错误退出，一行输出都没有。调试器能做的事：`run` 停在出错的位置，`bt` 看三层调用栈，`frame 2` 回到空指针的出生地。

```sh
g++ -std=c++20 -g -O0 -Wall -o crash crash.cpp
gdb -q ./crash
```

完整会话记录见文章正文。本机没装 LLDB，LLDB 的命令对照看文章里引的官方对照表。

## advanced/：高级调试篇的五个小程序

core dump、watchpoint、反向调试、多线程、gdbserver 各一个程序，放在 [advanced/](advanced/)，编译命令和每个程序要演示什么见那里的 README。
