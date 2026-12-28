---
title: 'cppos 课程目录'
status: draft
created: 2026-12-27
---

# cppos 课程目录

课程路线和各站的分篇已经核准。13 站共 83 篇正文已成稿，仍需作者验声。2026-12-28 新增第 0 站（ch00-prerequisites，RISC-V 预备知识 6 篇），它不算进十三站的实验，合计 89 篇。[项目导读《cppos：用 C++ 写一个小小的操作系统》](../../vol8-domains/operating-system/cppos/index.md)和各站的目录页不计入篇数。

## [第 0 站 先把 RISC-V 和这台虚拟机认一遍](../../vol8-domains/operating-system/cppos/ch00-prerequisites/index.md)（ch00-prerequisites）

写内核之前先把后面要用到的 RISC-V 知识认一遍，不写内核，每篇末尾一个几分钟的小实验。

1. [rv64imac_zicsr_zifencei，这一串字母选了哪些指令？](../../vol8-domains/operating-system/cppos/ch00-prerequisites/01-isa-and-march.md)
2. [a0 和 x10 是同一个寄存器吗？32 个整数寄存器各管什么](../../vol8-domains/operating-system/cppos/ch00-prerequisites/02-registers.md)
3. [反汇编里的地址、机器码和伪指令，怎么对着读？](../../vol8-domains/operating-system/cppos/ch00-prerequisites/03-read-objdump.md)
4. [一个 .S 文件从上到下：节、标签、宏，还有 sfence.vma](../../vol8-domains/operating-system/cppos/ch00-prerequisites/04-asm-file.md)
5. [三个特权级，各自的寄存器谁能动？](../../vol8-domains/operating-system/cppos/ch00-prerequisites/05-privilege-csr.md)
6. [ecall 一执行，处理器替咱们做了哪几件事？](../../vol8-domains/operating-system/cppos/ch00-prerequisites/06-trap-sbi.md)

## [第 1 站 让内核运行起来](../../vol8-domains/operating-system/cppos/ch01-boot/index.md)（ch01-boot）

内核在 `QEMU` 里跑起来，打印 `cppos: supervisor online`，请求固件把模拟的机器关掉。

1. [第一次启动 C++ 内核](../../vol8-domains/operating-system/cppos/ch01-boot/01-first-boot.md)
2. [给 RISC-V 编译第一个 C++ 函数](../../vol8-domains/operating-system/cppos/ch01-boot/02-cross-compile.md)
3. [把内核链接起来，用 GDB 停在第一条指令上](../../vol8-domains/operating-system/cppos/ch01-boot/02-cross-compile.md)
4. [从汇编调用 C++ 函数，找找栈上的 42](../../vol8-domains/operating-system/cppos/ch01-boot/03-boot-asm.md)
5. [给内核的 .bss 清零，怎么一次也没写？](../../vol8-domains/operating-system/cppos/ch01-boot/03-boot-asm.md)
6. [谁来调用全局对象的构造函数？](../../vol8-domains/operating-system/cppos/ch01-boot/03-boot-asm.md)
7. [从一个小写的 c 开始，给内核写个控制台](../../vol8-domains/operating-system/cppos/ch01-boot/04-console.md)
8. [从 C++ 函数返回，为什么关不了机？](../../vol8-domains/operating-system/cppos/ch01-boot/05-shutdown.md)
9. [清零的代码删掉了，测试怎么还通过了？](../../vol8-domains/operating-system/cppos/ch01-boot/06-boot-lab.md)

## [第 2 站 管理物理内存](../../vol8-domains/operating-system/cppos/ch02-frames/index.md)（ch02-frames）

内核开始自己管理物理内存，一页一页地拿和还。

1. [RV64 内核里，哪些 C++ 头文件还能用？](../../vol8-domains/operating-system/cppos/ch02-frames/01-headers.md)
2. [占了 4096 字节，怎么还要写 alignas？](../../vol8-domains/operating-system/cppos/ch02-frames/02-page.md)
3. [写一个页池，take 拿一页，release 还一页](../../vol8-domains/operating-system/cppos/ch02-frames/03-pool.md)
4. [还回来的页，再借出去之前要清零](../../vol8-domains/operating-system/cppos/ch02-frames/04-reuse.md)
5. [给 unique_ptr 配一个还页的删除器](../../vol8-domains/operating-system/cppos/ch02-frames/05-owner.md)
6. [页还了还去读，能不能把那一行找出来？](../../vol8-domains/operating-system/cppos/ch02-frames/06-host-tests.md)
7. [让内核自己报数，free pages: 256](../../vol8-domains/operating-system/cppos/ch02-frames/07-boot-pages.md)

