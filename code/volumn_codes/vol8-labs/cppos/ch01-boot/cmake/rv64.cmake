add_library(rv64 INTERFACE)
target_include_directories(rv64 INTERFACE "${PROJECT_SOURCE_DIR}")
set(isa -march=rv64imac_zicsr_zifencei -mabi=lp64 -mno-relax)
target_compile_options(rv64 INTERFACE ${isa} -mcmodel=medany -g -Wall -Wextra -Werror
    "$<$<COMPILE_LANGUAGE:CXX>:-O2;-ffreestanding;-fno-exceptions;-fno-rtti;-fno-stack-protector;-fno-threadsafe-statics;-msmall-data-limit=0;-ffunction-sections;-fdata-sections>")

find_program(CPPOS_LLD ld.lld REQUIRED)
target_link_options(rv64 INTERFACE ${isa} -nostdlib "-fuse-ld=${CPPOS_LLD}" -Wl,--gc-sections)

# 地址常量由 C++ 和链接脚本共用。修改头文件也要重新生成脚本并链接。
set(script "${PROJECT_BINARY_DIR}/kernel.ld")
add_custom_command(OUTPUT "${script}"
    COMMAND "${CMAKE_ASM_COMPILER}" -E -P -x assembler-with-cpp
        "-I${PROJECT_SOURCE_DIR}" "${PROJECT_SOURCE_DIR}/scripts/kernel.ld" -o "${script}"
    DEPENDS scripts/kernel.ld kernel/memory/page_config.h
    VERBATIM)
add_custom_target(linker_script DEPENDS "${script}")

function(cppos_image target)
    add_executable(${target}
        boot/boot.S
        boot/kernel.cpp
        kernel/device/rv64/cpu.S
        kernel/drivers/console.cpp)
    target_link_libraries(${target} PRIVATE rv64)
    target_compile_options(${target} PRIVATE "$<$<COMPILE_LANGUAGE:CXX>:${ARGN}>")
    add_dependencies(${target} linker_script)
    target_link_options(${target} PRIVATE "-Wl,-T,${script}")
    set_target_properties(${target} PROPERTIES LINK_DEPENDS "${script}" SUFFIX .elf)
endfunction()
