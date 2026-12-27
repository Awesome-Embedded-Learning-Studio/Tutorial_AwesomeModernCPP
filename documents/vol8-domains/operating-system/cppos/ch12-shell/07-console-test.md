---
title: "看见提示符再发一行，让脚本替咱们敲命令"
description: "用两个 CMake 脚本驱动 QEMU 串口，核对命令回显、结果次序和提示符数，复现 OpenSBI 横幅中的零字节导致的超时。"
chapter: 12
order: 7
tags: [host, cpp-modern, beginner, 实战]
difficulty: beginner
platform: host
cpp_standard: [23]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 看见提示符再发一行，让脚本替咱们敲命令

您要是刚才跟着[上篇试了两层 shell](./06-status.md)，应该还记得咱们为了关机得敲几次 `exit`。笔者还想把八个可写文件的位置都用完，看看咱们再写第九个文件会怎么样。等您从里面那层退出来，咱们还得查一回空闲的页数。往后内核每改一行咱们就得从头敲到尾，何况还有两份内核要跑呀。

原来第十一站的 `test/boot.cmake` 倒是省事，咱们启动 QEMU 等它自己跑完了再检查输出就行。可现在咱们把 `parent` 换成了 `init`，它等的是 `shell`，`shell` 又一直在等您。要是测试还照原来的办法等 QEMU 退出，二十秒到了，咱们连第一行命令都没来得及执行。

咱们得让另一个程序跟 QEMU 同时运行。它每看见一回新的 `"cppos> "`，就替咱们给 QEMU 写一行字。可它又看不到您的屏幕，上哪儿找提示符呢？咱们把 QEMU 写到标准输出的字都存进文件，让它读文件就知道里头是不是又在等咱们敲命令了。

## 别趁固件还在开机，就把命令全发过去

请您回到 Ubuntu 终端看看 `cmake/qemu.cmake`。上面给 `machine` 配的 `-serial stdio` 还在，下面 `cppos_add_boot_test` 也已经把模拟器命令和日志的名字传给了 `boot.cmake`。这回咱们保留 `cmake/qemu.cmake` 不动。咱们另写个发送命令的 `test/console.cmake`，等试过了再换掉 `test/boot.cmake`。

```bash
cd ~/cppos-lab/mine
export PATH="/usr/lib/llvm-20/bin:$PATH"
export CPPOS_RV64_CXX_HEADERS="$HOME/cppos-lab/toolchain/usr/riscv64-elf/include/c++/16.2.0"
nano test/console.cmake
```

您可能想用输入重定向把写好的一整份命令交给 QEMU。可咱们第一篇写的 `poll_console` 要找到等着读的进程，才会去取固件手里的一个字节。开机还在挂目录的时候，咱们连 `shell` 都没启动。您要是一口气送进去几百个字节，模拟串口未必来得及替您全部留下。中途只要掉了一个换行，两行命令就并成一行了。

笔者想让脚本跟您手敲时做的事情一样。请您把下面的内容写进新文件 `test/console.cmake`。咱们约定外面把要发的命令放在 `COMMANDS` 里，把日志的路径放在 `LOG` 里，还要给个最多能读多少字节的 `LIMIT`。

```cmake
cmake_minimum_required(VERSION 3.22)

set(sent 0)
foreach(line IN LISTS COMMANDS)
    while(TRUE)
        file(STRINGS "${LOG}" transcript LIMIT_INPUT ${LIMIT} NEWLINE_CONSUME NO_HEX_CONVERSION)
        file(SIZE "${LOG}" size)
        if(size GREATER_EQUAL LIMIT OR transcript MATCHES "panic:")
            message(FATAL_ERROR "Invalid serial output before '${line}'")
        endif()
        string(REGEX MATCHALL "cppos> " prompts "${transcript}")
        list(LENGTH prompts count)
        if(count GREATER sent)
            break()
        endif()
        execute_process(COMMAND "${CMAKE_COMMAND}" -E sleep 0.01)
    endwhile()
    execute_process(COMMAND "${CMAKE_COMMAND}" -E echo "${line}" COMMAND_ERROR_IS_FATAL ANY)
    math(EXPR sent "${sent} + 1")
endforeach()
```

咱们从 `sent` 等于零的时候走一次。`REGEX MATCHALL` 把到目前为止所有的 `"cppos> "` 找出来，再由 `list(LENGTH ...)` 数一数匹配到了几次。开机打出了头一个提示符，咱们拿到的 `count` 就是 1。因为它比还没发过命令的 `sent` 大，`break()` 就带咱们跳出了里面的 `while`，外面的 `foreach` 还在。等 `cmake -E echo` 把命令连同换行写到了标准输出，咱们才把 `sent` 加到 1。<RefLink :id="1" preview="CMake string(REGEX MATCHALL) 会把每次匹配组成列表。" />

