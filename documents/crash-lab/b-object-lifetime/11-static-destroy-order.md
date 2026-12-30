---
title: "析构函数里别碰别人：全局对象的析构顺序跟链接命令反着走"
description: "writer.cpp 里的全局对象 g_writer 在析构时往 buffer.cpp 的全局 string g_buf 的堆缓冲写了一个字节。链接命令里谁排在了后面，谁就提早析构，因为 exit 按登记逆序调析构。writer.cpp 排前面时 g_buf 就死在了 g_writer 前头，g_writer 的析构写进已释放的堆，ASAN 就报了 heap-use-after-free，退出码变成了 1，栈里也找不到 main。不开 ASAN 时两种顺序都交了退出码 0，写入就悄悄发生了。最容易走错的修法是把 g_buf 换成函数内静态局部变量，指望它的命比 g_writer 长，实测里 ASAN 照样报了：g_writer 的析构在 main 之前就经 __cxa_atexit 登记了，静态局部变量要到 main 里第一次调用才登记，exit 逆序跑它反而提早死。能用的修法是让析构函数只碰自己的东西，要么只碰自己拥有的东西，要么把收尾的动作搬到 main 里调。"
chapter: 15
order: 11
difficulty: intermediate
platform: host
reading_time_minutes: 11
tags:
  - host
  - cpp-modern
  - intermediate
  - 内存安全
  - 链接器
  - 调试
prerequisites:
  - "卷一·ch04：指针基础"
related:
  - "谁在前面不是您说了算：全局对象的初始化顺序跟链接命令走"
  - "把对象归零，虚表指针也没了：memset 抹掉了头八个字节"
cpp_standard: [11, 17]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 析构函数里别碰别人：全局对象的析构顺序跟链接命令反着走

## 写给谁看的

13 案《谁在前面不是您说了算：全局对象的初始化顺序跟链接命令走》里咱们看过全局对象的初始化顺序，它认的是链接命令的顺序，谁排在了前面谁就提早构造。这一案是它的镜像，轮到讲析构了，方向反了过来，谁排在链接命令的前面谁死得晚，排后面的提早走。您要是写过析构函数里碰另一个全局对象的代码，这一案就是替您排雷的。读完了您能说出 AddressSanitizer(后面咱们叫它 ASAN)的崩溃栈里为什么找不到 main，也能说出析构的登记顺序怎么跟链接命令对上号，还能说出一个看着很对的修法为什么救不了场。

## 案发现场的三个文件

配套代码放在了 code/volumn_codes/crash-lab/11-static-destroy-order/，案子的材料拢共三个文件，咱们从头捋，main.cpp 只负责把 main returning 打了出来然后返回。writer.cpp 里定义了全局对象 g_writer，它的析构函数往 g_buf 的缓冲里写一个字节，它的想法是退出前把缓冲标记成已处理，没想过 g_buf 可能已经死了。buffer.cpp 里只定义了一个 g_buf，全局的 std::string g_buf 装了 64 个字符。string 有个短字符串优化 SSO 的机制，十五个字符以内的短串存在对象自己的空间里，到了十六个才去堆上申请，这个长度超出了它的容量，字符也就一定落在了堆上。这 64 个字符待会儿是要出场的，ASAN 报的 65 字节就是它们加上结尾的空字符，您心里有个印象就行。

咱们把 writer.cpp 的要紧部分摘了出来，您顺着析构函数里的动作能看到案发的现场，buffer.cpp 咱们只摘了 g_buf 的定义那一行，文件头上的注释和 include 没贴：

```cpp
extern std::string g_buf;

struct Writer {
    ~Writer() {
        char* p = const_cast<char*>(g_buf.c_str());
        std::printf("writer dtor, writing to %p\n", static_cast<void*>(p));
        p[0] = '!';
        std::printf("writer done\n");
    }
};

Writer g_writer;
```

```cpp
std::string g_buf = std::string(64, 'x');
```

链接命令的排法有两种，咱们把两种排法各编了一遍，ASAN 的开关也都没打开。您猜两种排法的结果，都是交了退出码 0 收场：

