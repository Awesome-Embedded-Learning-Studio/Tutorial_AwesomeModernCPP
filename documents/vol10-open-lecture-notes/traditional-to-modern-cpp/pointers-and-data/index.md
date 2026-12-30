---
title: "《C和指针》:指针与数据"
sidebar_order: 1
---

# 《C和指针》:指针与数据

把一个数组交给函数，函数还知道它有多长吗？把一个地址留给回调，等回调执行，原来的对象还在吗？重读《C和指针》，咱们从这两个问题出发，把同一份输入交给 C 和 C++ 各跑一遍。配套在 `code/volumn_codes/traditional-to-modern-cpp/`，进入同编号的目录就能跑 `./run.sh`。第 04、05、13、14 案还留了试写题，您可以用配套的输入来验自己的版本。

- [malloc 对 placement new：同一个地址上，42 和 73 中间能读什么](01-address-storage-object.md)
- [指针对引用：传 nullptr 有 1 个版本能过，省掉实参却有 2 个报错](02-nullable-pointer-vs-reference.md)
- [void* 对函数模板：同为 4 字节，交换后计数变成了 1069547520](03-void-ptr-vs-template.md)
- [数组形参对数组引用：20 字节进了函数，怎么有一边只剩 8](04-array-decay-info.md)
- [指针加长度对 std::span：3 个区间逐段比，两版的和都一致，下标 3 却出了子区间](05-pointer-len-to-span.md)
- [手算下标对 std::mdspan：16 个位置都对，行列写反却错了 12 个](06-2d-index-vs-mdspan.md)
- [结束符对显式长度：读进 5 字节，strlen 却只数了 2 个](07-nul-bytes-length-vs-terminator.md)
- [C 字符串对 string 和 string_view：改了 1 个字符，哪 2 份仍是 green](08-cstring-string-stringview.md)
- [char 和 unsigned char 对 std::byte：同样左移 1 位，结果有 258 和 2](09-char-uchar-byte.md)
- [malloc 对字符串构造：释放了 32 字节的对象空间，怎么还漏了 257 字节](10-malloc-to-constructor.md)
- [goto cleanup 对 RAII：加了第 4 个失败出口，谁还关了 1 次文件](11-error-cleanup-raii.md)
- [手写动态数组对 vector：第 5 次追加扩到 8，清空后还剩多少容量](12-manual-array-vs-vector.md)
- [函数指针加上下文对 Lambda：都算出 7，包装小闭包分配 0 次，包装大闭包分配 1 次](13-callback-to-lambda.md)
- [va_list 对可变参数模板：3 个数只报 2 个，最大值从 9 变成了 7](14-va-list-to-variadic.md)
- [手动注销对析构时注销：多收到 1 次回调，累加结果从 3 变成了 7](15-callback-raii-wrapper.md)
