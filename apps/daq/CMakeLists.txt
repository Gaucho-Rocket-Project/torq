cmake_minimum_required(VERSION 3.20.0)
find_package(Zephyr REQUIRED HINTS $ENV{ZEPHYR_BASE})
project(torq_daq)

target_sources(app PRIVATE
    src/main.cpp
    src/bsp.cpp

    # Application
    src/app/fsm.cpp
    src/app/config.cpp
    src/app/status_indicator.cpp
    src/app/system_log.cpp

    # Drivers
    src/drivers/led.cpp
    src/drivers/uart.cpp
    src/drivers/sd.cpp
    src/drivers/rtc.cpp
    src/drivers/spi_decoder.cpp
    src/drivers/adxl345.cpp
    src/drivers/thermocouples.cpp
    src/drivers/pressure.cpp

    # States
    src/app/state/idle.cpp
    src/app/state/logging.cpp
    src/app/state/stopping.cpp
    src/app/state/error.cpp

    # Tasks
    src/app/telemetry.cpp
    src/app/rtc_uart.cpp
    src/app/sensor_logging.cpp
)

target_include_directories(app PRIVATE
    include
)