```text
--- g++ buffer.cpp writer.cpp main.cpp(buffer 在前) ---
main returning
writer dtor, writing to 0x602d43c34020
writer done
exit=0
--- g++ writer.cpp buffer.cpp main.cpp(writer 在前) ---
main returning
writer dtor, writing to 0x6526508a3020
writer done
exit=0
```

输出里的地址每一回运行都会变，您看到的不同不算错。太平里头是藏着事的，您可别被骗了，writer 在前时写进去的其实是一块已经还给 allocator 的堆，只是它写了也没有人再读，ASAN 不在场的时候就没有人报案。咱们把话放在这里，这就是这一案最阴的地方，不开 sanitizer 的世界它悄悄活着，说不定上了线才发作。

实测的环境咱们交代一下，您想自己复现的时候也好对号，WSL2 x86_64 上跑的 g++ (GCC) 16.2.1 20260810，采集的日子是 2026-12-26。

## 开了 ASAN 才看见的伤

咱们把 -fsanitize=address 加上，开的就是 ASAN，两种排法也各跑了一遍。buffer.cpp 排在前面的时候您什么都看不到，程序照样交了退出码 0。writer.cpp 排在前面的时候，exit 的路上 ASAN 就喊了出来：

```text
==220900==ERROR: AddressSanitizer: heap-use-after-free on address 0x74b6353e0020 at pc 0x5822b8d2138c bp 0x7ffddf219020 sp 0x7ffdd
    #0 0x5822b8d2138b in Writer::~Writer() writer.cpp:20
    #1 0x784636240fbe  (0x40fbe)
    #2 0x78463624109d in exit (0x4109d)
    #3 0x784636227787  (0x27787)
    #4 0x7846362278b8 in __libc_start_main (0x278b8)
    #5 0x5822b8d211c4 in _start (/tmp/cl14-build/asan_b+0x21c4)
0x74b6353e0020 is located 0 bytes inside of 65-byte region [0x74b6353e0020,0x74b6353e0061)
freed by thread T0 here:
    #0 0x784636b2e421 in operator delete(void*, unsigned long) (/usr/lib/libasan.so.8+0x12e421)
    #1 0x5822b8d222a6 in std::__new_allocator<char>::deallocate(char*, unsigned long) bits/new_allocator.h:183
    ...
    #5 0x5822b8d216c3 in std::__cxx11::basic_string<char, std::char_traits<char>, std::allocator<char> >::~basic_string() bits/bas
    #6 0x784636240fbe  (0x40fbe)
    #7 0x78463624109d in exit (0x4109d)
previously allocated by thread T0 here:
    #0 0x784636b2d2a1 in operator new(unsigned long) (/usr/lib/libasan.so.8+0x12d2a1)
    ...
    #7 0x5822b8d214a2 in __static_initialization_and_destruction_0 buffer.cpp:9
    #8 0x5822b8d21580 in _GLOBAL__sub_I__Z5g_bufB5cxx11 buffer.cpp:9
SUMMARY: AddressSanitizer: heap-use-after-free writer.cpp:20 in Writer::~Writer()
exit=1
```

省略号的地方删掉了 std::string 内部的转发帧，这些帧不携带您要的信息，freed 段的第 5 帧行尾是采集时被终端的行宽截掉的，咱们照原样留了下来。freed 段咱们留到 #7 的 exit，后面的 #8 是 libc 里解不出名字的一帧，再往上的 #9 是 __libc_start_main，这两帧咱们没有贴出来，转述的是完整输出里的内容。allocated 段留到了 #8 的 _GLOBAL__sub_I，它底下的 #9 同样是 __libc_start_main，咱们也没把它贴出来，首行末尾的 sp 值被终端截断了。

这个栈咱们这么读，您把 #0 认出来，它就是写那个字节的 Writer::~Writer()，往上 #1 是 libc 里跑退出处理的函数，再往上就是 exit 了，main 的帧压根不在栈上，因为调用发生的时候 main 早就返回了。freed 开头的几行里写得明明白白，这块 65 字节的内存是 g_buf 的字符缓冲，exit 开始收尾的时候，它就被 std::string 的析构函数还给了 allocator。allocated 段也对上了，申请的现场就在 buffer.cpp:9，也就是 g_buf 构造的所在行，调用者是编译器给 buffer.cpp 生成的构造函数，您看到的一切都在 exit 里发生。

