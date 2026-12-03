# 卷七第 3 章 高级调试配套示例

五个小程序，各对着正文里的一种调试手段。都用 `-g -O0` 编译，不用 CMake。命令在各自小节里。

## report.cpp：崩溃之后留下现场

四条记录，前三条正常，第四条 `values` 是空指针。`summarize` 解引用 `r.values[0]` 时段错误退出。正文用它演示 core dump：崩溃那一刻把内存和寄存器留下来，事后拿 gdb 打开，不用重新跑一遍。

```sh
g++ -std=c++20 -g -O0 -Wall -o report report.cpp
./report
```

本机（WSL2）的 `core_pattern` 把 core 交给 `/usr/lib/systemd/systemd-coredump`。这个程序在，socket 也在听，但内核日志报 `pipe failed`，`coredumpctl` 没有记录。正文因此用 gdb 的 `generate-core-file` 留现场，再把 core 文件单独打开。

## watch.cpp：谁写了 total

`main` 里给 `total` 赋了两次值，`audit` 里还有一次。`watch total` 之后连续 `continue`，前两次停在明摆着的赋值行，第三次停在 `audit` 里。

```sh
g++ -std=c++20 -g -O0 -Wall -o watch watch.cpp
gdb -q ./watch
```

## history.cpp：往回走

三个 `add` 把 `total` 加到 12。正文用它演示 `record full` 之后的 `reverse-step` 和 `reverse-continue`：程序走到末尾，再一步一步倒回去。

```sh
g++ -std=c++20 -g -O0 -Wall -o history history.cpp
gdb -q ./history
```

## threads.cpp：两个线程争一把锁

两个线程进 `bump` 报到，等主线程放行后一起抢锁；抢到锁的线程在锁里睡 100 毫秒，另一条就在 `std::mutex::lock` 上等。断点设在 `shared += 1`（第 19 行），停住时一个握着锁在循环里，另一个卡在 `std::mutex::lock`。

```sh
g++ -std=c++20 -g -O0 -Wall -pthread -o threads threads.cpp
gdb -q ./threads
```

## remote.cpp：交给 gdbserver

一个十次累加的小循环，正文用它演示开发机和目标机分开的调试：目标机上跑 `gdbserver`，开发机上用 gdb 的 `target remote` 连过去。正文的会话在同一台电脑上用回环地址走了一遍；真到板子上，把程序换成给板子编出来的，`sysroot` 指到板上的库目录，GDB 换成交叉版。

```sh
g++ -std=c++20 -g -O0 -Wall -o remote remote.cpp
gdbserver :1235 ./remote
gdb -q ./remote
```

在 gdb 里 `set sysroot /` 之后 `target remote :1235`，后面的断点和单步和本地调试一样。

完整会话记录见文章正文。