下一回您再去看同一个文件，开头的提示符还在。要是咱们只检查有没有 `"cppos> "`，第二行马上就会跟着发出去了。现在 `count` 和 `sent` 已经相等了，咱们得等到第二个提示符出来才肯发。这里 `sleep 0.01` 只是让外面跑着的脚本别一直读文件，跟第九站内核的十毫秒时间片没关系。咱们也没要求下一条命令一定在十毫秒以内就办好。

请您再看一眼 `echo`。咱们没有拿普通的 `message` 来发命令，因为后面要把标准输出接到 QEMU 的标准输入。您要是为了调试在这里又加了一句 `cmake -E echo`，原本想给自己看的字也就变成了敲进 Shell 的命令。

## 屏幕上明明有 cppos>，怎么数出来是零？

笔者在 WSL2 的 Arch Linux 里试旧脚本时，特意换上了 Ubuntu 24.04 的软件包。这回笔者用 QEMU 8.2.2 启动内核，配的是 OpenSBI 1.3。六个 Linux 测试都过了，可轮到普通内核的时候，笔者等了二十秒，等来的却是这么一句。

```text
Boot failed (Process terminated due to timeout, 2210 bytes):
```

您翻到跟在报错后面的串口记录末尾，居然还能看见已经打出来的 `cppos>`。要是咱们这会儿再往 `Read` 里加打印，反倒容易弄乱原来的记录。不如咱们暂时把 QEMU 放到一边，只给脚本一份明明白白写着提示符的文件，看它数出来的是几？

请您在 Ubuntu 里准备一个小文件，咱们故意在中间夹一个值为零的字节（NUL）。这里用的是 Bash 的 `printf`，写出去的零字节跟您在键盘上敲的 `0` 可不一样。

```bash
cd ~/cppos-lab/lab
printf 'banner\0text\r\ncppos> ' > prompt.log
od -An -tx1 prompt.log
nano count-prompt.cmake
```

```text
62 61 6e 6e 65 72 00 74 65 78 74 0d 0a 63 70 70
6f 73 3e 20
```

请您把下面几行写进实验目录里的 `count-prompt.cmake`。笔者让旧的读法和刚才写的读法各跑一次，后面用来找提示符的表达式一模一样。

```cmake
cmake_minimum_required(VERSION 3.22)
file(READ "${LOG}" raw)
file(STRINGS "${LOG}" text NEWLINE_CONSUME NO_HEX_CONVERSION)
foreach(mode IN ITEMS raw text)
    string(REGEX MATCHALL "cppos> " hits "${${mode}}")
    list(LENGTH hits count)
    message("${mode}: ${count}")
endforeach()
```

```bash
cmake -DLOG="$PWD/prompt.log" -P count-prompt.cmake
```

```text
raw: 0
text: 1
```

您看两回查的明明是同一份文件，可用 `file(READ)` 读进来的内容去做正则匹配，后面的提示符竟然没数到。咱们改用 `file(STRINGS)` 提取文本，略过里面的二进制内容，后面的 `"cppos> "` 就能认出来了。原来咱们看见提示符的时候，脚本手里的 `count` 还是零。咱们要跑的头一条命令压根没发出去，难怪两边一直等到了超时。

为什么笔者偏要放个零在中间呢？上面那套 Ubuntu 固件留下的串口记录里，OpenSBI 开机画的图案中就有个 `00`。笔者从文件开头按零起算，找到它的位置是偏移 276。等您跑完后面的测试，有了真实的 `kernel.elf.serial.log`，咱们就能用下面的命令从偏移 268 读十六个字节。请您数到第九个看看。

```bash
od -An -tx1 -j 268 -N 16 ~/cppos-lab/mine/build-12/kernel.elf.serial.log
```

```text
5f 5f 5f 2f 7c 5f 5f 5f 00 2f 5f 5f 5f 5f 5f 7c
```

您那边要是换了固件，别为了找它特意往日志里填零。这个位置只对笔者检查过的横幅成立。咱们改脚本也没有跳过固定长度的开机信息，因为下回换了长短不同的横幅，写在前面的数字就不作数了。

请您顺便看看 `file(STRINGS)` 后面的选项。咱们用了 `NEWLINE_CONSUME`，让换行留在取出的字符串里，后面好检查一行命令有没有在应该结束的地方结束。至于回车本来就是略过的。

