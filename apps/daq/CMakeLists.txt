cmake_minimum_required(VERSION 3.20.0)
find_package(Zephyr REQUIRED HINTS $ENV{ZEPHYR_BASE})
project(torq_daq)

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

target_sources(app PRIVATE
    src/main.cpp
    src/bsp.cpp

    # Application
    src/app/fsm.cpp
    src/app/config.cpp
    src/app/loadcell_config.cpp
    src/app/status_indicator.cpp
    src/app/system_log.cpp

    # Drivers
    src/drivers/led.cpp
    src/drivers/sd.cpp
    src/drivers/rtc.cpp
    src/drivers/spi_decoder.cpp
    src/drivers/adxl345.cpp
    src/drivers/thermocouples.cpp
    src/drivers/pressure.cpp
    src/drivers/ads1256.cpp
    src/drivers/load_cell_conversion.cpp

    # States
    src/app/state/idle.cpp
    src/app/state/logging.cpp
    src/app/state/stopping.cpp
    src/app/state/error.cpp

    # Tasks
    src/app/telemetry.cpp
    src/app/fsm_uart.cpp
    src/app/sensor_logging.cpp
)

target_include_directories(app PRIVATE
    include
)
