---
title: "《程序员的自我修养》:链接、装载与库"
sidebar_order: 4
---

# 《程序员的自我修养》:链接、装载与库

这一组实验关注的是现代 C++ 程序比 C 多做出来的那部分工作，目标文件里多出来的符号名，进入和离开 `main` 前后的构造与析构，动态库的导出表，咱们把它们都归在这一组里。Linux 和 Windows 的结果咱们按实际验证的平台分别记录。目标文件和链接的基础在[编译与链接卷](../../../compilation/index.md)里已经讲过了，这里咱们就不重复了。配套代码都在仓库的 `code/volumn_codes/traditional-to-modern-cpp/` 目录下。

- [目标文件里多出来的那些字母:符号名、重载和 extern C](50-objects-and-symbols.md)
- [Linux 共享库对 Windows DLL：同一个加法，Linux 用 3 个库名找到 1 份实现](51-so-and-dll.md)
- [ELF 动态符号对 PE 导入导出：2 个函数藏起 1 个，加法仍得 12](52-elf-dynsym-vs-pe-export.md)
- [增加函数对增加成员：旧程序留了 8 字节，新库却要写 12](53-replace-shared-lib.md)
- [默认入口对自定义入口：初始化表还有 16 字节，2 个全局对象却没构造](54-global-ctors-before-main.md)
- [常量初始化对函数内构造：调用 2 次 get，Foo 只构造了 1 次](55-function-static-init-runtime.md)
- [从 main 返回对直接退出：6 条路径里只有 2 条析构了全局对象](56-exit-path-dtors.md)
- [默认启动对自定义入口：写出 6 字节，静态最小版只做 2 次系统调用](57-custom-entry-minimal.md)
- [空指针对 bad_alloc：分配失败 2 次，构造次数仍是 1](58-minimal-allocator-new-delete.md)
- [只链接对手动遍历：1 个初始化入口构造 2 个对象，析构按相反顺序执行](59-global-ctors-dtors-minimal.md)
