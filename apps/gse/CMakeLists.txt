cmake_minimum_required(VERSION 3.20.0)

find_package(Zephyr REQUIRED HINTS $ENV{ZEPHYR_BASE})

project(torq_gse LANGUAGES C CXX)

set(TORQ_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../..")

# Generic protocol library.
add_subdirectory(
    "${TORQ_ROOT}/shared/protocols"
    "${CMAKE_CURRENT_BINARY_DIR}/shared/protocols"
)

# Application messaging library.
add_subdirectory(
    "${TORQ_ROOT}/shared/messaging"
    "${CMAKE_CURRENT_BINARY_DIR}/shared/messaging"
)

target_link_libraries(app PRIVATE
    torq_messaging
)

add_subdirectory(
    "${TORQ_ROOT}/shared/drivers"
    "${CMAKE_CURRENT_BINARY_DIR}/shared/drivers"
)

target_link_libraries(app PRIVATE
    torq_drivers
)

target_include_directories(app PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/include
    ${TORQ_ROOT}/generated/mavlink
)

target_sources(app PRIVATE
    src/main.cpp
    src/bsp.cpp
    src/control/servo.cpp
    src/control/relay.cpp
    src/daq/client.cpp
    src/daq/control.cpp
    src/daq/link.cpp
    # Shell
    src/shell/servo_shell.cpp
    src/shell/daq_shell.cpp
    # Network
    src/network/ethernet_transport.cpp
    src/network/lora_transport.cpp
    src/network/transport_manager.cpp
    src/network/mavlink_service.cpp
)
