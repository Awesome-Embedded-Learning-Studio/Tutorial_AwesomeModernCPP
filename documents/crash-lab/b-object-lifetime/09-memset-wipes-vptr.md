---
title: "把对象归零，虚表指针也没了：memset 抹掉了头八个字节"
description: "想把对象清成全零，顺手拿 memset 对整个对象铺了一遍 0。多态对象的头 8 个字节是虚表指针，一起被抹成 0，再经指针调虚函数，程序去地址 0 找函数，段错误。同一份源码，g++ -O2 和 clang++ -O2 判决相反：g++ 看穿了局部对象的动态类型，把 draw 直接内联，汇里连一次间接调用都没有，退出码 0；clang++ 老老实实读虚表，读到 0，退出码 139。把指针穿过一个不内联的函数，g++ 也就只能读虚表了。memset 藏进接收 void* 的辅助函数后，两家编译器的警告都不响。治本是让类型自己说清楚归零是什么意思，头 8 个字节从来不是给用户铺的。"
chapter: 15
order: 9
difficulty: intermediate
platform: host
reading_time_minutes: 14
tags:
  - host
  - cpp-modern
  - intermediate
  - 内存安全
  - 类型安全
  - 调试
prerequisites:
  - "卷一·ch04：指针基础"
related:
  - "借来的字符串，主人已经走了:string_view 接了临时 string"
  - "同一块内存，我释放了两次:double free"
cpp_standard: [11, 17]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 把对象归零，虚表指针也没了：memset 抹掉了头八个字节

这一案咱们写给写过清空对象代码的您。您也许接过一个老接口，文档让您调它之前把结构体清零，您也就照着写了一句 `memset`，不过对象带虚函数，头 8 个字节就和别的成员一起被铺成了 0。您手边有 g++ 或者 clang++，有 GDB 的话可以跟着看它崩在哪一条指令。读完这篇您能说出为什么同一份源码在 g++ -O2 下活着、在 clang++ -O2 下死掉，也知道编译器在哪一步替您挡了、哪一步没挡。

## 怎么走到这一步

写这段代码的人想给 `Button` 加一个恢复默认的操作。他记得 C 里清结构体就是拿 `memset` 铺一遍的，于是他写了一个叫 `reset_bytes` 的函数，把整个对象都铺成了 0。咱们把 `crash.cpp` 的 `main` 函数本体照源码贴在下面，读者您往下看，类型定义和 `reset_bytes` 当然一并带上，`reset_bytes` 头上的 `noinline` 属性咱们省了，完整版您去配套代码里看：

```cpp
struct Widget {
    virtual void draw() { std::printf("Widget::draw\n"); }
    virtual ~Widget() = default;
};

struct Button : Widget {
    int width = 80;
    void draw() override { std::printf("Button::draw width=%d\n", width); }
};

void reset_bytes(void* p, unsigned long n) { std::memset(p, 0, n); }

int main() {
    Button b;
    b.draw();

    reset_bytes(&b, sizeof b);

    // 想把对象归零后再画一次。虚表指针已经是 0 了。
    Widget* p = &b;
    std::printf("about to draw through pointer, vptr=%p\n", *reinterpret_cast<void**>(p));
    p->draw();
    std::printf("survived\n");
    return 0;
}
```

`Button` 在内存里是分三段的。头 8 个字节是虚表指针待的地方，它指着 `Button` 的虚表，往后的 `width` 占 4 个字节，剩下的 4 个字节拿去对齐，咱们数下来 `sizeof b` 一共是 16 个字节。`reset_bytes` 拿到的只有一个 `void*`，它不知道也不关心里面有什么，把 16 个字节全给铺成了 0，虚表指针成了 0，`width` 也跟着成了 0。接下来就轮到 `p->draw()` 了，您跟着指令走一遍：它得从 `p` 指向的地方读出虚表指针，再去虚表里查 `draw` 的地址到底是多少。可虚表指针偏偏已经是 0，它就去读地址 0 里的函数地址了，而 x86-64 上地址 0 不可读，程序到这里就段错误了。

配套的代码放在 `code/volumn_codes/crash-lab/09-memset-wipes-vptr/`，您打开看，`crash.cpp` 就是上面贴的这段，`fixed.cpp` 放的就是修法，`probe.cpp` 装了四个小对照实验。您构建好以后自己跑一遍 `crash`，看到的应该是这样：

