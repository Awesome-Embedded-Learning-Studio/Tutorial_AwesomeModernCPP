# 两个函数分别放进独立的输入节，链接时可以去掉没用到的函数。
.section .text.EnvironmentCall,"ax"
.global EnvironmentCall
EnvironmentCall:
    mv a7, a3
    li a6, 0
    ecall
    ret

.section .text.WaitForInterrupt,"ax"
.global WaitForInterrupt
WaitForInterrupt:
    wfi
    ret
