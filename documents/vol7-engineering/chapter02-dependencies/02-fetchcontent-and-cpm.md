---
title: "FetchContent 与 CPM.cmake"
description: "把拉取路走完整：GIT_TAG 怎么把版本固定在声明里，_deps 的 stamp 目录凭什么让二次 configure 不重拉，CPM_SOURCE_CACHE 的共享缓存多省了什么，两条写法怎么挑"
chapter: 7
order: 2
tags:
  - host
  - cpp-modern
  - intermediate
  - CMake
difficulty: intermediate
platform: host
cpp_standard: [20]
reading_time_minutes: 18
prerequisites:
  - "vol7 ch02 01: 包管理全景"
related:
  - "CMake 是什么——构建系统生成器的两段式流水线"
  - "一个 C++ 项目从写完到交付"
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# FetchContent 与 CPM.cmake

上一篇咱们把拉取路看了一眼：FetchContent 用一段声明加一句 `FetchContent_MakeAvailable` 把 fmt 拉进构建树，CPM 一行办完同一件事，configure 的时候拉，构建的时候编，`_deps` 里三个目录各住各的，第二次 configure 0.1 秒收场。地图有了，本篇把拉取路走完整。走完整的标准说具体一点：您能把示例里的依赖换成别的版本，能解释每一步发生了什么，别的库照着同一副写法接进来。

走完整要靠一句手册承诺打底：`FetchContent_MakeAvailable` 保证声明的依赖填充到位，要么靠更早的一次调用，要么它自己动手填充。英文原文在[上一篇][landscape] 的二次 configure 一段，本篇不重贴。咱们这一篇的三个问题，就从这句承诺往下问。

- 版本怎么固定下来。GIT_TAG 写 tag 和写提交哈希是不是一回事，不写 GIT_TAG 会怎样，改了那一行再 configure 会怎样。
- 不重拉的凭据放在哪。第二次 configure 0.1 秒完事，CMake 依据什么判定不用再碰网络，改了标签又依据什么判定要重拉。
- CPM 多给了什么。一行式的差别在写法，真正的新东西是跨工程的下载缓存。

三个问题各配一组实测记录。固定版本用三份工程，每份只动 GIT_TAG 那一行。凭据用一份完整副本，加上一次改标签。缓存用两个工程，共享一个缓存目录。记录都出自同一台电脑，GCC 16.2.1，CMake 4.4.4，Ninja 1.13.2，git 2.56.0，跟上一篇那些输出同一套环境。您手里有示例目录，这些实验都能照着重做。

## 把版本固定在 GIT_TAG 上

示例工程 fetchcontent-demo 的 CMakeLists.txt（全文[上一篇][landscape]），声明段写着 `GIT_TAG 12.2.1`，取的是 fmt 仓库里打着的 12.2.1 标签。这一行还能怎么写，咱们用三份工程试：一份保持 tag 不动，一份换成 tag 指向的提交哈希，一份整个不写。三份是示例的变体，工程名分别叫 tag_pin、hash_pin、no_tag，可执行都叫 pin_demo，运行只打印一行版本号。记录里 configure 和 git 的命令带着 `cmake -E chdir` 前缀，意思是进那个目录再执行后面的命令，咱们照录。

tag_pin 的 configure 顺利走完，用了 4.6 秒，咱们看节选（编译器摸底的六行省掉了，那六行每个工程都打一遍）：

```terminal
$ cmake -E chdir tag_pin cmake -B build -G Ninja
-- {fmt} version: 12.2.1
-- Build type:
-- Configuring done (4.6s)
-- Generating done (0.0s)
-- Build files have been written to: /tmp/pkg-pin3.PlLnsE/tag_pin/build
```

configure 走完，fmt 的源码已经在构建树里了。咱们进它的 `build/_deps/fmt-src` 问 git：现在检出的提交是哪一个，最近的标签叫什么。git 命令带着 `-C build/_deps/fmt-src`，意思是把 git 指到那个目录里的仓库再执行，和 cd 进去再敲是同一个效果，后文咱们照录不省略。

```terminal
$ cmake -E chdir tag_pin git -C build/_deps/fmt-src rev-parse HEAD
208219daff58f2a7438f6931cc2ddc358acf33ef

$ cmake -E chdir tag_pin git -C build/_deps/fmt-src describe --tags
12.2.1
```