```text
Segmentation fault
```

咱们看到的退出码是 139，屏幕上就剩下了这一行，它还是 shell 给咱们报出来的段错误。您会注意到连 `memset` 之前那次正常的 `draw` 都没打出来，那是 `stdout` 接到管道时改成了全缓冲，进程崩了没来得及 flush，`printf` 的两行输出就全丢了。您在自己的终端里直接跑，或者您在前面加一个 `stdbuf -oL`，就能看到崩前的两行：

```text
Button::draw width=80
about to draw through pointer, vptr=(nil)
```

程序崩了，崩前的两行您总算看得见了。您要是拿 g++ 开 `-O2` 再跑一次，另一种结局就来了：

```text
Button::draw width=80
about to draw through pointer, vptr=(nil)
Button::draw width=0
survived
```

咱们把两份输出摆在一起，蹊跷就出来了：虚表指针明明已经是 `(nil)` 了，`p->draw()` 居然还是正常跑完了，连 `width` 被抹成 0 都打印了出来。它为什么没崩，咱们隔一节拆给您看。

## 编译器为什么没拦

g++ 其实有一条专门的警告。`warning_demo.cpp` 放进了配套目录，是咱们另写的一个最小示例，里面放一个带虚函数的类 `Derived`，同一句 `memset` 直接写在了它的 `main` 里，您要是把 `memset` 直接写在调用点，`-Wall -Wextra` 下它就会报这么一条：

```text
warning_demo.cpp:24:16: warning: 'void* memset(void*, int, size_t)' clearing an object of type 'struct Derived' with no trivial copy-assignment; use assignment or value-initialization instead [-Wclass-memaccess]
```

clang++ 对同一份 `warning_demo.cpp` 里调用点直接 `memset` 的报法更直白一些，它后面还跟着报了一条 note 和一句 `1 warning generated`，咱们只贴警告那一行：

```text
warning_demo.cpp:24:17: warning: destination for this 'memset' call is a pointer to dynamic class 'Derived'; vtable pointer will be overwritten [-Wdynamic-class-memaccess]
```

两条警告的行号都是 24，列号差了 1，g++ 的 16 是参数的起点，clang++ 的 17 是 `&d` 的地址。两家都看见了，看见的还是同一件事。可是本案的 `memset` 藏在了 `reset_bytes` 里，参数的类型是 `void*`，调用点传进去的只是一个地址和一个长度罢了。编译器到了调用点，它看见 `main` 把一个 `Button` 的地址转成了 `void*` 交给一个函数，这一步是合法的。进了 `reset_bytes`，它看见的是往一段 `void*` 里铺 0，也是合法的。咱们站到编译器的位置看一遍，两处各看各的，哪一处都看不出是带虚表的对象。咱们实测了 `crash.cpp` 在 g++ 和 clang++ 下 `-Wall -Wextra` 的警告条数，测出来的都是 0。

这套警告拦得住您随手写在调用点的那句 `memset`，拦不住封装成通用函数的清零。封装过的写法在项目里更常见，不过也更难查，您排查的时候得多留一个心眼。

## 两种判决：g++ 不读虚表，clang++ 读

咱们把 `crash.cpp` 交给四个编译器配置：

| 编译器 | 选项 | 退出码 | 行为 |
|---|---|---|---|
| g++ | -O0 | 139 | 读虚表，读到 0，段错误 |
| g++ | -O2 | 0 | 不读虚表，`draw` 直接内联 |
| clang++ | -O0 | 139 | 读虚表，读到 0，段错误 |
| clang++ | -O2 | 139 | 读虚表，读到 0，段错误 |

`-O0` 下两家的判决一样，都老老实实地读虚表。`-O2` 下 g++ 做了一件事，叫去虚化：它看见 `b` 是 `main` 里构造出来的 `Button`，整个函数里没有任何地方能让 `b` 变成别的类型，所以 `p->draw()` 的最终覆盖者只能是 `Button::draw`，它当然也就不必去虚表里查了。咱们查汇编就能看出来，g++ -O2 的 `main` 里 `call *` 一类的间接调用一次都没有，`Button::draw` 的 `printf` 被直接内联到了 `main` 里。

