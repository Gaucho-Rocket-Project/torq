#include "drivers/ads1256.hpp"
#include "drivers/spi_decoder.hpp"
#include <zephyr/drivers/gpio.h>
#include <zephyr/drivers/spi.h>
#include <zephyr/kernel.h>
#include <errno.h>

int ADS1256::transfer(uint8_t* tx, uint8_t* rx, size_t size, size_t command_bytes) {
    // t6 >= 50 CLKIN cycles (~6.51 us). Mode 1, 500 kHz, 7.68 MHz CLKIN.
    return spi_decoder::transfer_external(*cs_, *spi_, tx, rx, size, command_bytes, 10);
}
int ADS1256::command(uint8_t byte) {
    uint8_t tx[] = {byte}, rx[1]{};
    return transfer(tx, rx, sizeof(tx));
}
int ADS1256::conversion_ready() {
    // STATUS bit 0 mirrors DRDY: no separate GPIO connection is needed.
    uint8_t tx[] = {0x10, 0x00, 0xff}, rx[sizeof(tx)]{};
    const int ret = transfer(tx, rx, sizeof(tx), 2);
    if (ret < 0) { return ret; }
    // Reject a disconnected/floating bus rather than accepting zero as ready.
    if ((rx[2] >> 4) != 3) { return -EIO; }
    return (rx[2] & 1) ? 0 : 1;
}
int ADS1256::wait_ready() {
    const int64_t deadline = k_uptime_get() + 1000;
    do {
        const int value = conversion_ready();
        if (value < 0) { return value; }
        if (value) { return 0; }
        k_sleep(K_MSEC(1));
    } while (k_uptime_get() < deadline);
    return -ETIMEDOUT;
}

int ADS1256::init(const LoadCellConfig& config, const gpio_dt_spec& cs,
                  const spi_config& spi) {
    ready_ = false;
    failure_stage_ = "configuration";
    if (!load_cell::valid_config(config)) { return -EINVAL; }
    if (!config.enabled) { failure_stage_ = "disabled"; return 0; }
    config_ = config; cs_ = &cs; spi_ = &spi;
    failure_stage_ = "SPI/GPIO readiness";
    if (!gpio_is_ready_dt(cs_)) { return -ENODEV; }
    // Active-low external CS; no automatic SPI CS.
    if (!(cs.dt_flags & GPIO_ACTIVE_LOW) ||
        (spi.operation & (SPI_MODE_CPOL | SPI_MODE_CPHA)) != SPI_MODE_CPHA ||
        spi.frequency > 1000000) { return -EINVAL; }
    int ret = gpio_pin_configure_dt(cs_, GPIO_OUTPUT_INACTIVE);
    if (ret < 0) { return ret; }
    ret = spi_decoder::initialize();
    if (ret < 0) { return ret; }
    failure_stage_ = "power-up STATUS (check supply, PDWN and SPI wiring)";
    // Let power-on self-calibration finish before issuing SPI commands.
    k_sleep(K_MSEC(100));
    if ((ret = wait_ready()) < 0) { return ret; }
    failure_stage_ = "RESET";
    if ((ret = command(0xfe)) < 0) { return ret; }
    k_sleep(K_MSEC(10)); // reset recovery before any further SCLK
    if ((ret = wait_ready()) < 0) { return ret; }
    failure_stage_ = "SDATAC";
    if ((ret = command(0x0f)) < 0) { return ret; }
    failure_stage_ = "register configuration";
    uint8_t gain_code = 0;
    for (unsigned gain = config.gain; gain > 1; gain >>= 1) { ++gain_code; }
    uint8_t tx[] = {0x50, 0x03, static_cast<uint8_t>(config.buffer_enabled ? 2 : 0),
        static_cast<uint8_t>((config.positive_input << 4) | config.negative_input), gain_code, 0x82};
    uint8_t rx[sizeof(tx)]{};
    if ((ret = transfer(tx, rx, sizeof(tx))) < 0) { return ret; }
    failure_stage_ = "STATUS/MUX/ADCON/DRATE readback";
    uint8_t check_tx[] = {0x10, 0x03, 0xff, 0xff, 0xff, 0xff};
    uint8_t check_rx[sizeof(check_tx)]{};
    if ((ret = transfer(check_tx, check_rx, sizeof(check_tx), 2)) < 0) { return ret; }
    if ((check_rx[2] >> 4) != 3 || (check_rx[2] & 0x0e) != tx[2] ||
        check_rx[3] != tx[3] || check_rx[4] != tx[4] || check_rx[5] != tx[5]) { return -EIO; }
    failure_stage_ = "self-calibration";
    if ((ret = command(0xf0)) < 0) { return ret; }
    // No SPI commands are permitted during SELFCAL. At our fixed 100 SPS /
    // 7.68 MHz clock, Table 21 gives 31.2 ms; allow 100 ms before STATUS reads.
    k_sleep(K_MSEC(100));
    if ((ret = wait_ready()) < 0) { return ret; }
    ready_ = true;
    failure_stage_ = nullptr;
    return 0;
}

int ADS1256::read(Reading& output) {
    output = {};
    if (!ready_) { return -ENODEV; }
    const int ready = conversion_ready();
    if (ready < 0) { return ready; }
    if (!ready) { return -EAGAIN; }
    uint8_t tx[] = {0x01, 0xff, 0xff, 0xff};
    uint8_t rx[sizeof(tx)]{};
    const int ret = transfer(tx, rx, sizeof(tx), 1);
    if (ret < 0) { return ret; }
    output.raw = load_cell::signed24(rx + 1);
    output.input_uv = load_cell::input_uv(output.raw, config_);
    output.saturated = output.raw == -8388608 || output.raw == 8388607;
    output.valid = true; // valid transport/raw sample, separate saturation flag
    output.force_valid = load_cell::force_mn(output.raw, config_, output.force_mn);
    return 0;
}