咱们把两条问答各自说清。`rev-parse HEAD` 问的是这个仓库现在停在哪个提交上，git 答了一串 40 位的十六进制哈希。`describe --tags` 问的是从当前提交往回走，够得着的标签叫什么，git 答 12.2.1。两条合起来，名字和位置就对上了号：tag 是仓库里打着的名字，给人读的，它底下是一个具体的提交，12.2.1 底下就是那串哈希指着的提交。构建是七步：

```terminal
$ cmake --build tag_pin/build
[1/7] Building CXX object _deps/fmt-build/CMakeFiles/fmt-c.dir/src/fmt-c.cc.o
[2/7] Building CXX object CMakeFiles/pin_demo.dir/main.cpp.o
[3/7] Building CXX object _deps/fmt-build/CMakeFiles/fmt.dir/src/os.cc.o
[4/7] Building CXX object _deps/fmt-build/CMakeFiles/fmt.dir/src/format.cc.o
[5/7] Linking CXX static library _deps/fmt-build/libfmt.a
[6/7] Linking CXX static library _deps/fmt-build/libfmt-c.a
[7/7] Linking CXX executable pin_demo
```

咱们运行它，输出一行：

```terminal
$ tag_pin/build/pin_demo
FMT_VERSION 120201
```

hash_pin 把 GIT_TAG 换成同一串哈希。咱们把两种写法摆在一起，差别就一行：

```cmake
GIT_TAG 12.2.1
GIT_TAG 208219daff58f2a7438f6931cc2ddc358acf33ef
```

第二行的哈希，就是咱们刚才 rev-parse 报出来的同一串。configure 的输出和 tag_pin 那一回只差两处，耗时从 4.6 秒变成 2.4 秒，路径里的工程名从 tag_pin 换成 hash_pin：

```terminal
$ cmake -E chdir hash_pin cmake -B build -G Ninja
-- {fmt} version: 12.2.1
-- Build type:
-- Configuring done (2.4s)
-- Generating done (0.0s)
-- Build files have been written to: /tmp/pkg-pin3.PlLnsE/hash_pin/build
```

咱们再问一次 git：

```terminal
$ cmake -E chdir hash_pin git -C build/_deps/fmt-src rev-parse HEAD
208219daff58f2a7438f6931cc2ddc358acf33ef
```

还是同一个提交。hash_pin 的构建也是七步，运行也报 `FMT_VERSION 120201`，和 tag_pin 分不出差别。写 tag 和写它指向的提交哈希，GIT_TAG 两种写法都认，拉下来的、编出来的、跑出来的都一样。另有一笔：两份 configure 内容只差一行，耗时差了近一倍，网络的事，咱们不拿它下判断。

写哪种，看您要什么：要可读，写 tag，读声明的人一眼知道版本。要精确到提交本身，写哈希。fmt 的 12.2.1 底下就是那串哈希。

no_tag 把 GIT_TAG 整个去掉，别的原样。咱们 configure 一遍，开场就出事（输出节选，摸底的六行省掉了）：

```terminal
$ cmake -E chdir no_tag cmake -B build -G Ninja
[1/9] Creating directories for 'fmt-populate'
[1/9] Performing download step (git clone) for 'fmt-populate'
Cloning into 'fmt-src'...
fatal: invalid reference: master
CMake Error at fmt-subbuild/fmt-populate-prefix/tmp/fmt-populate-gitclone.cmake:66 (message):
  Failed to checkout tag: 'master'


FAILED: [code=1] fmt-populate-prefix/src/fmt-populate-stamp/fmt-populate-download /tmp/pkg-pin3.PlLnsE/no_tag/build/_deps/fmt-subbuild/fmt-populate-prefix/src/fmt-populate-download
cd /tmp/pkg-pin3.PlLnsE/no_tag/build/_deps && /usr/sbin/cmake -DCMAKE_MESSAGE_LOG_LEVEL=VERBOSE -P /tmp/pkg-pin3.PlLnsE/no_tag/build/_deps/fmt-subbuild/fmt-populate-prefix/tmp/fmt-populate-gitclone.cmake && /usr/sbin/cmake -E touch /tmp/pkg-pin3.PlLnsE/no_tag/build/_deps/fmt-subbuild/fmt-populate-prefix/src/fmt-populate-stamp/fmt-populate-download
ninja: build stopped: subcommand failed.

CMake Error at /usr/share/cmake/Modules/FetchContent.cmake:1933 (message):
  Build step for fmt failed: 1
Call Stack (most recent call first):
  /usr/share/cmake/Modules/FetchContent.cmake:1622 (__FetchContent_populateSubbuild)
  /usr/share/cmake/Modules/FetchContent.cmake:2160:EVAL:2 (__FetchContent_doPopulation)
  /usr/share/cmake/Modules/FetchContent.cmake:2160 (cmake_language)
  /usr/share/cmake/Modules/FetchContent.cmake:2401 (__FetchContent_Populate)
  CMakeLists.txt:11 (FetchContent_MakeAvailable)


-- Configuring incomplete, errors occurred!
```

