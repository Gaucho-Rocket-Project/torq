# Application-specific messaging library.
add_library(torq_messaging STATIC
    src/messages.cpp
    src/interface.cpp
    src/payload.cpp
)

target_include_directories(torq_messaging PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/include
)

target_compile_features(torq_messaging PUBLIC cxx_std_20)

# Require the generic protocol library.
if(NOT TARGET torq_protocols)
    message(FATAL_ERROR
        "torq_messaging requires the torq_protocols target"
    )
endif()

target_link_libraries(torq_messaging PUBLIC
    torq_protocols
)

# Inherit Zephyr CPU, instruction set, and ABI flags
# when building for embedded firmware.
if(TARGET zephyr_interface)
    target_link_libraries(torq_messaging PRIVATE zephyr_interface)
endif()