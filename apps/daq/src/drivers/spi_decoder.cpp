#include "drivers/spi_decoder.hpp"
#include "bsp.hpp"

#include <zephyr/device.h>
#include <zephyr/drivers/gpio.h>
#include <zephyr/drivers/spi.h>
#include <zephyr/kernel.h>
#include <errno.h>

namespace {
K_MUTEX_DEFINE(bus_mutex);
bool initialized = false;

int deselect()
{
    // Board population: Y0-Y3 and Y13. Park through unused outputs, changing
    // only one address bit at a time: A2, A1, A0, then A3 high. This avoids
    // selecting another device while moving between the two address banks.
    const auto& low = bsp::spi_decoder_low;
    for (int bit = 2; bit >= 0; --bit) {
        const int ret = gpio_pin_set(low.port, low.first_pin + bit, 1);
        if (ret < 0) {
            return ret;
        }
    }
    return gpio_pin_set_dt(&bsp::spi_decoder_a3, 1);
}

int select(uint8_t address)
{
    // Reverse the parking path from Y15: A3, A0, A1, then A2.
    // TC selection happens on the final A2 edge; Y13 uses A3=1, A2:A0=101.
    int ret = gpio_pin_set_dt(&bsp::spi_decoder_a3, (address >> 3) & 1U);
    const auto& low = bsp::spi_decoder_low;
    for (uint8_t bit = 0; ret == 0 && bit < 3; ++bit) {
        ret = gpio_pin_set(low.port, low.first_pin + bit, (address >> bit) & 1U);
    }
    return ret;
}


bool supported_address(uint8_t address)
{
    // The parking paths are designed for the five populated board outputs.
    // Do not permit arbitrary decoder addresses to pass through a live CS.
    if (address == bsp::accelerometer_decoder_address) {
        return address == 13;
    }
    for (const auto tc_address : bsp::thermocouple_decoder_addresses) {
        if (address == tc_address) {
            return address < 4;
        }
    }
    return false;
}

int exchange(const spi_config& config, uint8_t* tx, uint8_t* rx, size_t length)
{
    spi_buf tx_buffer{tx, length};
    spi_buf rx_buffer{rx, length};
    const spi_buf_set tx_set{&tx_buffer, 1};
    const spi_buf_set rx_set{&rx_buffer, 1};
    return spi_transceive(bsp::sensor_spi, &config, &tx_set, &rx_set);
}
}

int spi_decoder::initialize(const char** failure_stage)
{
    k_mutex_lock(&bus_mutex, K_FOREVER);
    const char* stage = "SPI/GPIO device readiness";
    const int ret = [&]() -> int {
        if (initialized) {
            return 0;
        }
        const auto& low = bsp::spi_decoder_low;
        if (!device_is_ready(bsp::sensor_spi) || !device_is_ready(low.port) ||
            !gpio_is_ready_dt(&bsp::spi_decoder_a3)) {
            return -ENODEV;
        }
        stage = "configure decoder A3";
        int result = gpio_pin_configure_dt(&bsp::spi_decoder_a3, GPIO_OUTPUT_ACTIVE);
        for (uint8_t i = 0; result == 0 && i < low.pin_count; ++i) {
            stage = "configure decoder A0-A2";
            result = gpio_pin_configure(low.port, low.first_pin + i, GPIO_OUTPUT_HIGH);
        }
        if (result == 0) {
            stage = "park decoder at Y15";
            result = deselect();
        }
        initialized = result == 0;
        return result;
    }();
    if (failure_stage) { *failure_stage = ret < 0 ? stage : nullptr; }
    k_mutex_unlock(&bus_mutex);
    return ret;
}

