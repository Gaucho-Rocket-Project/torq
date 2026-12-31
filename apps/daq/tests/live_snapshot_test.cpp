#include "app/sensor_logging.hpp"
#include "worker_platform.hpp"
#include <cassert>
#include <cstdlib>
#include <cstdio>

int main()
{
    Thermocouples tc;
    PressureTransducers pressure;
    ADXL345 accel;
    messaging::Sensors snapshot;
    assert(sensor_logging::snapshot(snapshot) == -ENODEV);
    assert(sensor_logging::initialize(tc, pressure, accel) == 0);
    {
        ADXL345::Reading first{}, last{};
        first.raw[0] = 1; first.fifo_overrun = true;
        last.raw[0] = 2; last.mg[0] = 8;
        accel.fifo.push_back(first); accel.fifo.push_back(last);
    }
    assert(sensor_logging::snapshot(snapshot) == 0);
    assert(!snapshot.logging && snapshot.tc_enabled_mask == 15);
    assert(snapshot.tc_valid_mask == 15 && snapshot.cj_valid_mask == 15);
    assert(snapshot.pressure_valid_mask == 15);
    assert(snapshot.acceleration_raw[0] == 2 && snapshot.acceleration_mg[0] == 8);
    assert(snapshot.acceleration_flags == 3);
    assert(storage::SDCard::instance().samples.empty()); // Idle reads never log.
    assert(sensor_logging::snapshot(snapshot) == 0);
    assert(!(snapshot.acceleration_flags & 1)); // Empty FIFO must not reuse data.
    assert(sensor_logging::start() == 0);
    std::this_thread::sleep_for(std::chrono::milliseconds(120));
    assert(sensor_logging::snapshot(snapshot) == 0 && snapshot.logging);
    assert(snapshot.tc_valid_mask == 15 && snapshot.pressure_valid_mask == 15);
    assert(sensor_logging::stop() == 0);
    size_t logged;
    { std::lock_guard lock(storage::SDCard::instance().mutex); logged = storage::SDCard::instance().samples.size(); }
    assert(sensor_logging::snapshot(snapshot) == 0 && !snapshot.logging);
    { std::lock_guard lock(storage::SDCard::instance().mutex); assert(storage::SDCard::instance().samples.size() == logged); }
    std::puts("Live snapshot acquisition tests passed");
    std::fflush(stdout);
    std::_Exit(0); // Test workers intentionally live for the process lifetime.
}