ASAN 的栈已经把调用链摆出来了，咱们再用 GDB 验一遍，跑的是不开 ASAN、writer.cpp 在前的版本，编出来的程序叫 plain_b，您看断点就打在 Writer::~Writer 上：

```text
$ cat cmds.gdb
set trace-commands on
break Writer::~Writer
run
bt 6
continue
$ gdb -batch -x cmds.gdb ./plain_b
+break Writer::~Writer
Breakpoint 1 at 0x2208: file writer.cpp:…
+run
Breakpoint 1, Writer::~Writer (this=0x555555559081 <g_writer>) at writer.cpp:…
+bt 6
#0  Writer::~Writer (this=0x555555559081 <g_writer>) at writer.cpp:…
#1  0x00007ffff7840fbf in ?? () from /usr/lib/libc.so.6
#2  0x00007ffff784109e in exit () from /usr/lib/libc.so.6
#3  0x00007ffff7827788 in ?? () from /usr/lib/libc.so.6
#4  0x00007ffff78278b9 in __libc_start_main () from /usr/lib/libc.so.6
#5  0x00005555555560f5 in _start ()
+continue
[Inferior 1 (process 263627) exited normally]
```

长绝对路径咱们删了，只留下了 writer.cpp，行号被终端截断的地方用省略号占着。backtrace 咱们从 #0 往上读，#1 那一帧 gdb 打出的是问号，libc 的调试符号没有装。从 glibc 的源码看，它对应的函数该是 `__run_exit_handlers`，析构就是它一个个调的，不过这一层是咱们推的，证据里只看得到 libc 里的某个函数。往上是 exit 调用链上的 `__libc_start_main` 和 `_start`，main 的帧一个都没有，它早就返回了。析构是退出流程的一部分，exit 把登记过的收尾函数挨个调完了，进程才算收了场。您要找的那个 main 帧，在这里是找不到的。

## 析构的登记顺序跟链接命令对着排

析构的登记不是提前写进什么数组里的，构造收尾的时候才办。每个翻译单元里定义了全局对象，编译器就给它生成一个 `_GLOBAL__sub_I` 开头的函数，全局对象的构造就在这个函数里做，做完以后它就调用了 `__cxa_atexit`，把这个单元的析构登记进 atexit 的队列，登记也就办在了构造完成的时刻。想看登记的次序，gdb 在 `__cxa_atexit` 上下了断点就看得见，咱们给两种链接顺序各跑了一遍，您看命令文件：

```text
$ cat q.gdb
set pagination off
break __cxa_atexit
commands
silent
info symbol $rdi
continue
end
break main
commands
silent
printf "=== main ===\n"
continue
end
run
```

命令文件里的 info symbol $rdi 把登记函数的名字打了出来，$rdi 是 x86_64 下装第一个参数的寄存器，__cxa_atexit 的头一个参数正是要登记的函数，break main 的标记行用来做分界。两种顺序的实测输出咱们贴在这儿：

```text
--- buffer.cpp writer.cpp main.cpp(buffer 在前) ---
  ~basic_string()   <- g_buf 的析构登记
  Writer::~Writer() <- g_writer 的析构登记
  === main ===

--- writer.cpp buffer.cpp main.cpp(writer 在前) ---
  Writer::~Writer() <- g_writer 的析构登记
  ~basic_string()   <- g_buf 的析构登记
  === main ===
```

两个析构的登记都排在 === main === 标记的前面，说明登记全发生在静态初始化的阶段。两种顺序咱们摆在一起看，buffer.cpp 排在链接命令前面的时候，g_buf 的析构登记在前面，g_writer 的登记跟在后面，writer.cpp 排在前面的时候，次序正好倒了过来。登记的次序跟着链接命令走，链接命令里排前面的 .o(源文件编译出来的目标文件)，它的 _GLOBAL__sub_I 跑得早，析构的登记也就落得早。exit 收尾按登记的逆序跑，登记得早的死得晚，登记得晚的死得早，writer.cpp 排前面的时候，g_buf 的登记落在了后面，它就死在了 g_writer 的析构前头，您看到的崩溃就是这么对上号的。

