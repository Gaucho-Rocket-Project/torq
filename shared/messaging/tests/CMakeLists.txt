cmake_minimum_required(VERSION 3.20)

project(torq_messaging_tests LANGUAGES C CXX)

set(CMAKE_C_STANDARD 99)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

enable_testing()

# Generic protocol dependency.
add_subdirectory(
    ../../protocols
    ${CMAKE_CURRENT_BINARY_DIR}/protocols
)

# Application messaging library.
add_subdirectory(
    ..
    ${CMAKE_CURRENT_BINARY_DIR}/messaging
)

# Register a native messaging unit test.
function(add_messaging_test name)
    add_executable(${name}
        ${name}.cpp
    )

    target_link_libraries(${name} PRIVATE
        torq_messaging
    )

    add_test(
        NAME ${name}
        COMMAND ${name}
    )
endfunction()

# Messaging unit tests.
add_messaging_test(messages_test)
add_messaging_test(interface_test)
add_messaging_test(payload_test)
add_messaging_test(typed_packet_test)
add_messaging_test(integration_test)