您可别把 `NO_HEX_CONVERSION` 当成去掉零字节的开关。要是您交给 `file(STRINGS)` 的是 Intel Hex 或 Motorola S-record 文件，CMake 默认会替咱们把它转成二进制再提取文本。咱们加上这个选项才关掉了这一步转换。`LIMIT_INPUT` 限制的是这回最多读多少字节，文件实际有多大还得靠咱们另外调 `file(SIZE ...)` 去查。<RefLink :id="2" preview="file(STRINGS) 的文本提取、换行与输入限制说明。" />

咱们暂时不开 QEMU，直接叫刚写的发送脚本读一下小文件。这回标准输出还在您手里的终端上，能看到它打出来的 `hello`。

```bash
cd ~/cppos-lab/mine
cmake -DLOG="$HOME/cppos-lab/lab/prompt.log" -DLIMIT=262144 \
    -DCOMMANDS=hello -P test/console.cmake
```

::: warning
这个小实验只给了一个提示符，请您只传一条命令。因为发送脚本自己没设等提示符的总时限，正常测试时是外面的 `execute_process` 在计时。万一您手动运行时漏写了提示符末尾的空格，脚本可就要一直等下去了。请您按 `Ctrl+C` 停下来，把实验文件里的空格补好再试。
:::

## 读过了零字节，还得能发现后面的报错

看见 `hello` 就知道咱们的脚本认出了开机信息后面的提示符。笔者想反过来试一回，假如后面还多了一句 `panic:`，脚本会不会只顾着替咱们发命令，连内核已经出错都没发现？咱们再写一份小文件，原来的 `prompt.log` 留着不动。

```bash
cd ~/cppos-lab/mine
printf 'banner\0\r\ncppos> panic:' > ../lab/panic.log
cmake -DLOG="$HOME/cppos-lab/lab/panic.log" -DLIMIT=262144 \
    -DCOMMANDS=hello -P test/console.cmake
```

笔者这边 CMake 报的是 `Invalid serial output before 'hello'`，拿到的返回值是 1。提示符明明也在文件里呀，咱们怎么一个字都没给它送过去？请您回头看数提示符前面的 `transcript MATCHES "panic:"`，脚本到这里就停下来了。要是只能读到零字节前面的 `banner`，咱们连出错都发现不了，等到的又该是超时了。

咱们再试一次文件大小的限制。请您用 `wc -c < ../lab/prompt.log` 数数刚才写进文件的字节，笔者数到的正好是二十。咱们不改文件，只把刚才发送成功的命令里的 `-DLIMIT=262144` 换成 `-DLIMIT=20` 再跑。脚本判断的是 `GREATER_EQUAL`，所以刚好到了上限也得停下来。要是咱们只读开头二十个字节，却不去检查文件实际的长度，万一 `panic:` 恰好写在了后面，光看读进来的内容也无从知道。

请您再用原来的 `-DLIMIT=262144` 和 `prompt.log` 试一次，看看 `hello` 是不是又出来了。咱们只在 Ubuntu 上给脚本换了换输入，根本没用到刚写的 `shell.elf`。以后您再遇到自动测试不肯敲字的情形，也可以从失败的串口记录里截一小段出来，单独问问发送端到底看到了什么。

## 两个命令怎么接到一起？

咱们现在还在 `~/cppos-lab/mine`，请您打开 `test/boot.cmake`。旧脚本开头那串 `child: running` 和 `file round-trip ok` 已经等不到了。咱们把整个文件换成下面依次接在一起的三段。您要是给上一站额外加过检查，记得另存一份原来的脚本，以后再挑仍然适用的内容补回来。

```cmake
cmake_minimum_required(VERSION 3.22)

function(step line)
    set(commands ${commands} "${line}" PARENT_SCOPE)
    set(expected ${expected} "cppos> ${line}\n" ${ARGN} PARENT_SCOPE)
endfunction()

step(ps "1 waiting init" "2 waiting shell" "3 running ps")
step(mem "free pages:")
step(hello "hello from user")
step(test "busy: begin" "mark: running" "busy: end" "test: both children exited")
step("write probe keep")
step("cat probe" "keep\n")
step("write hello no" "write: save failed")
step(hello "hello from user")
step(unknown "unknown command or spawn failed")
step(ls "shell" "probe")
foreach(index RANGE 0 6)
    step("write f${index} x")
endforeach()
step("write ninth x" "write: save failed")
step("cat probe" "keep\n")
step(shell)
step(hello "hello from user")
step("cat probe" "keep\n")
step(exit)
step(mem "free pages:")
step(exit "all processes reaped, free pages: 256")
```