## [第 3 站 给内核装上虚拟内存](../../vol8-domains/operating-system/cppos/ch03-sv39/index.md)（ch03-sv39）

两棵 Sv39 页表对同一个虚拟地址各自读写、各自检查权限，销毁后 256 页全数归还。

1. [虚拟地址怎么变成物理地址，拿 Sv39 手算一次页号](../../vol8-domains/operating-system/cppos/ch03-sv39/01-page-number.md)
2. [给内核建一棵页表，恒等映射原样写进去](../../vol8-domains/operating-system/cppos/ch03-sv39/02-kernel-tree.md)
3. [用 `map` 映射一页内存，缺了分支怎么办？](../../vol8-domains/operating-system/cppos/ch03-sv39/03-map.md)
4. [用软件查表写 `read` 和 `write`，跨页的请求按页逐段搬](../../vol8-domains/operating-system/cppos/ch03-sv39/04-copy.md)
5. [同一个虚拟地址，两棵树各自读写，权限也各自检查](../../vol8-domains/operating-system/cppos/ch03-sv39/05-two-spaces.md)
6. [销毁一棵页表，用户页按层归还，恒等映射的内存不释放](../../vol8-domains/operating-system/cppos/ch03-sv39/06-release.md)
7. [在内核里用 C++23 查页表](../../vol8-domains/operating-system/cppos/ch03-sv39/07-software-walk.md)

## [第 4 站 第一次进入用户态](../../vol8-domains/operating-system/cppos/ch04-user-trap/index.md)（ch04-user-trap）

一段只有两条指令的用户程序跑进用户态，一条 `ecall` 把 42 带回内核。

1. [从 Supervisor 态到用户态，处理器怎么走过去？](../../vol8-domains/operating-system/cppos/ch04-user-trap/01-privilege.md)
2. [用户的第一段程序只有两条指令](../../vol8-domains/operating-system/cppos/ch04-user-trap/02-probe.md)
3. [把寄存器排进上下文结构，0 号位置放内核栈指针](../../vol8-domains/operating-system/cppos/ch04-user-trap/03-context.md)
4. [写好 satp，页表从这一刻开始管地址翻译](../../vol8-domains/operating-system/cppos/ch04-user-trap/04-satp.md)
5. [用户栈在 sret 之前就装好，sret 把处理器送进用户态](../../vol8-domains/operating-system/cppos/ch04-user-trap/05-sret.md)
6. [ecall 之后，内核怎么把 a0 里的 42 保存下来？](../../vol8-domains/operating-system/cppos/ch04-user-trap/06-ecall.md)

## [第 5 站 装载一个真正的程序](../../vol8-domains/operating-system/cppos/ch05-elf/index.md)（ch05-elf）

用户程序连成自己的 ELF，内核校验后按段装进映射好的内存。

1. [用户程序和内核分开编译，各自连成 ELF](../../vol8-domains/operating-system/cppos/ch05-elf/01-two-images.md)
2. [打开 ELF 文件，从文件头读起](../../vol8-domains/operating-system/cppos/ch05-elf/02-file-header.md)
3. [程序头表说清每一段装到哪个虚拟地址](../../vol8-domains/operating-system/cppos/ch05-elf/03-program-headers.md)
4. [装载 ELF 前，怎么检查文件头、程序头和各段的范围？](../../vol8-domains/operating-system/cppos/ch05-elf/04-validate.md)
5. [按段填好物理页，再建立用户映射](../../vol8-domains/operating-system/cppos/ch05-elf/05-map-segments.md)
6. [用户栈上摆好参数，程序从 a0 拿到它](../../vol8-domains/operating-system/cppos/ch05-elf/06-stack-argument.md)
7. [第一个真正的用户程序跑完，退出值 42 交还内核](../../vol8-domains/operating-system/cppos/ch05-elf/07-exit.md)

## [第 6 站 让程序请求内核帮忙](../../vol8-domains/operating-system/cppos/ch06-syscalls/index.md)（ch06-syscalls）

