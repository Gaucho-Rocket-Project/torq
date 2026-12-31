#ifdef NDEBUG
#undef NDEBUG
#endif
#include "app/sensor_logging.hpp"
#include "worker_platform.hpp"
#include "drivers/ads1256.hpp"
#include <cassert>
#include <cstdio>
#include <cstdlib>
int main() {
    Thermocouples tc; PressureTransducers pressure; ADXL345 accel; ADS1256 adc;
    assert(sensor_logging::initialize(tc, pressure, accel, &adc) == 0);
    messaging::Sensors snapshot;
    messaging::LoadCell load;
    assert(sensor_logging::snapshot(snapshot, &load) == 0 && adc.calls == 1);
    assert(load.raw == 123 && load.flags == (messaging::LOAD_ENABLED | messaging::LOAD_RAW_VALID));
    auto& sd = storage::SDCard::instance();
    assert(sd.samples.empty()); // idle acquisition must not write SD
    assert(sensor_logging::start() == 0);
    k_sleep(K_MSEC(120));
    assert(sensor_logging::stop() == 0);
    size_t count = 0;
    {
        std::lock_guard lock(sd.mutex);
        for (auto& s : sd.samples) if (s.type == storage::SampleType::LoadCell) {
            ++count; assert(s.load_cell_raw == 123 && s.load_cell_flags == 1);
        }
    }
    assert(count >= 5 && count <= 15); // no duplicate stale ADC rows from 1 kHz polling
    size_t rows;
    { std::lock_guard lock(sd.mutex); rows = sd.samples.size(); }
    k_sleep(K_MSEC(20));
    assert(sensor_logging::snapshot(snapshot) == 0);
    { std::lock_guard lock(sd.mutex); assert(rows == sd.samples.size()); }
    adc.stalled = true;
    assert(sensor_logging::start() == 0);
    k_sleep(K_MSEC(1150));
    assert(sensor_logging::stop() == 0); // no hang waiting for missing ADC data
    bool timeout = false;
    {
        std::lock_guard lock(sd.mutex);
        for (auto& s : sd.samples) if (s.type == storage::SampleType::LoadCell && s.load_cell_error == -ETIMEDOUT) {
            timeout = true; assert(s.load_cell_flags == 0);
        }
    }
    assert(timeout);
    assert(sensor_logging::snapshot(snapshot, &load) == 0);
    assert(!(load.flags & messaging::LOAD_RAW_VALID));
    std::puts("Load-cell idle/logging/stop lifecycle and missing-DRDY checks passed");
    std::fflush(stdout); std::_Exit(0);
}