clang++ -O2 倒是没做这一步，咱们来看看它的 `main` 汇编长什么样，这里贴的是节选，分号后面是咱们加的注解：

```text
callq   _Z11reset_bytesPvm    ; 调 reset_bytes,名字被修饰成了 _Z11reset_bytesPvm
movq    (%rsp), %r14          ; 读虚表指针
callq   printf@PLT
callq   *(%r14)               ; 间接调用,跳到 0
callq   puts@PLT
```

`movq (%rsp), %r14` 把被 `memset` 抹成 0 的虚表指针搬进了 `%r14`，咱们接着看后面的间接调用：`callq *(%r14)` 把 `%r14` 当成了地址，要到地址 0 处读函数地址，程序到这里就崩了。

两家编译器都没做错什么。C++ 标准对用户自己抹掉虚表指针的做法没有任何规定，那就属于咱们平常说的未定义行为，编译器做什么都对。g++ 的去虚化在赌 `b` 的动态类型没变过，这笔赌注在合法的代码里永远成立，放到本案里就输了。而 clang++ 没下这笔注，所以老老实实地读虚表，反倒把 bug 暴露了出来，咱们还得谢谢它。

## g++ 到底什么时候不读虚表

`probe.cpp` 专门探的就是这个边界。同一个 `memset` 咱们原样放着，写了四种用法，g++ 和 clang++ 各跑了一遍 `-O2`：

| 场景 | g++ -O2 | clang++ -O2 |
|---|---|---|
| 局部对象，局部指针 | 不读，活着 | 读，崩 |
| 全局对象，局部指针 | 不读，活着 | 读，崩 |
| 指针穿过不内联的函数 | 读，崩 | 读，崩 |
| 运行期才知道动态类型 | 读，崩 | 读，崩 |

您构建好以后 `./probe local`、`./probe global`、`./probe arg`、`./probe runtime` 各跑一次，g++ 和 clang++ 您各编一遍，就能把上面的表格自己填出来。

第二行就有意思了。您把对象挪到全局，全局场景用的就是 `probe.cpp` 里那个 `g_button`，它的地址理论上可以被别的翻译单元看到，别处也可能拿它做点什么，g++ 当然照样不读虚表。g++ 认定本翻译单元里没人改过 `g_button` 的动态类型，而 `memset` 把头 8 个字节的虚表指针写成 0 的事在 g++ 眼里只是对一段字节的普通写入，算不上改了动态类型。

分界线落在了第三行。指针穿过 `draw_via(Widget* p)` 这个不内联的函数以后，g++ 眼里就只剩一个传进来的 `Widget*`，它不知道咱们调用的时候会不会传一个 `Slider` 进来（`probe.cpp` 里还写了这么一个派生类），只能老老实实地读虚表。第四行也是一样的道理，您从 `argc` 就能看出来：`argc` 的值要运行期才知道，动态类型也就得运行期才知道了。

咱们回到本案，`crash.cpp` 里偏偏有个巧合：`reset_bytes` 不内联，不过 `p->draw()` 这一句没穿过任何函数，`p` 就是 `&b` 了，g++ 一眼就看穿了。您要是把 `p->draw()` 也包进一个不内联的函数里，g++ 就同样会崩给您看。

## GDB 里看它死在哪

您拿 g++ -O0 编一份带调试信息的出来，咱们把它放进 GDB 里跑：

```text
(gdb) run
Program received signal SIGSEGV, Segmentation fault.
0x0000555555555225 in main () at crash.cpp:41
41      p->draw();
(gdb) x/i $pc
=> 0x555555555225 <main()+116>:  mov    (%rax),%rdx
(gdb) p p
$1 = (Widget *) 0x7fffffffd5d0
(gdb) p *p
$2 = {_vptr.Widget = 0x0}
```

