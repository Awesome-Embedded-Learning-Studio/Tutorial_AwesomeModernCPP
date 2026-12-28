# The context layout is checked against the RV64 register numbers in trap.hpp.
.text
.equ WORD_BYTES, 8
.equ SSTATUS_SPIE, 1 << 5
.equ SSTATUS_SPP, 1 << 8
.equ CTX_PC, 32 * WORD_BYTES
.equ CTX_T6, 31 * WORD_BYTES
.equ KERNEL_FRAME, 16 * WORD_BYTES
.equ SBI_PUTCHAR, 1
.equ SBI_SHUTDOWN, 8

.macro kernel_registers op
    .set offset, 0
    .irp reg,ra,gp,tp,s0,s1,s2,s3,s4,s5,s6,s7,s8,s9,s10,s11
        \op \reg, offset(sp)
        .set offset, offset + WORD_BYTES
    .endr
.endm

# Register x31 (t6) holds the context pointer until the last access.
.macro user_registers op
    .irp index,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16,17,18,19,20,21,22,23,24,25,26,27,28,29,30
        \op x\index, (\index * WORD_BYTES)(t6)
    .endr
.endm

.balign 4
.global RunUser
RunUser:
    addi sp, sp, -KERNEL_FRAME
    kernel_registers sd
    sd sp, 0(a0)
    la t0, from_user
    csrw stvec, t0
    csrw sscratch, a0
    ld t0, CTX_PC(a0)
    csrw sepc, t0
    li t0, SSTATUS_SPIE
    csrw sstatus, t0
    csrw satp, a1
    sfence.vma
    fence.i
    mv t6, a0
    user_registers ld
    ld t6, CTX_T6(t6)
    sret

.balign 4
from_user:
    csrrw t6, sscratch, t6
    beqz t6, supervisor_fault
    user_registers sd
    csrr t0, sstatus
    andi t0, t0, SSTATUS_SPP
    bnez t0, supervisor_fault
    csrrw t0, sscratch, zero
    sd t0, CTX_T6(t6)
    csrr t0, sepc
    sd t0, CTX_PC(t6)
    csrw satp, zero
    sfence.vma
    ld sp, 0(t6)
    kernel_registers ld
    addi sp, sp, KERNEL_FRAME
    csrr a0, scause
    csrr a1, stval
    ret

.balign 4
supervisor_fault:
    li a0, '!'
    li a7, SBI_PUTCHAR
    ecall
    li a7, SBI_SHUTDOWN
    ecall
    j supervisor_fault
