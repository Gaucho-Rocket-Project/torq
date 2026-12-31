cmake_minimum_required(VERSION 3.20)

project(torq_protocol_tests LANGUAGES C CXX)

set(CMAKE_C_STANDARD 99)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

enable_testing()

add_subdirectory(
    ..
    ${CMAKE_CURRENT_BINARY_DIR}/protocols
)

# Register a native protocol unit test.
function(add_protocol_test name)
    add_executable(${name}
        ${name}.cpp
    )

    target_link_libraries(${name} PRIVATE
        torq_protocols
    )

    add_test(
        NAME ${name}
        COMMAND ${name}
    )
endfunction()

# Protocol unit tests.
add_protocol_test(cobs_test)
add_protocol_test(crc_test)
add_protocol_test(serialization_test)
add_protocol_test(packet_test)
add_protocol_test(interface_test)
add_protocol_test(messages_test)
add_protocol_test(parser_test)
add_protocol_test(record_test)