add_library(torq_drivers STATIC
    src/uart.cpp
)

target_include_directories(torq_drivers PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/include
)

target_link_libraries(torq_drivers PUBLIC
    zephyr_interface
)