find_program(CPPOS_LLD ld.lld REQUIRED)
add_library(rv64 INTERFACE)
target_link_libraries(rv64 INTERFACE common)

# 只把裸机头文件加到 RV64 的 C++ 目标，Linux 测试仍用本机的标准库。
# Clang 不带目标的 C++ 标准库，裸机版 libstdc++ 跟着 GCC 走，咱们让 GCC 自己报头文件在哪儿。
find_program(CPPOS_RV64_GXX NAMES riscv64-elf-g++ riscv64-unknown-elf-g++ riscv-none-elf-g++)
if(NOT CPPOS_RV64_GXX)
    message(FATAL_ERROR "No bare-metal RV64 g++ on PATH (tried riscv64-elf-g++, "
        "riscv64-unknown-elf-g++, riscv-none-elf-g++). The cppos tutorial index lists the required tools.")
endif()
# -Wp,-v 只让预处理器打印搜索路径。march/mabi 要和下面 ISA 里的一致，GCC 按它挑 multilib。
execute_process(COMMAND "${CPPOS_RV64_GXX}" -march=rv64imac -mabi=lp64 -Wp,-v -E -x c++ /dev/null
    OUTPUT_QUIET ERROR_VARIABLE gxx_search RESULT_VARIABLE gxx_result)
set(marker "#include <...> search starts here:")
string(FIND "${gxx_search}" "${marker}" from)
string(FIND "${gxx_search}" "End of search list." to)
if(NOT gxx_result EQUAL 0 OR from LESS 0 OR to LESS 0)
    message(FATAL_ERROR "Cannot read the header search path from ${CPPOS_RV64_GXX}:\n${gxx_search}")
endif()
string(LENGTH "${marker}" marker_len)
math(EXPR from "${from} + ${marker_len}")
math(EXPR len "${to} - ${from}")
string(SUBSTRING "${gxx_search}" ${from} ${len} search_list)
string(REPLACE "\n" ";" dirs "${search_list}")
set(headers "")
set(config "")
foreach(dir IN LISTS dirs)
    string(STRIP "${dir}" dir)
    if(NOT headers AND dir MATCHES "/include/c\\+\\+/[^/]+$" AND NOT dir MATCHES "/backward$")
        set(headers "${dir}")
    elseif(NOT config AND dir MATCHES "/rv64imac/lp64$")
        set(config "${dir}")
    endif()
endforeach()
# GCC 常把路径报成 /usr/lib/gcc/.../../../../../<prefix>/include/c++/<版本>，先收成绝对路径。
get_filename_component(headers "${headers}" REALPATH)
get_filename_component(config "${config}" REALPATH)
if(NOT headers OR NOT config OR NOT EXISTS "${headers}/memory" OR NOT EXISTS "${config}/bits/c++config.h")
    message(FATAL_ERROR "${CPPOS_RV64_GXX} reports no libstdc++ headers with an rv64imac/lp64 multilib:\n${gxx_search}")
endif()
target_include_directories(rv64 SYSTEM INTERFACE
    "$<$<COMPILE_LANGUAGE:CXX>:${headers};${config}>")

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
