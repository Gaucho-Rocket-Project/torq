set(NANOCOBS_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../../external/nanocobs")

add_library(nanocobs STATIC
    ${NANOCOBS_DIR}/cobs.c
)

target_include_directories(nanocobs PUBLIC
    ${NANOCOBS_DIR}
)

target_compile_features(nanocobs PRIVATE c_std_99)

# Generic protocol library.
add_library(torq_protocols STATIC
    src/cobs.cpp
    src/crc.cpp
    src/packet.cpp
    src/parser.cpp
    src/frame.cpp
)

target_include_directories(torq_protocols PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/include
)

target_compile_features(torq_protocols PUBLIC cxx_std_20)

target_link_libraries(torq_protocols PRIVATE
    nanocobs
)

# Inherit Zephyr CPU, instruction set, and ABI flags
# when building for embedded firmware.
if(TARGET zephyr_interface)
    target_link_libraries(nanocobs PRIVATE zephyr_interface)
    target_link_libraries(torq_protocols PRIVATE zephyr_interface)
endif()