您拿 `step("cat probe" "keep\n")` 代进去。咱们给 `commands` 只添了一个 `cat probe`，怎么给 `expected` 添了两样？头一行要找的是 `cppos> cat probe` 连同末尾的换行，后面才是 `cat` 打出来的 `keep` 和换行。`ARGN` 收着函数声明里 `line` 以外的参数，`PARENT_SCOPE` 让咱们在函数外面也能拿到这回加长的列表。要是您只写 `step(shell)`，仍然要看见输入的回显，没要求它另外打一句欢迎的话。

请您接着往文件里添，咱们要用刚才攒起来的 `commands`。

```cmake
math(EXPR limit "256 * 1024")
execute_process(
    COMMAND "${CMAKE_COMMAND}" "-DLOG=${LOG}" "-DLIMIT=${limit}" "-DCOMMANDS=${commands}"
            -P "${CMAKE_CURRENT_LIST_DIR}/console.cmake"
    COMMAND ${MACHINE}
    OUTPUT_FILE "${LOG}" RESULTS_VARIABLE results TIMEOUT 20)
```

咱们在同一个 `execute_process` 里面写了两回 `COMMAND`。您可别等头一个脚本跑完了再去启动 QEMU，它还在等 QEMU 打出提示符呀。咱们把两条命令写在一起就是让 CMake 同时启动它们，用管道把头一个程序的标准输出接到后一个的标准输入上。QEMU 的标准输出则写进 `LOG`，正好是头一个脚本在读的文件。<RefLink :id="3" preview="execute_process 的管道、OUTPUT_FILE、RESULTS_VARIABLE 和 TIMEOUT。" />

请您留意 `"-DCOMMANDS=${commands}"` 外面的引号。咱们要把一整份列表当作同一个参数交给脚本，不能让后面的命令各自成了 `cmake` 的命令行参数。可到了 `COMMAND ${MACHINE}` 这儿，咱们偏偏要让列表展开。因为里面既有模拟器的名字，又有 `-machine`、`virt` 等一串独立的参数。要是您也把它们一起圈在引号里，CMake 上哪儿去找名字这么长的程序呢？

## 命令都发出去了，谁检查结果？

咱们接着把剩下的检查写在 `boot.cmake` 末尾。您原来逐个找输出的循环还可以接着用，读日志的地方却得跟发送端一起换。要是只换了发送端，脚本倒是能把所有命令都发完，可等咱们回头检查输出时还可能认不全提示符。

```cmake
file(STRINGS "${LOG}" output LIMIT_INPUT ${limit} NEWLINE_CONSUME NO_HEX_CONVERSION)
file(SIZE "${LOG}" size)
if(NOT results STREQUAL "0;0" OR size GREATER_EQUAL limit OR output MATCHES "panic:")
    message(FATAL_ERROR "Boot failed (${results}, ${size} bytes):\n${output}")
endif()
foreach(marker IN ITEMS "cppos> " "fault: pid ")
    string(REGEX MATCHALL "${marker}" wanted "${expected}")
    string(REGEX MATCHALL "${marker}" seen "${output}")
    if(NOT seen STREQUAL wanted)
        message(FATAL_ERROR "Unexpected number of '${marker}' events:\n${output}")
    endif()
endforeach()
foreach(event IN LISTS expected)
    string(FIND "${output}" "${event}" position)
    if(position EQUAL -1)
        message(FATAL_ERROR "Missing or out-of-order event '${event}' in ${LOG}:\n${output}")
    endif()
    string(LENGTH "${event}" length)
    math(EXPR next "${position} + ${length}")
    string(SUBSTRING "${output}" ${next} -1 output)
endforeach()
```

上回咱们只检查一个进程的返回值，现在 `RESULTS_VARIABLE` 收到了发送脚本和 QEMU 各自的结果，两边都正常结束才会得到咱们要的 `"0;0"`。您刚才试的 `write hello no` 明明会返回 1，跟这里要求两个零有冲突吗？那个 1 是模拟器里面 `write` 交给 `shell` 的，咱们在外面检查的是另外两个进程。

笔者还想请您看看 `marker` 的循环。假如一个回车多打了一回提示符，咱们从前往后找字符串的时候，可能把多出来的部分跳过去，所有想找的字仍然都找到了。所以咱们额外拿 `"cppos> "` 的匹配结果比一次，多了少了都不行。另一个 `"fault: pid "` 是给下一站留的，咱们这次没在 `expected` 里写它，输出里当然也不该出现。

