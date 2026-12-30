# 对照实验只编译一次上层代码，各入口分别选择实现。
add_library(storage_client OBJECT client.cpp)
add_executable(test_service test_service.cpp)
add_executable(test_client test_client.cpp $<TARGET_OBJECTS:storage_client>)
add_executable(client_map map_main.cpp ../layered/disk_storage.cpp $<TARGET_OBJECTS:storage_client>)
if(UNIX)
    add_executable(client_env env_main.cpp $<TARGET_OBJECTS:storage_client>)
endif()
