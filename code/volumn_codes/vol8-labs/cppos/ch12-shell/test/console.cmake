cmake_minimum_required(VERSION 3.22)

# Only send a line when the guest asks for it. Sending the whole file at boot
# can overflow the emulated UART before the shell starts reading.
set(sent 0)
foreach(line IN LISTS COMMANDS)
    while(TRUE)
        # OpenSBI 1.3 的横幅可能带 NUL。保留换行，避免正则看不到后面的提示符。
        file(STRINGS "${LOG}" transcript LIMIT_INPUT ${LIMIT} NEWLINE_CONSUME NO_HEX_CONVERSION)
        file(SIZE "${LOG}" size)
        if(size GREATER_EQUAL LIMIT OR transcript MATCHES "panic:")
            message(FATAL_ERROR "Invalid serial output before '${line}'")
        endif()
        string(REGEX MATCHALL "cppos> " prompts "${transcript}")
        list(LENGTH prompts count)
        if(count GREATER sent)
            break()
        endif()
        execute_process(COMMAND "${CMAKE_COMMAND}" -E sleep 0.01)
    endwhile()
    execute_process(COMMAND "${CMAKE_COMMAND}" -E echo "${line}" COMMAND_ERROR_IS_FATAL ANY)
    math(EXPR sent "${sent} + 1")
endforeach()