用户程序请内核代为输出，`write` 和 `exit` 两个系统调用打通，`hello` 打出 `hello from user`。

1. [给系统调用编号，内核和程序约好一张号码表](../../vol8-domains/operating-system/cppos/ch06-syscalls/01-call-numbers.md)
2. [用户递来的地址，内核怎么知道能不能读](../../vol8-domains/operating-system/cppos/ch06-syscalls/02-user-address.md)
3. [一次 write 最多搬 512 字节](../../vol8-domains/operating-system/cppos/ch06-syscalls/03-write.md)
4. [系统调用返回，程序从 ecall 的下一条指令接着跑](../../vol8-domains/operating-system/cppos/ch06-syscalls/04-resume.md)
5. [让 hello 自己打出 hello from user](../../vol8-domains/operating-system/cppos/ch06-syscalls/05-hello.md)

## [第 7 站 让多个进程轮流运行](../../vol8-domains/operating-system/cppos/ch07-processes/index.md)（ch07-processes）

`worker` 的 `A` 和 `B` 轮流打出 `running` 和 `resumed`，全部退出后页池回到 256 页。

1. [同一个程序跑两回，进程表里记几份？](../../vol8-domains/operating-system/cppos/ch07-processes/01-process-table.md)
2. [按名字找程序，给第一个进程发 1 号](../../vol8-domains/operating-system/cppos/ch07-processes/02-spawn.md)
3. [调用 Yield，把处理器让给别人](../../vol8-domains/operating-system/cppos/ch07-processes/03-yield.md)
4. [轮到谁了？换上它的寄存器和页表](../../vol8-domains/operating-system/cppos/ch07-processes/04-round-robin.md)
5. [让 worker 自己核对进程号](../../vol8-domains/operating-system/cppos/ch07-processes/05-worker.md)
6. [两个进程都退出了，咱们的 256 页呢？](../../vol8-domains/operating-system/cppos/ch07-processes/06-reap.md)

## [第 8 站 等待一个程序结束](../../vol8-domains/operating-system/cppos/ch08-wait/index.md)（ch08-wait）

`parent` 从子进程收回退出码 37，再收一次得到 -1。

1. [用 Spawn 启动一个子进程](../../vol8-domains/operating-system/cppos/ch08-wait/01-spawn.md)
2. [在进程表里记下谁启动了谁](../../vol8-domains/operating-system/cppos/ch08-wait/02-parent.md)
3. [父进程已经在等了，谁把 37 交回来？](../../vol8-domains/operating-system/cppos/ch08-wait/03-wait.md)
4. [子进程已经退出了，僵尸进程还留着什么？](../../vol8-domains/operating-system/cppos/ch08-wait/04-zombie.md)
5. [同一个退出码，咱们能收几回？](../../vol8-domains/operating-system/cppos/ch08-wait/05-reap.md)

## [第 9 站 别让一个程序霸占处理器](../../vol8-domains/operating-system/cppos/ch09-preempt/index.md)（ch09-preempt）

定时中断到点换人，`busy` 的两条输出之间插进了一条 `mark: running`。

1. [一亿轮循环，另一个程序要等多久？](../../vol8-domains/operating-system/cppos/ch09-preempt/01-busy.md)
2. [十毫秒以后，怎么让处理器通知内核？](../../vol8-domains/operating-system/cppos/ch09-preempt/02-deadline.md)
3. [时间到了，内核正写着串口怎么办？](../../vol8-domains/operating-system/cppos/ch09-preempt/03-interrupt.md)
4. [这回轮到 mark 了，busy 从哪儿接着算？](../../vol8-domains/operating-system/cppos/ch09-preempt/04-round-robin.md)

## [第 10 站 给程序安个家](../../vol8-domains/operating-system/cppos/ch10-ramfs/index.md)（ch10-ramfs）

程序搬进内存目录，`ls` 念出名字，`ps` 列出进程的编号、状态和名字，`mem` 报出剩余页数。