咱们顺着读。`[1/9]` 两行是拉取小工程的步骤输出，编号是 Ninja 的进度标记，下一节还会用到。`Cloning into 'fmt-src'...` 说明克隆在跑，随后 git 报了 `fatal: invalid reference: master`，master 不是它认识的引用。CMake 接着把失败摆出来：`Failed to checkout tag: 'master'`，检出 tag master 失败。FAILED 打头的一段把失败的目标和实际执行的命令抄录出来，ninja 停工。Call Stack 指回 CMakeLists.txt 第 11 行，正是 `FetchContent_MakeAvailable(fmt)` 那一句，失败从它一路上抛。最后 `Configuring incomplete, errors occurred!`，configure 以失败收场。

为什么偏偏是 master？咱们去手册里找答案。FetchContent 的 GIT 选项，拉取这件事委托给 ExternalProject 模块去做，GIT_TAG 的缺省值写在那一页：

> GIT_TAG defaults to master, not the default Git branch name

翻成中文：GIT_TAG 缺省取 master 这个字面值，取的不是仓库的默认分支名。咱们眼前两条报错正好对上：CMake 拿着 master 去做检出，git 不认识这个引用，检出失败，下载步骤跟着失败，configure 就此中断。

记录里还有一笔：克隆本身完成了，`_deps/fmt-src` 里留着一个提交，咱们对它再问一次 git：

```terminal
$ cmake -E chdir no_tag git -C build/_deps/fmt-src rev-parse HEAD
eda105459b7be42e72ec6337ccb388b098a2acbe

$ cmake -E chdir no_tag git -C build/_deps/fmt-src describe --tags
fatal: No tags can describe 'eda105459b7be42e72ec6337ccb388b098a2acbe'.
Try --always, or create some tags.
```

提交答得出来，说明克隆留了东西。咱们再看 describe 的回答，它说没有任何标签能描述这个提交。检出没走到，源码停在一个没有名字的位置上。落到做法上：GIT_TAG 别省，写 tag 或者写提交哈希，版本就固定在咱们自己的 CMakeLists.txt 里。

声明里还有一行 `GIT_SHALLOW TRUE`，咱们三份工程都带着它。开着它，拉取是浅克隆，只带最新一层提交，省流量，本篇不展开。

改标签的实验在另一份副本上做。工程名叫 repo-copy，是示例的完整拷贝，可执行还叫 fetch_demo，已经按 12.2.1 configure 过一遍，3.7 秒。咱们用一行 sed 把 12.2.1 换成 11.1.4：

```terminal
$ sed -i 's/GIT_TAG 12.2.1/GIT_TAG 11.1.4/' repo-copy/CMakeLists.txt && grep GIT_TAG repo-copy/CMakeLists.txt
    GIT_TAG 11.1.4
```

声明改了一行，咱们重新 configure，输出节选（这次没有摸底，记录里本来就没有）：

```terminal
$ cmake -E chdir repo-copy cmake -B build -G Ninja
-- {fmt} version: 11.1.4
-- Build type:
-- Configuring done (1.2s)
-- Generating done (0.0s)
-- Build files have been written to: /tmp/pkg-anat2.JJGyZS/repo-copy/build
```

