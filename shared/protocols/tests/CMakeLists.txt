cmake_minimum_required(VERSION 3.20)

project(torq_protocol_tests LANGUAGES C CXX)

set(CMAKE_C_STANDARD 99)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

enable_testing()

set(NANOCOBS_DIR
    "${CMAKE_CURRENT_SOURCE_DIR}/../../../external/nanocobs"
)

add_library(nanocobs STATIC
    ${NANOCOBS_DIR}/cobs.c
)

target_include_directories(nanocobs PUBLIC
    ${NANOCOBS_DIR}
)

add_executable(cobs_test
    cobs_test.cpp
)

target_link_libraries(cobs_test PRIVATE nanocobs)

add_test(
    NAME cobs_test
    COMMAND cobs_test
)
