add_library(torq_protocols STATIC
    src/demo_protocol.cpp
)

target_include_directories(torq_protocols PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/include
)

target_compile_features(torq_protocols PUBLIC
    cxx_std_17
)