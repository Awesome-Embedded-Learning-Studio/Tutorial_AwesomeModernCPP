#include "kernel/memory/page_config.h"

OUTPUT_ARCH(riscv)
ENTRY(UserStart)
PHDRS {
    text PT_LOAD FLAGS(5);
    data PT_LOAD FLAGS(6);
}
SECTIONS {
    . = kImageBegin;
    .text : { *(.text .text.*) } :text
    .rodata : { *(.rodata .rodata.* .srodata*) } :text
    . = ALIGN(kPageSize);
    .data : { *(.data .data.* .sdata*) } :data
    .init_array : { KEEP(*(.init_array*)) } :data
    ASSERT(SIZEOF(.init_array) == 0, "user programs require constant initialization")
    .bss (NOLOAD) : { *(.bss .bss.* .sbss* COMMON) } :data
    ASSERT(. <= kImageEnd, "user image too large")
}