1. [已经能按名字启动程序了，咱们还要目录做什么？](../../vol8-domains/operating-system/cppos/ch10-ramfs/01-directory.md)
2. [用 mount 把编好的程序一个个挂进目录](../../vol8-domains/operating-system/cppos/ch10-ramfs/02-mount.md)
3. [启动进程时，内核改去目录里找程序](../../vol8-domains/operating-system/cppos/ch10-ramfs/03-spawn.md)
4. [父进程启动 ls，程序名按什么顺序排？](../../vol8-domains/operating-system/cppos/ch10-ramfs/04-ls.md)
5. [父进程启动 ps，怎么把自己打印成了 waiting？](../../vol8-domains/operating-system/cppos/ch10-ramfs/05-ps.md)
6. [父进程启动 mem，页池里怎么少了二十页？](../../vol8-domains/operating-system/cppos/ch10-ramfs/06-mem.md)

## [第 11 站 读写自己的文件](../../vol8-domains/operating-system/cppos/ch11-files/index.md)（ch11-files）

`write` 存进去的字，`cat` 能再念出来，程序的名字不许被文件覆盖，保存失败也不动旧内容。

1. [目录里能放程序了，数据文件还没有地方存](../../vol8-domains/operating-system/cppos/ch11-files/01-directory.md)
2. [目录旁边开一块存储区，文件按名字保存](../../vol8-domains/operating-system/cppos/ch11-files/02-storage.md)
3. [Save 和 Load 把字节搬进搬出](../../vol8-domains/operating-system/cppos/ch11-files/03-transfer.md)
4. [父进程启动 write，把参数存成文件](../../vol8-domains/operating-system/cppos/ch11-files/04-write.md)
5. [父进程启动 cat，按字节把文件念出来](../../vol8-domains/operating-system/cppos/ch11-files/05-cat.md)
6. [拿程序的名字存文件，目录拒绝写入](../../vol8-domains/operating-system/cppos/ch11-files/06-read-only.md)
7. [保存失败不动旧内容，再读还是原来那份](../../vol8-domains/operating-system/cppos/ch11-files/07-preserve.md)

## [第 12 站 写一个自己的 Shell](../../vol8-domains/operating-system/cppos/ch12-shell/index.md)（ch12-shell）

终端里出现 `cppos>`，敲 `hello` 出结果，敲 `exit` 退出后全部进程回收干净。

1. [敲下一个 K，哪个进程能读到它？](../../vol8-domains/operating-system/cppos/ch12-shell/01-read.md)
2. [敲错了一个字母，能退回去吗？](../../vol8-domains/operating-system/cppos/ch12-shell/02-line.md)
3. [开机的头一个程序，为什么不直接跑 shell？](../../vol8-domains/operating-system/cppos/ch12-shell/03-init.md)
4. [让 cppos> 留在屏幕上，等咱们敲一行字](../../vol8-domains/operating-system/cppos/ch12-shell/04-prompt.md)
5. [敲 help 有回应，怎么在目录里找不到它？](../../vol8-domains/operating-system/cppos/ch12-shell/05-command.md)
6. [子进程跑完了，那个 1 去了哪儿？](../../vol8-domains/operating-system/cppos/ch12-shell/06-status.md)
7. [看见提示符再发一行，让脚本替咱们敲命令](../../vol8-domains/operating-system/cppos/ch12-shell/07-console-test.md)

## [第 13 站 一个程序出错，其他程序怎么办](../../vol8-domains/operating-system/cppos/ch13-isolation/index.md)（ch13-isolation）

`fault` 出错退出，提示符回来了还能接着敲 `hello`，最外层 `shell` 退出才全部回收并关机。

1. [同一个全局变量，两个进程各自读到了什么？](../../vol8-domains/operating-system/cppos/ch13-isolation/01-private-pages.md)
2. [让 fault 读一回空地址，再试试内核和代码页](../../vol8-domains/operating-system/cppos/ch13-isolation/02-fault.md)
3. [究竟是谁访问了哪个地址？让内核把出错的缘由打出来](../../vol8-domains/operating-system/cppos/ch13-isolation/03-report.md)
4. [让出错的进程退掉，Shell 收到的 141 是哪来的？](../../vol8-domains/operating-system/cppos/ch13-isolation/04-status.md)
5. [fault 退出以后，回来的是原来那个 Shell 吗？](../../vol8-domains/operating-system/cppos/ch13-isolation/05-prompt.md)
6. [让 check 连着创建子进程，再试一次刚好越界的读写](../../vol8-domains/operating-system/cppos/ch13-isolation/06-check.md)
7. [同样敲 exit，怎么一回又有提示符，一回就关机了？](../../vol8-domains/operating-system/cppos/ch13-isolation/07-exit.md)
