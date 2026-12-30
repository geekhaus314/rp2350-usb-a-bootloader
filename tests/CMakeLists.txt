cmake_minimum_required(VERSION 3.13)
project(gridos_host_tests C CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

add_executable(test_sched
    test_sched.cpp
    ../gridos/src/sched_policy.cpp
)
target_include_directories(test_sched PRIVATE ../gridos/include)

add_executable(test_cli
    test_cli.cpp
    ../gridos/src/cli_parse.cpp
)
target_include_directories(test_cli PRIVATE ../gridos/include)

add_executable(test_fan
    test_fan.cpp
    ../gridos/src/fan_policy.cpp
)
target_include_directories(test_fan PRIVATE ../gridos/include)

enable_testing()
add_test(NAME sched COMMAND test_sched)
add_test(NAME cli COMMAND test_cli)
add_test(NAME fan COMMAND test_fan)
