cmake_minimum_required(VERSION 3.20)

project(protocol_demo LANGUAGES C CXX)

add_subdirectory(
    ../../shared/protocols
    ${CMAKE_CURRENT_BINARY_DIR}/protocols
)

add_executable(protocol_demo main.cpp)

target_link_libraries(protocol_demo PRIVATE
    torq_protocols
)
