foreach(image IN ITEMS kernel kernel_ubsan)
    set(command ${machine} -icount shift=2,sleep=off -kernel "$<TARGET_FILE:${image}>")
    add_test(NAME rv64.${image} COMMAND "${CMAKE_COMMAND}"
        "-DMACHINE=${command}" "-DLOG=$<TARGET_FILE:${image}>.serial.log"
        -P "${CMAKE_CURRENT_SOURCE_DIR}/boot.cmake")
    set_tests_properties(rv64.${image} PROPERTIES TIMEOUT 30)
endforeach()

add_custom_target(check COMMAND "${CMAKE_CTEST_COMMAND}" --output-on-failure
    WORKING_DIRECTORY "${PROJECT_BINARY_DIR}"
    DEPENDS kernel kernel_ubsan USES_TERMINAL VERBATIM)
