# OpenSBI 把控制权交给这里时，处理器已经进入 Supervisor 态。
.section .text.boot,"ax"
.equ SSTATUS_SIE, 1 << 1
.equ WORD_BYTES, 8
.global _start
_start:
    csrw sie, zero
    csrci sstatus, SSTATUS_SIE
    la sp, stack_top
    la t0, bss_begin
    la t1, bss_end
1:  bgeu t0, t1, 2f
    sd zero, 0(t0)
    addi t0, t0, WORD_BYTES
    j 1b
2:  call KernelMain
3:  wfi
    j 3b
