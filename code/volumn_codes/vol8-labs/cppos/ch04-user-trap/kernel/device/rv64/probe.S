.section .rodata.probe,"a"
.balign 4
.global kProbe
kProbe:
    li a0, 42
    ecall
probe_end:
.balign 8
.global kProbeSize
kProbeSize:
    .quad probe_end - kProbe
