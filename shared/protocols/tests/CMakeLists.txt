cmake_minimum_required(VERSION 3.20)

project(torq_protocol_tests LANGUAGES C CXX)

set(CMAKE_C_STANDARD 99)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

enable_testing()

add_subdirectory(
    ..
    ${CMAKE_CURRENT_BINARY_DIR}/protocols
)

add_executable(cobs_test
    cobs_test.cpp
)

target_link_libraries(cobs_test PRIVATE torq_protocols nanocobs)

add_test(
    NAME cobs_test
    COMMAND cobs_test
)