.fini_array 咱们也查过了，它是可执行文件里登记退出时要跑的函数的段，跟登记构造的 .init_array 是一对，里面登记的只有 C 运行时启动代码自带的清理函数 __do_global_dtors_aux，跟咱们案里的 g_buf、g_writer 没有关系，咱们一开始也以为析构的登记就在那儿，gdb 一跑才看明白了。

## 修法一的陷阱

13 案的修法您还记得吧，被依赖的那个全局对象收进了一个函数，改成了按需构造的静态局部变量。把它照搬过来也是顺理成章的想法，g_buf 改成函数内的静态局部变量，main 里头一次调用的时候才构造，您心想析构的登记也跟着推迟了，它的命也就比 g_writer 长了。仓库里留了一个 fixed_static_local.cpp，include 的两行咱们省了，您从 buf() 往下看：

```cpp
std::string& buf() {
    static std::string s = std::string(64, 'x');
    return s;
}

struct Writer {
    ~Writer() {
        char* p = const_cast<char*>(buf().c_str());
        p[0] = '!';
        std::printf("writer done, buf[0]=%c\n", p[0]);
    }
};

Writer g_writer;

int main() {
    std::printf("main returning, buf[0]=%c\n", buf()[0]);
    return 0;
}
```

编出来跑了，咱们看 ASAN 的报法，跟前头案发的时候几乎一样，您看后面两帧就明白了：

```text
$ g++ -std=c++17 -O0 -g -fsanitize=address fixed_static_local.cpp -o fixed_local && ./fixed_local
==263631==ERROR: AddressSanitizer: heap-use-after-free on address 0x7b6c477e0020 at pc 0x5d6ca2aa96b5 bp 0x7ffdf44ba4b0 sp 0x7ffdf44ba4a0
WRITE of size 1 at 0x7b6c477e0020 thread T0
    #0 0x5d6ca2aa96b4 in Writer::~Writer() code/volumn_codes/crash-lab/11-static-destroy-order/fixed_static_local.cpp:20
    #2 0x7efc4864109d in exit (/usr/lib/libc.so.6+0x4109d)
    #4 0x7efc486278b8 in __libc_start_main (/usr/lib/libc.so.6+0x278b8)
    #5 0x5d6ca2aa91f4 in _start (/tmp/cl14-build/fixed_local+0x21f4) (BuildId: 7a1a0b9d2b509977a447d22a9d11a458e7aecc4d)
    #7 0x7efc4864109d in exit (/usr/lib/libc.so.6+0x4109d)
    #9 0x7efc486278b8 in __libc_start_main (/usr/lib/libc.so.6+0x278b8)
    #7 0x5d6ca2aa93ac in buf[abi:cxx11]() code/volumn_codes/crash-lab/11-static-destroy-order/fixed_static_local.cpp:13
    #8 0x5d6ca2aa94b6 in main code/volumn_codes/crash-lab/11-static-destroy-order/fixed_static_local.cpp:28
SUMMARY: AddressSanitizer: heap-use-after-free code/volumn_codes/crash-lab/11-static-destroy-order/fixed_static_local.cpp:20 in Writer::~Writer()
exit=1
```

输出在采集的时候就不带 freed 与 allocated 两段的标题行，咱们照原样贴了，帧号跳格也是采集时的原样。后面 #7、#8 两帧是 buf() 里那个 s 分配堆的现场，它在 main 的第 28 行头一次调 buf() 的时候构造，构造的地方就是 buf() 里的第 13 行。您看 #0 的帧，写的还是 Writer::~Writer()，错的还是同一处。

