find_program(CPPOS_QEMU qemu-system-riscv64 REQUIRED)
set(CPPOS_SBI default CACHE STRING "OpenSBI 固件路径或 default")
set(machine "${CPPOS_QEMU}" -machine virt -m 128M -smp 1 -bios "${CPPOS_SBI}"
    -display none -serial stdio -monitor none -nic none -no-reboot)

add_custom_target(run
    COMMAND ${machine} -kernel $<TARGET_FILE:kernel>
    DEPENDS kernel USES_TERMINAL VERBATIM)
add_custom_target(debug
    COMMAND ${machine} -kernel $<TARGET_FILE:kernel> -S -gdb tcp:127.0.0.1:1234
    DEPENDS kernel USES_TERMINAL VERBATIM)
