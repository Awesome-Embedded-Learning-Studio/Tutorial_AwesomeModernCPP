# cppos：在 WSL2 里跑一个 C++23 操作系统

每个 `ch` 目录都是独立的 CMake 工程，您可以任选一站，不必编译前面的代码。咱们在 Linux 里编译，用 QEMU 模拟一块 64 位 RISC-V 开发板（`virt`，单核，128 MiB 内存）。想从空目录亲手写内核，请从[第一次启动 C++ 内核][boot]开始。

## 装工具，试跑第一站

还没装 WSL 的话，在管理员 PowerShell 里运行 `wsl --install -d Ubuntu-24.04`，按提示重启并创建 Linux 用户。以下命令都在 **Ubuntu 24.04 的 Bash** 里执行。

```bash
sudo apt update
sudo apt install build-essential clang-20 lld-20 llvm-20 libclang-rt-20-dev \
    cmake ninja-build qemu-system-misc qemu-system-data gdb-multiarch git nano
export PATH="/usr/lib/llvm-20/bin:$PATH"
command -v clang clang++ ld.lld llvm-objdump qemu-system-riscv64
```

如果找不到 `clang-20`，用 `apt-cache policy clang-20` 检查候选版本，确认软件源启用了 `noble-updates` 和 `universe`。**每次新开终端都要重新执行上面的 `export PATH`**，前四个工具的路径应当以 `/usr/lib/llvm-20/bin/` 开头。

从教程仓库根目录进入本说明所在的目录。若您按第一篇只下载了第一站，请先在仓库根目录运行 `git sparse-checkout add code/volumn_codes/vol8-labs/cppos`。已有完整仓库就跳过这一步。

```bash
cd code/volumn_codes/vol8-labs/cppos
station=ch01-boot
out="$HOME/cppos-lab/build/$station"
cmake -S "$station" -B "$out" -G Ninja
cmake --build "$out"
cmake --build "$out" --target check
cmake --build "$out" --target run
```

`check` 会构建测试并运行。第一站用 CTest 3.28.3 看到的是 `100% tests passed, 0 tests failed out of 2`，4.5.2 显示 `100% tests passed out of 2`。两种写法都表示两项测试全部通过。

再用 `run` 亲自看串口。QEMU 把串口接在当前终端上。第一站不需要另装裸机头文件，您会看到 OpenSBI 固件的启动信息，接着是 `cppos: supervisor online`，然后 QEMU 自动退出。回到的是 Ubuntu 的命令行。

## 第二站到第十三站

留在本说明所在的目录。第一次请联网取一次裸机版 C++ 标准库头文件。脚本只校验并解出头文件，不会安装包里的 GCC。请在脚本成功后执行它末尾打印的 `export`，默认路径如下：

```bash
sudo apt install curl zstd
bash prepare-headers.sh
export CPPOS_RV64_CXX_HEADERS="$HOME/cppos-lab/toolchain/usr/riscv64-elf/include/c++/16.2.0"
```

以后新开终端，请重新执行两个 `export`，不用重新下载。编译 RV64 代码时，工程还会在这个目录下面找 `riscv64-elf/rv64imac/lp64/bits/c++config.h`。别把变量指到 `/usr/include/c++/13` 之类的 Linux 目录，Linux 上跑的测试会另外用本地标准库。

想直接敲命令，可以选第十三站。要换站，改第一行的目录名，从第二行起跟着重跑。

```bash
station=ch13-isolation
out="$HOME/cppos-lab/build/$station"
cmake -S "$station" -B "$out" -G Ninja
cmake --build "$out" --target check
cmake --build "$out" --target run
```

前十一站跑完就关机。第十二、十三站请等 `cppos>` 出来再输入，每次只敲提示符后面的内容，按回车，等下一次提示。下面是第十三站的几行串口记录：

```text
cppos> write probe keep
cppos> cat probe
keep
cppos> write hello no
write: save failed
exit 1
```

`hello` 是程序名，不能用数据文件覆盖。您可以再敲 `hello` 看看它还能不能运行。敲 `exit` 退出当前 shell，最外层退出后内核回收进程并关机。文件只存在于内存里。若改动后一直等不到提示符，可以在运行 QEMU 的终端按 `Ctrl+C` 中断。

