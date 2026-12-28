find_program(CPPOS_QEMU qemu-system-riscv64 REQUIRED)
set(machine "${CPPOS_QEMU}" -machine virt -m 128M -smp 1 -bios default
    -display none -serial stdio -monitor none -nic none -no-reboot)

add_custom_target(run
    COMMAND ${machine} -kernel $<TARGET_FILE:kernel>
    DEPENDS kernel USES_TERMINAL VERBATIM)
add_custom_target(debug
    COMMAND ${machine} -kernel $<TARGET_FILE:kernel> -S -gdb tcp:127.0.0.1:1234
    DEPENDS kernel USES_TERMINAL VERBATIM)

function(cppos_add_boot_test image)
    # Drive the guest clock by instruction count only during automated tests.
    set(command ${machine} -icount shift=2,sleep=off -kernel "$<TARGET_FILE:${image}>")
    add_test(NAME rv64.${image} COMMAND "${CMAKE_COMMAND}"
        "-DMACHINE=${command}" "-DLOG=$<TARGET_FILE:${image}>.serial.log"
        -P "${PROJECT_SOURCE_DIR}/test/boot.cmake")
    set_tests_properties(rv64.${image} PROPERTIES TIMEOUT 30)
endfunction()