版本行变成了 11.1.4，这次不是空跑，声明换了，拉下来的源码跟着换了，configure 打出来的版本才会换。耗时 1.2 秒。凭什么判定要重拉，下一节咱们去看凭据。接着重新构建（记录里取的是尾部三步）：

```terminal
$ cmake --build repo-copy/build | tail -3
[3/5] Building CXX object _deps/fmt-build/CMakeFiles/fmt.dir/src/format.cc.o
[4/5] Linking CXX static library _deps/fmt-build/libfmt.a
[5/5] Linking CXX executable fetch_demo
```

fmt 的 format.cc 重新编了，库重新链了，可执行重新链接。咱们运行它：

```terminal
$ repo-copy/build/fetch_demo
你好，世界！FMT_VERSION 是 110104。
```

110104 按 11、01、04 切开读，就是 11.1.4。咱们刚走的这三步，是上一篇那句“拉取路里，版本在自己手里”的完整证据：sed 改一行声明，configure 重拉一遍，运行报出新的版本号。升级在拉取路里就是这么一个动作。版本换了，头文件和二进制还是同一次拉取给的，两半配套不用另操心。

## _deps 里的凭据

`_deps` 下三个目录的分工，fmt-src 放源码，fmt-build 放 fmt 的构建，fmt-subbuild 驱动拉取，[上一篇][landscape] 里有 `ls` 的输出。二次 configure 凭什么不重拉，改了 GIT_TAG 凭什么重拉，判断的凭据就放在 fmt-subbuild 里。咱们进 repo-copy 构建树里的 stamp 目录，拉取的步骤标记和凭据文件都放在里面（下面清单是拉 12.2.1 那次留下的状态）：

```terminal
$ ls repo-copy/build/_deps/fmt-subbuild/fmt-populate-prefix/src/fmt-populate-stamp
fmt-populate-build
fmt-populate-configure
fmt-populate-done
fmt-populate-download
fmt-populate-gitclone-lastrun.txt
fmt-populate-gitinfo.txt
fmt-populate-install
fmt-populate-mkdir
fmt-populate-patch
fmt-populate-patch-info.txt
fmt-populate-test
fmt-populate-update-info.txt
```

清单里其余的名字，download 之外还有 mkdir、patch、configure、build、install、test、done，一看就是步骤名：拉取按步骤走，每一步做完留一个同名标记，patch-info.txt、update-info.txt 是跟着步骤走的文本。报错里 FAILED 的目标 fmt-populate-download，就是其中 download 一步的标记。咱们挑三个文件细说。

- `fmt-populate-download` 是下载步骤的完成标记。上一节报错里 FAILED 段抄录的那条命令，末尾是 `cmake -E touch` 加上这个文件的完整路径，下载步骤成功跑完，才轮到它出现。
- `fmt-populate-gitclone-lastrun.txt`，名字说的是上一次执行 gitclone 脚本。它记的具体内容，本篇的记录里没有打开过，咱们不装作知道。
- `fmt-populate-gitinfo.txt`，判断要不要重拉，依据记在它里面，咱们把它整个读出来（内容出自另一次独立捕获，路径前缀和 repo-copy 那组不同，字段是同一套）：

```terminal
$ cat build/_deps/fmt-subbuild/fmt-populate-prefix/src/fmt-populate-stamp/fmt-populate-gitinfo.txt
# This is a generated file and its contents are an internal implementation detail.
# The download step will be re-executed if anything in this file changes.
# No other meaning or use of this file is supported.

method=git
command=/usr/sbin/cmake;-DCMAKE_MESSAGE_LOG_LEVEL=VERBOSE;-P;/tmp/pkg-gi.4S1bFa/rc/build/_deps/fmt-subbuild/fmt-populate-prefix/tmp/fmt-populate-gitclone.cmake
source_dir=/tmp/pkg-gi.4S1bFa/rc/build/_deps/fmt-src
work_dir=/tmp/pkg-gi.4S1bFa/rc/build/_deps
repository=https://github.com/fmtlib/fmt.git
remote=origin
init_submodules=TRUE
recurse_submodules=--recursive
submodules=
CMP0097=NEW
```