咱们原来也以为 g_writer 的析构是编译期就登记好的，gdb 在 `__cxa_atexit` 上下了断点才看明白，两个析构的登记走的都是同一条 `__cxa_atexit` 链。真正的差别在登记的时刻，g_writer 的析构在 main 之前的静态初始化阶段就登记了，替它跑这一趟的是编译器给 g_writer 生成的 `_GLOBAL__sub_I` 开头的初始化函数(名字各家编译器的叫法不一样，nm 看到的为准)，登记的动作就发生在它调的 `__static_initialization_and_destruction_0` 里头，它是编译器生成的内层入口，全局对象的构造就是它逐个调的，buf 里的 s 走的也是 `__cxa_atexit`，登记却推迟到了 main 里头一次调 buf() 的时候。exit 收尾的时候按登记的逆序跑，晚登记的死期就来得早，s 的登记排在了 g_writer 的后面，于是 s 死在了 g_writer 的析构前头，您想让它活得久，它偏偏提早析构了。13 案的招法管的是构造的时机，析构的次序它就管不着了，所以 g_buf 改成静态局部变量救不了场。

## 能用的两个修法

登记的次序指望不上了，修法二让析构函数只碰自己拥有的东西，配套目录里的 fixed.cpp 装的就是这个。g_writer 自己持有一份 g_buf 的副本，析构时就写自己的副本，全局的 g_buf 它就不再碰了。fixed.cpp 的要紧部分咱们贴出来，include 和 main 省了：

```cpp
std::string g_buf = std::string(64, 'x');

struct Writer {
    std::string owned = g_buf;   // 自己持有一份副本，析构时只碰自己的东西
    ~Writer() {
        owned[0] = '!';
        std::printf("writer done, owned[0]=%c, g_buf[0]=%c(没碰)\n", owned[0], g_buf[0]);
    }
};

Writer g_writer;
```

编出来跑了，您看输出：

```text
$ g++ -std=c++17 -O0 -g -fsanitize=address fixed.cpp -o fixed && ./fixed
main returning
writer done, owned[0]=!, g_buf[0]=x(没碰)
exit=0
```

咱们从输出里读证据，owned[0] 变成了 !，说明副本写成了，g_buf[0] 还是原来的 x，说明全局的缓冲没有人碰过，g_buf 的析构排在 g_writer 的后面，您也不用为谁担心。

修法三就更干脆了，fixed_flush.cpp 走的是另一条路，析构函数就什么都不做，收尾的动作由咱们自己搬到 main 里调，时机也由咱们挑，那时候所有的全局对象都还活着：

```text
$ g++ -std=c++17 -O0 -g -fsanitize=address fixed_flush.cpp -o fixed_flush && ./fixed_flush
flushed, g_buf[0]=!
main returning
exit=0
```

开头那个 flushed 是收尾函数打的，g_buf[0] 变成了 !，写入落在了活着的目标上，输出里 main returning 还排在它的后面，您看这两行的次序，收尾跑在了 main 返回的前头。

## 这一案带走了什么

这一案带走的东西咱们归拢一下。全局对象的析构次序跟链接命令反着走，谁排在命令的后面谁提早死，您在链接命令里挪一个 .o 的位置，生死就换了边。ASAN 的栈里找不到 main 不用慌，析构本来跑的就是 exit 的流程，跟 main 是没有关系的。静态局部变量能救构造的时机，析构的次序它就救不了，它的登记走 atexit，晚登记的死就来得早，13 案的修法看着是对的，搬到这一案实测就错了。咱们写析构函数之前问自己一句，它要碰的东西是自己的还是别人的，别人的东西它不碰，收尾要么做进自己拥有的副本，要么就搬进 main 里显式调。

## 参考的材料

参考咱们挑了三份，您顺着读就够用了：

- Itanium C++ ABI 定下了 __cxa_atexit 的登记跟退出时的逆序调用，咱们贴的栈就出自这套机制，原文就在 <https://itanium-cxx-abi.github.io/cxx-abi/abi.html>
- GCC 手册的 Instrumentation Options 一节收着 -fsanitize=address 的开关，您开 sanitizer 用的就是它，原文就在 <https://gcc.gnu.org/onlinedocs/gcc/Instrumentation-Options.html>
- cppreference 的 Storage duration 页写了静态局部变量的构造与析构时机，咱们讲修法一的时候靠的就是它，链接就在 <https://en.cppreference.com/w/cpp/language/storage_duration>