| 工程目录 | 在这一站可以试什么 |
| --- | --- |
| [ch01-boot](./ch01-boot/) | 打印启动消息，请固件关机 |
| [ch02-frames](./ch02-frames/) | 借还物理页，检查再借时是否清零 |
| [ch03-sv39](./ch03-sv39/) | 用 C++ 查两棵 Sv39 页表，比较同一虚拟地址的内容 |
| [ch04-user-trap](./ch04-user-trap/) | 启用页表，从用户态用 `ecall` 带回 42 |
| [ch05-elf](./ch05-elf/) | 装载独立的 ELF 程序，读回退出值 |
| [ch06-syscalls](./ch06-syscalls/) | 让 `hello` 请求内核打印一句话 |
| [ch07-processes](./ch07-processes/) | 启动同一个 `worker` 两次，观察两个进程主动让出处理器 |
| [ch08-wait](./ch08-wait/) | 让父进程收过退出码再等一次，检查是否返回 `-1` |
| [ch09-preempt](./ch09-preempt/) | 用定时中断让 `mark` 在 `busy` 循环期间运行 |
| [ch10-ramfs](./ch10-ramfs/) | 从内存目录启动 `ls`、`ps` 和 `mem` |
| [ch11-files](./ch11-files/) | 用 `write` 存文件，让 `cat` 读回来 |
| [ch12-shell](./ch12-shell/) | 在串口敲 `help`、`hello` 和 `exit` |
| [ch13-isolation](./ch13-isolation/) | 敲 `fault` 让一个进程出错，接着再跑 `hello` |

## 用 GDB 停在内核入口

结束 `run` 后，在同一终端执行 `cmake --build "$out" --target debug`。此时 QEMU 暂停，等调试器连接 `127.0.0.1:1234`。一个端口只能供一个调试实例使用。另开同一发行版的 Ubuntu 终端，选和上面相同的工程和构建目录：

```bash
export PATH="/usr/lib/llvm-20/bin:$PATH"
station=ch13-isolation
gdb-multiarch "$HOME/cppos-lab/build/$station/kernel.elf"
```

看到 `(gdb)` 后逐行输入：

```gdb
target remote 127.0.0.1:1234
break *_start
continue
x/i $pc
```

`x/i $pc` 显示处理器接下来要执行的指令。再输入 `continue`，回第一个终端看串口。等 QEMU 退出后，在 GDB 里输入 `quit`。

## 换工具或固件

CMake 会在 `-B` 指定的目录里缓存工具和头文件路径。换编译器或头文件后，请改用没用过的目录，例如 `out="$HOME/cppos-lab/build-llvm20/$station"`，再从 `cmake -S` 那行开始。不必动源代码。

默认用 QEMU 自带的 OpenSBI。如果您另有适用于 RV64 `virt` 的固件，把它的绝对路径传给 CMake，随后再运行 `check` 或 `run`。例如，若固件放在家目录：

```bash
cmake -S "$station" -B "$out" -G Ninja -DCPPOS_SBI="$HOME/fw_dynamic.bin"
cmake --build "$out" --target run
```

恢复默认时重新配置，把最后一个参数换成 `-DCPPOS_SBI=default`。`CPPOS_SBI` 是 CMake 缓存项，只在 Bash 里 `export` 它不会更换固件。

## 实测版本

笔者在同一个 Arch Linux（WSL2）环境里跑了两套组合，第二套用的是单独解出的 Ubuntu 24.04 软件包，没有换到完整的 Ubuntu 系统上重测。两套都用 GCC 16.2.0 的 RV64 裸机头文件，均通过了十三站的全部 72 项测试。

| 工具来源 | Clang / LLD | CMake / Ninja | QEMU / OpenSBI |
| --- | --- | --- | --- |
| Arch Linux | 23.1.7 | 4.5.2 / 1.13.2 | 11.2.0 / 1.8.1 |
| Ubuntu 24.04 软件包，Linux 测试用 GCC 13 头文件 | 20.1.2 | 3.28.3 / 1.11.1 | 8.2.2 / 1.3（显式指定包内固件） |

Arch 下调试用的是 GDB 18.1，笔者另用 GDB-Multiarch 15.1 调试过内核入口、固件调用与用户态陷入。Ubuntu 默认的 Clang 18.1.3 配上述裸机头文件时，第三站编译 `std::span` 报错，所以从第一站就选 LLVM 20。

安装和调试参考：[微软的 WSL 安装说明][wsl]、[Ubuntu 的 Clang 20 软件包][clang]、[QEMU 的 RISC-V 启动说明][virt]、[QEMU 的 GDB 用法][gdb]。

[boot]: ../../../../documents/vol8-domains/operating-system/cppos/ch01-boot/01-first-boot.md
[wsl]: https://learn.microsoft.com/zh-cn/windows/wsl/install
[clang]: https://packages.ubuntu.com/noble-updates/clang-20
[virt]: https://www.qemu.org/docs/master/system/target-riscv.html
[gdb]: https://www.qemu.org/docs/master/system/gdb.html