栈顶停在 `main` 的第 41 行，崩的是 `mov (%rax),%rdx` 这一句。它前面两条指令是这么排的：`mov -0x38(%rbp),%rax` 取的是 `p`，`48` 开头是 64 位装载的前缀，整条指针都装进了 `%rax`，GDB 里 `p p` 打出来的 `0x7fffffffd5d0` 就是它，而 `mov (%rax),%rax` 拿 `p` 当地址，把对象头 8 个字节的虚表指针读进了 `%rax`，读出来的已经是 0。崩的这一句本来该拿 `%rax` 里的虚表指针当地址，到虚表里把 `draw` 的函数地址读进 `%rdx`，而 `%rax` 此时是 0，拿 0 当地址去读内存就崩了，所以崩点那里 `%rax` 和 `%rdx` 都是 0。`%rax` 里的 0 是上一步读进来的虚表指针，跟 `p` 对不上号了，`%rdx` 里的 0 是 `printf` 返回后就有的，而 glibc 并不保证调用完了还把这个寄存器给您留着，到崩点以前再没有别的指令碰过它。它后面的指令也念给您听，`mov -0x38(%rbp),%rax` 是把 `p` 重新装回去当 `this` 用的，真正的间接调用 `call *%rdx` 排在 `main()+126`，程序还没走到那里就崩了，崩的地方就是把 0 当地址去读函数地址的那一步。

您再敲一句 `p *p`，GDB 给咱们打出 `_vptr.Widget = 0x0`，它自己倒是认得头 8 个字节是虚表指针。clang++ -O2 的栈顶略有不同，它崩的指令换成了 `call *(%r14)`：clang++ 用一条 `movq (%rsp),%r14` 把虚表指针装进了寄存器，这一步过了，崩在后面的间接调用上，那一下拿 0 当地址去读的正是函数地址。两家的栈顶都落在 `main` 里，可不是有些人以为的 `0x0 in ??`，那得是跳到地址 0 之后才会看到的栈，咱们这一案还没跳到地址 0 就崩了。

## 修法：让类型自己说归零是什么意思

`memset` 假装的归零对每种类型都是同一个意思，它的办法是全字节铺 0。`int` 的每个字节都是自己的数据，全铺成 0 也就是归零了，换 `Button` 就不是了。`Button` 的归零是 `width` 回到 80，而虚表指针一动不动，这件事咱们只有问 `Button` 自己才知道：

```cpp
struct Button : Widget {
    int width = 80;
    void draw() override { std::printf("Button::draw width=%d\n", width); }

    void reset() { width = 80; }   // 成员归零,虚表指针不碰
};
```

您要是确实想要一个全新的 `Button`，咱们重新构造一个就行，旧的交给析构函数：

```cpp
b.~Button();
new (&b) Button;
```

`fixed.cpp` 里咱们把两条路都走了一遍，三条 `draw` 都正常跑完了，看到的退出码是 0。您编一份 `fixed` 自己跑，输出的结果能对得上。

## 这一案带走了什么

写这段代码的人想要的是恢复默认，他手边的工具却是 C 时代留下的 `memset`，工具和目的对不上。多态对象的头 8 个字节是编译器放的虚表指针，它不是用户的数据，更不是咱们该动的数据，用户的手就不该碰它。

编译器在这一案里帮了咱们一半。`memset` 直接写在调用点的时候，咱们还能收到 g++ 和 clang++ 的警告，可您把 `memset` 藏进 `void*` 函数以后，两家的警告就都哑了。g++ -O2 的去虚化又替您挡住了一次崩溃，它赌对了 `b` 的动态类型，连虚表都不读就把您放过去了，bug 被完整地盖住，直到您换 clang++ 或者把指针穿过一个函数为止。咱们得说 bug 被盖住可不是好事，它会在您最没想到的编译器上冒出来。

咱们把配套代码放在 `code/volumn_codes/crash-lab/09-memset-wipes-vptr/`，`crash` 和 `fixed` 接受的编译选项在 `CMakeLists.txt` 里，`probe` 接受您传的一个参数，`local`、`global`、`arg`、`runtime` 四个场景任您挑。您换一个编译器试的话，去虚化的边界多半会变，那是各家优化策略不同造成的，道理还是一样的。

## 参考

- [Itanium C++ ABI: Pointer to Member Functions](https://itanium-cxx-abi.github.io/cxx-abi/abi.html#member-function-pointers)，虚表布局的正本
- GCC 的 [`-Wclass-memaccess`](https://gcc.gnu.org/onlinedocs/gcc/Warning-Options.html)，clang 的 [`-Wdynamic-class-memaccess`](https://clang.llvm.org/docs/DiagnosticsReference.html#wdynamic-class-memaccess)
