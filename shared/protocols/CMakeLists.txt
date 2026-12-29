add_library(torq_protocols STATIC
    src/demo_protocol.cpp
    src/sensor_protocol.cpp
    src/cobs.cpp
)

target_include_directories(torq_protocols PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/include
)

target_compile_features(torq_protocols PUBLIC
    cxx_std_17
)

# Firmware libraries must inherit Zephyr's CPU, instruction set, and ABI flags.
# Keep this library usable by standalone host applications as well.
if(TARGET zephyr_interface)
    target_link_libraries(torq_protocols PRIVATE zephyr_interface)
endif()