## 把两份内核都跑一遍

```bash
cd ~/cppos-lab/mine
export PATH="/usr/lib/llvm-20/bin:$PATH"
export CPPOS_RV64_CXX_HEADERS="$HOME/cppos-lab/toolchain/usr/riscv64-elf/include/c++/16.2.0"
cmake -S . -B build-12 -G Ninja -DBUILD_TESTING=ON
cmake --build build-12 --target check
grep -ao 'cppos> ' build-12/kernel.elf.serial.log | wc -l
tail -n 16 build-12/kernel.elf.serial.log
```

笔者在 WSL2 的 Arch Linux 里换了两套工具跑测试。您要是也用 Ubuntu 24.04 的软件包，可以跟笔者对一下版本。笔者拿 Clang 和 LLD 20.1.2 编译、链接，构建用的是 CMake 3.28.3 和 Ninja 1.11.1。咱们还用刚才那套 QEMU 8.2.2 和 OpenSBI 1.3，看看换了脚本还会不会超时。

您在 CTest 3.28.3 下会看到 `100% tests passed, 0 tests failed out of 8`。换到 Arch 的 CTest 4.5.2，末尾写成了 `100% tests passed out of 8`。咱们确认六项 Linux 测试和两份内核都过了就好。上面那句 `grep` 用了 `-a` 把日志当文本来查，笔者这里两份日志各数到 25 个提示符。

```text
cppos> write f6 x
cppos> write ninth x
write: save failed
exit 1
cppos> cat probe
keep
cppos> shell
cppos> hello
hello from user
cppos> cat probe
keep
cppos> exit
cppos> mem
free pages: 226
cppos> exit
all processes reaped, free pages: 256
```

您数数前面写过的文件。咱们已经存了一个 `probe`，再加上从 `f0` 到 `f6` 的七个文件，八个可写的位置就满了。可您再把开机挂进去的 11 个程序也算上，咱们才用了 24 个目录项里的 19 个。剩下的五个位置还能登记只读映像，咱们却没有第九块地方给 `ninth` 存正文了。

咱们回头读 `probe` 的时候仍然能拿到 `keep`。就连新启动的 `shell` 也读到了 `keep`，因为它们用的是内核挂好的同一个内存目录。头一个 `exit` 只退掉了内层，咱们还能敲 `mem`，末尾的 `exit` 才一路退回到关机。

这里还有个地方请您自己试一下。日志里已经有了 `exit 1`，可上面 `step("write ninth x" "write: save failed")` 只要求出现保存失败的消息。要是您想把上篇新写的退出码也查一遍，就在这一行的右括号前面再加个参数 `"exit 1"`，让咱们的 `check` 再跑一趟。要是您故意改成 `"exit 2"`，您就该看见脚本报 `Missing or out-of-order event` 了。做完请您恢复原来的 `step`，别让这个故意写错的条件带到下一站去。

咱们的测试只适用于刚才约好的输入。要是您让 `cat` 打印的文件里本身就有 `"cppos> "`，发送脚本光凭这几个字怎么知道该不该再发一行呢？笔者这里用的是自己选好的短命令，没打算让脚本去解释任意一份终端记录里的内容。

咱们的自动测试还沿用第九站的 `-icount shift=2,sleep=off`，而 `cmake --build build-12 --target run` 没加这组选项。笔者也在两套工具上按 `run` 的配置试过收发。请您敲 `hellq` 再退格补上 `o`，看它能不能认出咱们要跑的是 `hello`。接着咱们用 `write note abc` 存几个字，敲 `shell` 到里面的提示符后面再敲 `cat note`。笔者两边都看到了 `hello from user` 和 `abc`。您还得敲两回 `exit` 才能回到 Ubuntu，因为刚才又多开了一层。

可只要有一回内核报了 `panic:`，咱们就再也等不到下一个提示符。下一站笔者想请您[让一个程序故意访问错误的地址](../ch13-isolation/index.md)，试试能不能只让出错的程序退出来，咱们留着 `shell` 再跑一回 `hello`。

<ReferenceCard title="参考文献">
<ReferenceItem :id="1" author="Kitware" title="CMake string command" url="https://cmake.org/cmake/help/latest/command/string.html" />
<ReferenceItem :id="2" author="Kitware" title="CMake file command: STRINGS" url="https://cmake.org/cmake/help/latest/command/file.html" />
<ReferenceItem :id="3" author="Kitware" title="CMake execute_process command" url="https://cmake.org/cmake/help/latest/command/execute_process.html" />
</ReferenceCard>
