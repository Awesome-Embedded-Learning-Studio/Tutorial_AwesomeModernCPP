# One section per adapter so each image links only the instructions it uses.
.section .text.EnvironmentCall,"ax"
.global EnvironmentCall
EnvironmentCall:
    mv a7, a3
    li a6, 0
    ecall
    ret

.section .text.ReadTime,"ax"
.global ReadTime
ReadTime:
    rdtime a0
    ret

.section .text.EnableInterrupt,"ax"
.global EnableInterrupt
EnableInterrupt:
    csrs sie, a0
    ret

.section .text.WaitForInterrupt,"ax"
.global WaitForInterrupt
WaitForInterrupt:
    wfi
    ret

.section .text.ProbeLoad,"ax"
.global ProbeLoad
ProbeLoad:
    ld zero, 0(a0)
    ret

.section .text.ProbeStore,"ax"
.global ProbeStore
ProbeStore:
    sb zero, 0(a0)
    ret