头三行是文件自己的说明，咱们翻过来：这是一个生成的文件，内容属于内部实现细节。这个文件里的任何东西变了，下载步骤会重新执行。除此之外不支持别的用途和含义。下面的键值对记的是这次拉取的参数：method=git，来路是 git。repository 那行就是 CMakeLists.txt 里写的仓库地址。source_dir 和 work_dir，记的是构建树里 fmt-src 和 _deps 的位置。command 那行是实际执行的命令，跑的脚本在 fmt-populate-prefix/tmp 下面，叫 gitclone。no_tag 的报错就是从 gitclone 脚本里报出来的，tag 写在脚本里，改标签的时候，重新生成的就是这一带的东西。

把规则和实测对上。二次 configure 咱们什么都没动，gitinfo 里没有可变的东西，下载步骤不重跑，开头那句“第二次 configure 0.1 秒收场”就是它的样子。改标签那次，声明从 12.2.1 换成 11.1.4，fmt-subbuild 跟着重新生成，下载步骤重跑，1.2 秒里把新版本拉了下来，随后构建、运行全换成 11.1.4。要不要再拉一遍，凭据是本地这些文件的内容，不问网络，也不靠猜。

fmt-subbuild 本身也值得咱们看一眼。实测的记录里 ls 过它：CMakeLists.txt、CMakeCache.txt、build.ninja 都在，是一份配置齐全的小工程。它跑起来也是 Ninja 在驱动：no_tag 报错开头那两行 `[1/9]` 就是它的步骤输出，Creating directories 和 Performing download step，是它自己的步骤名。拉取这件事，底下是一份带自己构建文件的小工程，configure 的时候由外层工程驱动着跑。

## CPM 多给了什么

CPM 的写法，把整段声明收成一行：`include` 一份脚本，`CPMAddPackage` 一行把 `gh:fmtlib/fmt#12.2.1` 展开成完整的声明，CMakeLists 全文和 README 的定位句都在[上一篇][landscape] 里，咱们不重复。本节看它真正多给的东西，缓存。

这层缓存解决什么，咱们从 README 说的缺省样子看起。CPM 的 README 在 Limitations 一节里留了一句原话：

> For every new build directory, all dependencies are initially downloaded and built from scratch. To avoid extra downloads it is recommend to set the CPM_SOURCE_CACHE environmental variable.

咱们把这句翻过来：每一个新的构建目录，所有依赖都会从头下载、从头构建。要避免多余的下载，建议设置 CPM_SOURCE_CACHE 环境变量。CPM 底层用的就是 FetchContent（[上一篇][landscape] 里，cpm-demo 的 `_deps` 和 fetchcontent-demo 的一模一样），所以这副缺省样子，也就是 FetchContent 单独用时的样子：每个工程各拉各的，一份源码一个构建树。两个示例正是如此，各自的 build/_deps 里各躺各的 fmt。

上一篇那句“拉取完成后 _deps 里留有缓存，之后的 configure 不再联网”，说的是构建树里的缓存：fmt-src 躺在 build/_deps 下面，一个工程一份，您删掉 build 目录它就没了，别的工程也用不上。CPM_SOURCE_CACHE 是另一层，目录在构建树外面，机器上所有配了它的工程共享一份。README 说的“每个新的构建目录从头下载”，指的就是前一层管不到的地方。

咱们把实测安排成两步：两个工程各自带一份 CPM.cmake（v0.43.2，和 cpm-demo 里的是同一版本），工程名分别叫 proj1、proj2，用 CPM 拉同一个 fmt 12.2.1，都设 `CPM_SOURCE_CACHE` 指向同一个目录，一个接一个 configure。头一个工程面对冷缓存（输出节选，摸底六行省掉了）：

```terminal
$ CPM_SOURCE_CACHE=/tmp/pkg-cach.Qgwsdp/shared-cache cmake -E chdir proj1 cmake -B build -G Ninja
-- CPM: Adding package fmt@12.2.1 (12.2.1 to /tmp/pkg-cach.Qgwsdp/shared-cache/fmt/e682)
-- {fmt} version: 12.2.1
-- Build type:
-- Configuring done (2.9s)
-- Generating done (0.0s)
-- Build files have been written to: /tmp/pkg-cach.Qgwsdp/proj1/build
```

