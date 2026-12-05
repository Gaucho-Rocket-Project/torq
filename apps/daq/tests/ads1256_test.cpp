#ifdef NDEBUG
#undef NDEBUG
#endif
#include "adc_platform.hpp"
#include "drivers/ads1256.hpp"
#include "drivers/spi_decoder.hpp"
#include "bsp.hpp"
#include <cassert>
#include <cstring>
#include <cerrno>
#include <cstdio>
namespace bsp {
const device* const sensor_spi = &spi_device;
const uint8_t accelerometer_decoder_address = 13;
const uint8_t thermocouple_decoder_addresses[4] = {0,1,2,3};
const DecoderAddressPort spi_decoder_low = {&port_a, 5, 3, 7U << 5};
const gpio_dt_spec spi_decoder_a3 = {&port_c, 4, 0};
}
namespace {
unsigned decoder = 15, releases = 0;
bool selected = false, corrupt = false, fail_transfer = false, stuck = false, bad_id = false;
unsigned status_reads = 0;
int64_t ready_at = 0, command_at = 0, quiet_until = 0;
uint8_t registers[4]{0x30,0x01,0x20,0xf0}, pending = 0;
int32_t sample = -123456;
const gpio_dt_spec cs{&port_c,5,GPIO_ACTIVE_LOW};
const spi_config mode1{500000,SPI_MODE_CPHA | SPI_HOLD_ON_CS | SPI_LOCK_ON,0};
const spi_config mode3{1000000,SPI_MODE_CPOL | SPI_MODE_CPHA | SPI_HOLD_ON_CS | SPI_LOCK_ON,0};
}
int gpio_pin_set(const device* port, uint8_t pin, int value) {
    if (port == &port_c && pin == 5) {
        selected = !value;
        if (selected) { assert(decoder == 15); }
        else { pending = 0; }
    } else {
        const unsigned bit = port == &port_c ? 3 : pin - 5;
        decoder = (decoder & ~(1U << bit)) | (unsigned(value) << bit);
    }
    return 0;
}
int spi_release(const device*, const spi_config*) { assert(!selected && decoder == 15); ++releases; return 0; }
int spi_transceive(const device*, const spi_config* config, const spi_buf_set* txs, const spi_buf_set* rxs) {
    auto* tx = static_cast<uint8_t*>(txs->buffers[0].buf);
    auto* rx = static_cast<uint8_t*>(rxs->buffers[0].buf);
    const auto n = txs->buffers[0].len;
    std::memset(rx, 0, n);
    if (!selected) { // mode establishment or another sensor's transaction
        if (decoder != 15) { assert(config == &mode3); }
        return 0;
    }
    assert(decoder == 15 && config == &mode1);
    assert(simulated_us >= quiet_until); // never poll while calibration is active
    if (fail_transfer) { return -EIO; }
    if (pending) {
        assert(simulated_us - command_at >= 10); // command/read delay with CS held
        if (pending == 0x10) {
            assert(n == 1 || n == 4);
            std::memcpy(rx, registers, n);
            rx[0] = (rx[0] & ~1) | (stuck || simulated_us < ready_at ? 1 : 0);
            if (bad_id) rx[0] = 0;
            if (n == 1) ++status_reads;
            if (corrupt && n == 4) rx[3] ^= 1;
        } else {
            assert(pending == 1 && n == 3);
            rx[0] = (uint32_t(sample) >> 16) & 0xff; rx[1] = (uint32_t(sample) >> 8) & 0xff; rx[2] = sample & 0xff;
            ready_at = simulated_us + 10000;
        }
        pending = 0;
    } else if (tx[0] == 0x50) {
        assert(n == 6 && tx[1] == 3);
        std::memcpy(registers, tx + 2, 4); registers[0] |= 0x30;
    } else if (tx[0] == 0x10 || tx[0] == 1) {
        assert(n == (tx[0] == 0x10 ? 2U : 1U));
        pending = tx[0]; command_at = simulated_us;
    } else {
        assert(n == 1 && (tx[0] == 0xfe || tx[0] == 0x0f || tx[0] == 0xf0));
        if (tx[0] != 0x0f) {
            quiet_until = simulated_us + (tx[0] == 0xf0 ? 31200 : 1000);
            ready_at = quiet_until;
        }
    }
    return 0;
}
int main() {
    ADS1256 adc;
    LoadCellConfig config; config.enabled = true;
    assert(adc.init(config, cs, mode1) == 0 && adc.ready());
    assert(registers[1] == 0x23 && registers[2] == 0 && registers[3] == 0x82);
    assert(!selected && decoder == 15 && releases >= 5);
    ADS1256::Reading reading;
    assert(adc.read(reading) == 0 && reading.raw == sample && reading.valid && !reading.force_valid);
    assert(adc.read(reading) == -EAGAIN && !reading.valid);
    uint8_t tx[2]{}, rx[2]{};
    assert(spi_decoder::transfer(13, mode3, tx, rx, 2) == 0);
    simulated_us += 10000;
    assert(adc.read(reading) == 0); // mode 3 -> mode 1, CS never overlaps
    simulated_us += 10000; sample = 8388607;
    assert(adc.read(reading) == 0 && reading.saturated && !reading.force_valid);
    simulated_us += 10000; fail_transfer = true;
    assert(adc.read(reading) == -EIO && !reading.valid && !selected && decoder == 15);
    fail_transfer = false; corrupt = true;
    assert(adc.init(config, cs, mode1) == -EIO && !adc.ready());
    corrupt = false; stuck = true;
    const auto start = simulated_us;
    assert(adc.init(config, cs, mode1) == -ETIMEDOUT);
    assert(simulated_us - start >= 1099000 && simulated_us - start < 1110000 && !selected);
    assert(status_reads > 2);
    stuck = false; bad_id = true;
    assert(adc.init(config, cs, mode1) == -EIO && !adc.ready());
    bad_id = false; config.enabled = false;
    assert(adc.init(config, cs, mode1) == 0 && !adc.ready());
    std::puts("ADS1256 startup, timing, readback, shared SPI modes, signed samples and failure cleanup passed");
}
