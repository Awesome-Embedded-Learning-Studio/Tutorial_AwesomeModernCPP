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
foreach(script IN ITEMS kernel.ld)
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
    add_executable(${kernel} ${PORTABLE_SOURCES}
        boot/boot.S
        boot/kernel.cpp
        kernel/device/rv64/trap.S
        kernel/device/rv64/cpu.S
        kernel/device/rv64/probe.S
        base/bytes.cpp
        kernel/drivers/console.cpp
        kernel/memory/page_access.cpp)
    target_link_libraries(${kernel} PRIVATE rv64)
    target_compile_options(${kernel} PRIVATE "$<$<COMPILE_LANGUAGE:CXX>:${ARGN}>")
    cppos_link_script(${kernel} kernel.ld)
    set_target_properties(${kernel} PROPERTIES SUFFIX .elf)
endfunction()
