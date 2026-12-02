cmake_minimum_required(VERSION 3.20.0)

find_package(Zephyr REQUIRED HINTS $ENV{ZEPHYR_BASE})

project(gse_firmware LANGUAGES C CXX)

target_include_directories(app PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/include
    ${CMAKE_CURRENT_SOURCE_DIR}/generated/mavlink
)

target_sources(app PRIVATE
    src/main.cpp
    src/bsp.cpp
    src/control/servo.cpp
    src/control/igniter.cpp
    src/control/gse_controller.cpp
    # Shell
    src/shell/servo_shell.cpp
    # Network
    src/network/ethernet_transport.cpp
    src/network/lora_transport.cpp
    src/network/transport_manager.cpp
    src/network/mavlink_service.cpp
)