咱们把这行输出读细一点。`CPM: Adding package fmt@12.2.1`，报的是它正在加哪个包的哪个版本。括号里跟着来源和去处：`12.2.1 to /tmp/pkg-cach.Qgwsdp/shared-cache/fmt/e682`，to 的那一头是缓存里的位置，包名一层，e682 一层。configure 用了 2.9 秒。拉完咱们量了量缓存目录：

```terminal
$ du -sh /tmp/pkg-cach.Qgwsdp/shared-cache | cut -f1
6.8M

$ find /tmp/pkg-cach.Qgwsdp/shared-cache -maxdepth 3 | head -8
/tmp/pkg-cach.Qgwsdp/shared-cache
/tmp/pkg-cach.Qgwsdp/shared-cache/fmt
/tmp/pkg-cach.Qgwsdp/shared-cache/fmt/e682
/tmp/pkg-cach.Qgwsdp/shared-cache/fmt/e682/test
/tmp/pkg-cach.Qgwsdp/shared-cache/fmt/e682/support
/tmp/pkg-cach.Qgwsdp/shared-cache/fmt/e682/src
/tmp/pkg-cach.Qgwsdp/shared-cache/fmt/e682/include
/tmp/pkg-cach.Qgwsdp/shared-cache/fmt/e682/doc
```

6.8M，fmt 下面一层叫 e682，再往里是 include、src、doc、test、support，一份完整的 fmt 源码住进了缓存。咱们接着看第二个工程，同一个缓存（摸底六行照旧省掉，多出来的 Found Git 一行是探测 git 的输出，CPM.cmake v0.43.2 里打印它的调用在缓存命中的分支上，这行就是 proj2 走了缓存路径的痕迹）：

```terminal
$ CPM_SOURCE_CACHE=/tmp/pkg-cach.Qgwsdp/shared-cache cmake -E chdir proj2 cmake -B build -G Ninja
-- Found Git: /usr/sbin/git (found version "2.56.0")
-- {fmt} version: 12.2.1
-- Build type:
-- CPM: Adding package fmt@12.2.1 (12.2.1 at /tmp/pkg-cach.Qgwsdp/shared-cache/fmt/e682)
-- Configuring done (0.2s)
-- Generating done (0.0s)
-- Build files have been written to: /tmp/pkg-cach.Qgwsdp/proj2/build
```

同一行 CPM 输出，介词换了一个：`12.2.1 at /tmp/pkg-cach.Qgwsdp/shared-cache/fmt/e682`，路径和第一行一字不差。to 是拉下来放进缓存，at 是东西已经在那里。第二个工程没有下载，configure 0.2 秒。CPM 拿什么判断缓存里存着它要的源码，两行输出没有说全，咱们看得到的是结果：路径对上了，下载没有发生。咱们看它构建树里的 `_deps`：

```terminal
$ ls proj2/build/_deps
fmt-build
```

清单里只有 fmt-build，fmt-src 不见了。源码留在缓存里，构建树不重复放一份。fmt 还是要编的，咱们看构建输出：

```terminal
$ CPM_SOURCE_CACHE=/tmp/pkg-cach.Qgwsdp/shared-cache cmake --build proj2/build
[1/5] Building CXX object _deps/fmt-build/CMakeFiles/fmt.dir/src/os.cc.o
[2/5] Building CXX object CMakeFiles/proj2.dir/main.cpp.o
[3/5] Building CXX object _deps/fmt-build/CMakeFiles/fmt.dir/src/format.cc.o
[4/5] Linking CXX static library _deps/fmt-build/libfmt.a
[5/5] Linking CXX executable proj2
```

咱们数下来：五步，fmt 占三步，proj2 自己的 main.cpp 和链接占两步，运行报 `FMT_VERSION 120201`。缓存省的是下载，编译省不了，各工程的构建树里各编各的。

咱们再对一眼 proj1 的记录：构建五步，运行报的也是 `FMT_VERSION 120201`。缓存改变的是源码从哪来，编出来的东西两边一样。

耗时咱们只比同一份记录里的：2.9 秒对 0.2 秒，冷缓存对热缓存。至于 2.9 秒为什么比上一篇那回的 33.7 秒快出一个量级，同一台电脑，网络波动大，跨记录的绝对数字不作数。

