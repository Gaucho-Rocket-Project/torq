#pragma once

#include <cstddef>
#include <cstdint>

struct gpio_dt_spec;
struct spi_config;

struct LoadCellConfig {
    bool enabled = false;
    uint8_t positive_input = 2;
    uint8_t negative_input = 3; // 0..7 = AINn, 8 = AINCOM
    uint8_t gain = 1;
    bool buffer_enabled = false;
    uint32_t reference_uv = 2500000;
    int32_t zero_raw = 0;
    int32_t calibration_counts = 0; // signed raw change under known positive force
    int32_t calibration_force_mn = 0; // both zero = uncalibrated
};

namespace load_cell {
bool valid_config(const LoadCellConfig& config);
int32_t signed24(const uint8_t bytes[3]);
int32_t input_uv(int32_t raw, const LoadCellConfig& config);
bool force_mn(int32_t raw, const LoadCellConfig& config, int32_t& output);
}

// Single input pair, 100 SPS with the module's 7.68 MHz oscillator.
// Caller serializes init/read. SPI transfers use the shared bus owner.
class ADS1256 {
public:
    static constexpr unsigned RATE_HZ = 100;
    struct Reading {
        int32_t raw = 0;
        int32_t input_uv = 0;
        int32_t force_mn = 0;
        bool valid = false;
        bool force_valid = false;
        bool saturated = false;
    };
    int init(const LoadCellConfig& config, const gpio_dt_spec& cs,
             const spi_config& spi);
    int read(Reading& output); // -EAGAIN if no fresh conversion; polls STATUS over SPI without waiting
    bool ready() const { return ready_; }
    const char* failure_stage() const { return failure_stage_; }

private:
    int transfer(uint8_t* tx, uint8_t* rx, size_t size, size_t command_bytes = 0);
    int command(uint8_t byte);
    int conversion_ready(); // 1 ready, 0 busy, negative errno
    int wait_ready();
    LoadCellConfig config_{};
    const gpio_dt_spec* cs_ = nullptr;
    const spi_config* spi_ = nullptr;
    bool ready_ = false;
    const char* failure_stage_ = "not initialized";
};
