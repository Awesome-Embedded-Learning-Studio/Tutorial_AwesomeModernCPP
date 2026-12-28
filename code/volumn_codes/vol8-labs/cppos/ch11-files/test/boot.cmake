cmake_minimum_required(VERSION 3.22)

set(expected
    "child: running"
    "child: resumed"
    "wait: status 37"
    "hello from user"
    "wait: reaped once"
    "busy: begin"
    "mark: running"
    "busy: end"
    "test: both children exited"
    "busy cat hello ls mark mem parent ps test worker write"
    "pid state name"
    "1 waiting parent"
    "running ps"
    "free pages:"
    "directory ok"
    "hello from RAM"
    "write: save failed"
    "hello from RAM"
    "file round-trip ok"
    "all processes reaped, free pages: 256")

math(EXPR limit "256 * 1024")
execute_process(COMMAND ${MACHINE} OUTPUT_FILE "${LOG}" RESULT_VARIABLE result TIMEOUT 20)

file(READ "${LOG}" output LIMIT ${limit})
string(REPLACE "\r" "" output "${output}")
file(SIZE "${LOG}" size)
if(NOT result STREQUAL "0" OR size GREATER_EQUAL limit OR output MATCHES "panic:")
    message(FATAL_ERROR "Boot failed (${result}, ${size} bytes):\n${output}")
endif()
foreach(event IN LISTS expected)
    string(FIND "${output}" "${event}" position)
    if(position EQUAL -1)
        message(FATAL_ERROR "Missing or out-of-order event '${event}' in ${LOG}:\n${output}")
    endif()
    string(LENGTH "${event}" length)
    math(EXPR next "${position} + ${length}")
    string(SUBSTRING "${output}" ${next} -1 output)
endforeach()
