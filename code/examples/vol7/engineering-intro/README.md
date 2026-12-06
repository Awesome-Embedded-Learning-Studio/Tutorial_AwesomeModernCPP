# 卷七开篇配套示例：从一个文件到一个工程

每个目录是问候程序 `greet` 从一个文件到一个工程的过程中的一个快照。第一个目录是起点，后面五个对应开篇《从一个文件到一个工程》里长大的五步。目录名开头的数字是文章里的顺序。所有命令都在对应目录里运行。

构建产物（`a.out`、`hello`、`*.o`、`*.a`、`*.so`）不要提交。

| 目录 | 这一步多出来的东西 | 怎么构建 |
| --- | --- | --- |
| `01-single-file/` | 一个源文件 | `g++ main.cpp -o hello` |
| `02-many-files/` | 头文件进了 `include/`，函数挪到另一个源文件 | `g++ -Iinclude main.cpp greet.cpp -o hello` |
| `03-using-a-library/` | 用库：自己打包的 `libgreet.a`，以及系统里的 fmt | 见下文 |
| `04-another-machine/` | 三个源文件，与 02 相同，另有一份 `Makefile` 供篇二讲构建用 | `make` |
| `05-more-people/` | 一个手写的检查程序 `test_greet.cpp` | 见下文 |
| `06-delivery/` | 可执行文件带着对外部库的依赖 | 见下文 |

## 03-using-a-library

```sh
# 把 greet 打包成静态库
cd greet && g++ -Iinclude -c src/greet.cpp -o greet.o && ar rcs libgreet.a greet.o
# 用这个库
cd ../app && g++ -I../greet/include main.cpp -L../greet -lgreet -o app && ./app
# 用系统里的 fmt
cd ../fmt_demo && g++ main.cpp -lfmt -o fmt_demo && ./fmt_demo
```

`fmt_demo` 需要系统装有 fmt，头文件在 `/usr/include/fmt`，库是 `libfmt.so`。

## 05-more-people

```sh
g++ -std=c++20 -Wall -Wextra -Iinclude main.cpp greet.cpp -o hello
g++ -std=c++20 -Wall -Wextra -Iinclude test_greet.cpp greet.cpp -o test_greet
./hello && ./test_greet
```

`test_greet` 在结果正确时输出 `greet: ok` 并以 0 退出，结果不对时输出期望值和实际值并以 1 退出。

## 06-delivery

```sh
g++ -std=c++20 -Wall -Wextra -Iinclude main.cpp greet.cpp -o hello
ldd hello
# 换成共享库
g++ -std=c++20 -Iinclude -fPIC -shared greet.cpp -o libgreet.so
g++ -std=c++20 -Iinclude main.cpp -L. -lgreet -o app_dyn
LD_LIBRARY_PATH=. ./app_dyn
```

`app_dyn` 运行时要能找到 `libgreet.so`。只把 `app_dyn` 拷到别的目录、不带 `libgreet.so`，运行时会报 `error while loading shared libraries: libgreet.so`。

## 实测环境

GCC 16.2.1、Clang 23.1.3、GNU Make 4.4.1、fmt 12.2.0，Linux x86_64（WSL2）。`04-another-machine/greet.cpp` 用到了 C++20 的 `std::string::ends_with`，所以要 `-std=c++20`。GCC 16 默认就是 C++20，Clang 23 默认是 C++17。