## 两条写法怎么挑

挑法咱们给两个具体判断。手上只有一个工程，依赖也就一两个，仓库里不想多放外来的文件，FetchContent 够用：CMake 自带，声明写一段，上一篇和本篇的实验它都接住了。反过来，一台电脑上好几个工程反复拉同一批库，或者 CI 每次都从冷环境起步，下载慢的地方，CPM 的缓存值回票价，同一份记录里 0.2 秒对 2.9 秒。代价也明摆着：仓库里进一份 46027 字节的脚本，跟着仓库走版本管理，cpm-demo 就是这么做的。您想把已有的 FetchContent 声明换成 CPM，照 cpm-demo 的样子做：仓库里添 cmake/ 目录放 CPM.cmake，include 那行换掉，声明换成一行 CPMAddPackage。本教程的示例两种都配了，一种写法一个目录，您挑着跑就行。

再深一层的取舍，几条路里怎么定夺，咱们本篇就到两个判断为止，完整的讨论，留给本章规划中的《选型》一篇。

下一篇讲 vcpkg，四条路里的独立包管理器从那里走起。它也在第 2 章依赖与包管理里，位置靠后，vcpkg 和 Conan 的装与配都在本章后面的篇目里。独立包管理器现在手里的，是定位句和一行 configure 命令（[上一篇][landscape]），实物咱们从下一篇开始贴。

## 配套示例

本篇的配套示例还是 code/examples/vol7/dependencies/ 下的两个目录，CMakeLists 的全文在[上一篇][landscape]。fetchcontent-demo/ 用 CMake 自带的 FetchContent 声明依赖，cpm-demo/ 里多一个 cmake/ 目录，装着 CPM.cmake 脚本，46027 字节，仓库里带着，不用您去别处下载。

构建步骤和上一篇一样：您进目录，`cmake -B build -G Ninja`，再 `cmake --build build`，可执行在 build/ 下。想重做本篇的实验，材料就是示例目录：复制一份，动 GIT_TAG 那一行，删掉 build 重新 configure。换哈希、不写 GIT_TAG、改标签换版本，都是这么起步的。想把 fmt 换成别的库，动的是 GIT_REPOSITORY 的地址和依赖名两处，GIT_TAG 照旧要写，本篇没有实测第二个库，写法从声明段读得出来。

::: tip 首次构建需要联网
两个示例的依赖都在 configure 时从 GitHub 拉取，第一次 configure 需要联网，拉取完成后 _deps 里留有缓存，之后的 configure 不再联网。本篇各次实测的 configure 从 0.2 秒到 4.6 秒都有，上一篇那两回是 33.7 秒和 25.4 秒，同一台电脑，差别在网络，咱们只在同一份记录内部比耗时。
:::

您跑出来的输出，和本篇贴的会有两处不同。路径里的工程名，tag_pin、hash_pin、no_tag、repo-copy、proj1、proj2，还有 `/tmp/pkg-` 开头那串，都是实测当时的工作目录，您自己跑会是自己的路径。configure 和构建的耗时，跟着机器和网络走。其余的行，版本号、哈希、报错原文，应该一字不差。

## 参考资料

- [CMake 手册，FetchContent 模块][cmake-fetchcontent]。`FetchContent_MakeAvailable` 的语义出自这一页，英文原文见[上一篇][landscape]。
- [CMake 手册，ExternalProject 模块][cmake-externalproject]。GIT_TAG 缺省值那句原话出自这里，FetchContent 的 GIT 选项委托给它拉取。
- [CPM.cmake 的 README][cpm-readme]。Limitations 一节里 CPM_SOURCE_CACHE 的原话出自这里。
- [CPM.cmake 的发布页][cpm-releases]。v0.43.2 的发布资产在这一页。

[landscape]: 01-package-landscape.md
[cmake-fetchcontent]: https://cmake.org/cmake/help/latest/module/FetchContent.html
[cmake-externalproject]: https://cmake.org/cmake/help/latest/module/ExternalProject.html
[cpm-readme]: https://github.com/cpm-cmake/CPM.cmake
[cpm-releases]: https://github.com/cpm-cmake/CPM.cmake/releases
