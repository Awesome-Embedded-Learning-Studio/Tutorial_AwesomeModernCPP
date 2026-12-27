find_program(CPPOS_LLD ld.lld REQUIRED)
add_library(rv64 INTERFACE)
target_link_libraries(rv64 INTERFACE common)

# 只把裸机头文件加到 RV64 的 C++ 目标，Linux 测试仍用本机的标准库。
set(CPPOS_RV64_CXX_HEADERS "$ENV{CPPOS_RV64_CXX_HEADERS}" CACHE PATH
    "Bare-metal libstdc++ include/c++/<version> directory")
if(CPPOS_RV64_CXX_HEADERS)
    file(GLOB configs "${CPPOS_RV64_CXX_HEADERS}/riscv*-elf/rv64imac/lp64/bits/c++config.h")
    if(NOT configs OR NOT EXISTS "${CPPOS_RV64_CXX_HEADERS}/memory")
        message(FATAL_ERROR "Check CPPOS_RV64_CXX_HEADERS: ${CPPOS_RV64_CXX_HEADERS}")
    endif()
    list(GET configs 0 config)
    get_filename_component(rv64_config "${config}/../.." ABSOLUTE)
    target_include_directories(rv64 SYSTEM INTERFACE
        "$<$<COMPILE_LANGUAGE:CXX>:${CPPOS_RV64_CXX_HEADERS};${rv64_config}>")
endif()

set(ISA --target=riscv64-unknown-elf -march=rv64imac_zicsr_zifencei -mabi=lp64 -mno-relax)
target_compile_options(rv64 INTERFACE ${ISA} -mcmodel=medany
    "$<$<COMPILE_LANGUAGE:CXX>:-O2;-ffreestanding;-fno-exceptions;-fno-rtti;-fno-stack-protector;-fno-threadsafe-statics;-msmall-data-limit=0;-ffunction-sections;-fdata-sections>")
target_link_options(rv64 INTERFACE ${ISA} -nostdlib "-fuse-ld=${CPPOS_LLD}" -Wl,--gc-sections)

# Expand the same layout constants that the C++ page tables use, once per script.
set(script_dir "${PROJECT_BINARY_DIR}/generated/scripts")
file(MAKE_DIRECTORY "${script_dir}")
foreach(script IN ITEMS kernel.ld user.ld)
    set(source "${PROJECT_SOURCE_DIR}/scripts/${script}")
    add_custom_command(OUTPUT "${script_dir}/${script}"
        COMMAND "${CMAKE_ASM_COMPILER}" -E -P -x assembler-with-cpp
            "-I${PROJECT_SOURCE_DIR}" "${source}" -o "${script_dir}/${script}"
        DEPENDS "${source}" "${PROJECT_SOURCE_DIR}/kernel/memory/page_config.h"
        VERBATIM)
    add_custom_target(${script}_script DEPENDS "${script_dir}/${script}")
endforeach()

function(cppos_link_script target script)
    add_dependencies(${target} ${script}_script)
    target_link_options(${target} PRIVATE "-Wl,-T,${script_dir}/${script}")
    set_property(TARGET ${target} APPEND PROPERTY LINK_DEPENDS "${script_dir}/${script}")
endfunction()

function(cppos_image kernel)
    set(dir "${CMAKE_CURRENT_BINARY_DIR}/${kernel}-programs")
    add_library(${kernel}_runtime OBJECT boot/user.cpp user/runtime/runtime.cpp
        base/bytes.cpp kernel/device/rv64/cpu.S)
    target_link_libraries(${kernel}_runtime PUBLIC rv64)
    target_compile_options(${kernel}_runtime PUBLIC "$<$<COMPILE_LANGUAGE:CXX>:${ARGN}>")

    set(images ".section .rodata.images,\"a\"\n")
    set(table ".balign 8\n.global kPrograms\nkPrograms:\n")
    set(programs "")
    # Keep the guest directory sorted by command name, independent of source layout.
    foreach(source IN ITEMS
            user/diagnostics/busy.cpp
            user/commands/cat.cpp
            user/diagnostics/check.cpp
            user/diagnostics/fault.cpp
            user/commands/hello.cpp
            user/system/init.cpp
            user/commands/ls.cpp
            user/diagnostics/mark.cpp
            user/commands/mem.cpp
            user/commands/ps.cpp
            user/system/shell.cpp
            user/diagnostics/test.cpp
            user/commands/write.cpp)
        get_filename_component(app "${source}" NAME_WE)
        set(target ${kernel}_app_${app})
        add_executable(${target} "${source}")
        target_link_libraries(${target} PRIVATE ${kernel}_runtime)
        target_link_options(${target} PRIVATE -s)
        cppos_link_script(${target} user.ld)
        set_target_properties(${target} PROPERTIES OUTPUT_NAME ${app} SUFFIX .elf
            RUNTIME_OUTPUT_DIRECTORY "${dir}")
        list(APPEND programs ${target})
        string(APPEND images "name_${app}: .asciz \"${app}\"\n"
            "data_${app}: .incbin \"$<TARGET_FILE:${target}>\"\nend_${app}:\n")
        string(APPEND table ".quad name_${app}, data_${app}, end_${app} - data_${app}\n")
    endforeach()

    # An updated ELF must reassemble the directory even if its filename is unchanged.
    file(GENERATE OUTPUT "${dir}/images.in" CONTENT "${images}${table}.quad 0, 0, 0\n")
    add_custom_command(OUTPUT "${dir}/images.S"
        COMMAND ${CMAKE_COMMAND} -E copy "${dir}/images.in" "${dir}/images.S"
        DEPENDS "${dir}/images.in" ${programs} VERBATIM)
    add_executable(${kernel} ${PORTABLE_SOURCES} "${dir}/images.S"
        boot/boot.S boot/kernel.cpp kernel/device/rv64/trap.S kernel/device/rv64/cpu.S
        base/bytes.cpp kernel/core/dispatch.cpp
        kernel/drivers/console.cpp kernel/drivers/output.cpp kernel/drivers/timer.cpp
        kernel/fs/files.cpp kernel/memory/page_access.cpp)
    target_link_libraries(${kernel} PRIVATE rv64)
    target_compile_options(${kernel} PRIVATE "$<$<COMPILE_LANGUAGE:CXX>:${ARGN}>")
    cppos_link_script(${kernel} kernel.ld)
    set_target_properties(${kernel} PROPERTIES SUFFIX .elf)
endfunction()
