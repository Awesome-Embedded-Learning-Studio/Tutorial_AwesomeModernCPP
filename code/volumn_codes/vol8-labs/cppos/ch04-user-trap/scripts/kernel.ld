#include "kernel/memory/page_config.h"

OUTPUT_ARCH(riscv)
ENTRY(_start)
SECTIONS {
    . = kKernelText;
    .text : { KEEP(*(.text.boot)) *(.text .text.*) }
    .rodata : { *(.rodata .rodata.* .srodata*) }
    ASSERT(. <= kKernelData, "kernel text exceeds its mapping")
    . = kKernelData;
    .data : { *(.data .data.* .sdata*) }
    .init_array : { KEEP(*(.init_array*)) }
    ASSERT(SIZEOF(.init_array) == 0, "kernel requires constant initialization")
    .bss (NOLOAD) : ALIGN(kPageSize) {
        bss_begin = .;
        *(.bss .bss.* .sbss* COMMON)
        . = ALIGN(kStackAlignment);
        bss_end = .;
        . += kKernelStack;
        stack_top = .;
    }
    ASSERT(stack_top <= kKernelData + kKernelRegion, "kernel data exceeds its mapping")
}