int spi_decoder::transfer(
    uint8_t address, 
    const spi_config& config,
    uint8_t* tx, 
    uint8_t* rx, 
    size_t length,
    const char** failure_stage
)
{
    if (failure_stage) {
        *failure_stage = "validate SPI transfer";
    }

    constexpr uint32_t required_flags = SPI_HOLD_ON_CS | SPI_LOCK_ON;
    if (!supported_address(address) ||
        tx == nullptr || rx == nullptr || length == 0 ||
        (config.operation & required_flags) != required_flags) {
        return -EINVAL;
    }

    k_mutex_lock(&bus_mutex, K_FOREVER);

    const char* stage = initialized
        ? "park decoder before transfer"
        : "SPI decoder not initialized";
    int ret = initialized ? deselect() : -ENODEV;
    bool spi_attempted = false;

    if (ret == 0) {
        // Establish the target mode with every sensor deselected.
        // HOLD_ON_CS keeps SPI enabled after this transfer.
        uint8_t dummy_tx = 0;
        uint8_t dummy_rx = 0;

        stage = "SPI mode setup at idle Y15";
        spi_attempted = true;
        ret = exchange(config, &dummy_tx, &dummy_rx, 1);
    }

    if (ret == 0) {
        stage = "select decoder output";
        ret = select(address);
    }

    if (ret == 0) {
        // Explicit margin for decoder propagation and CS setup.
        k_busy_wait(1);

        stage = "SPI data transfer";
        ret = exchange(config, tx, rx, length);
    }

    // Attempt deselection even after a selection or transfer failure.
    // Preserve the original error if cleanup also fails.
    if (initialized) {
        const int idle_ret = deselect();
        if (ret == 0 && idle_ret < 0) {
            stage = "deselect decoder output";
            ret = idle_ret;
        }
    }

    // Release only after attempting to deselect the sensor.
    // Also clean up when the priming transfer itself failed.
    if (spi_attempted) {
        const int release_ret = spi_release(bsp::sensor_spi, &config);
        if (ret == 0 && release_ret < 0) {
            stage = "release SPI controller";
            ret = release_ret;
        }
    }

    if (failure_stage) {
        *failure_stage = ret < 0 ? stage : nullptr;
    }

    k_mutex_unlock(&bus_mutex);
    return ret;
}

int spi_decoder::transfer_external(const gpio_dt_spec& cs, const spi_config& config,
                                  uint8_t* tx, uint8_t* rx, size_t length,
                                  size_t command_bytes, uint32_t delay_us)
{
    constexpr uint32_t required = SPI_HOLD_ON_CS | SPI_LOCK_ON;
    if (!tx || !rx || !length || command_bytes >= length || delay_us > 100 ||
        (config.operation & required) != required) {
        return -EINVAL;
    }
    k_mutex_lock(&bus_mutex, K_FOREVER);
    int ret = initialized ? deselect() : -ENODEV;
    bool attempted = false;
    if (ret == 0) { ret = gpio_pin_set_dt(&cs, 0); }
    if (ret == 0) {
        uint8_t tx_idle = 0, rx_idle = 0;
        attempted = true;
        ret = exchange(config, &tx_idle, &rx_idle, 1);
    }
    if (ret == 0) { ret = gpio_pin_set_dt(&cs, 1); }
    if (ret == 0) {
        k_busy_wait(1);
        if (command_bytes) {
            ret = exchange(config, tx, rx, command_bytes);
            if (ret == 0) {
                k_busy_wait(delay_us);
                ret = exchange(config, tx + command_bytes, rx + command_bytes, length - command_bytes);
            }
        } else {
            ret = exchange(config, tx, rx, length);
        }
    }
    // t10/t11 margin at 7.68 MHz, including command-only transfers.
    k_busy_wait(2);
    const int off_ret = gpio_pin_set_dt(&cs, 0);
    if (ret == 0) { ret = off_ret; }
    if (attempted) {
        const int release_ret = spi_release(bsp::sensor_spi, &config);
        if (ret == 0) { ret = release_ret; }
    }
    k_mutex_unlock(&bus_mutex);
    return ret;
}
