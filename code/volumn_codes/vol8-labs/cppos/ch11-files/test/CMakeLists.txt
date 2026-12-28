if(NOT CMAKE_CROSSCOMPILING AND CMAKE_SYSTEM_NAME STREQUAL "Linux")
    list(TRANSFORM PORTABLE_SOURCES PREPEND "${PROJECT_SOURCE_DIR}/")
    add_library(host_core STATIC ${PORTABLE_SOURCES} poison.cpp)
    target_link_libraries(host_core PUBLIC common)
    target_compile_options(host_core PUBLIC -O1 -UNDEBUG -fno-omit-frame-pointer
        -fsanitize=address,undefined -fno-sanitize-recover=all)
    target_link_options(host_core PUBLIC -fsanitize=address,undefined)

    foreach(suite IN ITEMS pages space elf process ramfs line)
        add_executable(host_${suite} ${suite}.cpp)
        target_link_libraries(host_${suite} PRIVATE host_core)
        if(suite STREQUAL "process")
            add_dependencies(host_process kernel_app_hello)
            add_test(NAME host.process COMMAND host_process $<TARGET_FILE:kernel_app_hello>)
        else()
            add_test(NAME host.${suite} COMMAND host_${suite})
        endif()
        set_tests_properties(host.${suite} PROPERTIES
            ENVIRONMENT "ASAN_OPTIONS=detect_leaks=1:detect_stack_use_after_return=1")
        list(APPEND host_tests host_${suite})
    endforeach()
else()
    message(STATUS "Running both RV64 QEMU tests. Native ASan/UBSan tests require Linux.")
endif()

cppos_add_boot_test(kernel)
cppos_add_boot_test(kernel_ubsan)

add_custom_target(check COMMAND ${CMAKE_CTEST_COMMAND} --output-on-failure
    WORKING_DIRECTORY "${PROJECT_BINARY_DIR}"
    DEPENDS ${host_tests} kernel kernel_ubsan USES_TERMINAL VERBATIM)
