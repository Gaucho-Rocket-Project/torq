#include "app/telemetry.hpp"
#include "app/sensor_logging.hpp"
#include "uart.hpp"
#include <zephyr/logging/log.h>
#include <errno.h>
#include <string.h>

LOG_MODULE_REGISTER(telemetry, LOG_LEVEL_INF);
K_THREAD_STACK_DEFINE(telemetry_stack, 4096);

int TelemetryTask::start()
{
    if (started_) { return -EALREADY; }
    started_ = true;
    k_thread_create(&thread_, telemetry_stack, K_THREAD_STACK_SIZEOF(telemetry_stack),
                    run, this, nullptr, nullptr, 6, 0, K_NO_WAIT);
    k_thread_name_set(&thread_, "live_telemetry");
    return 0;
}

void TelemetryTask::run(void* owner, void*, void*)
{
    auto& self = *static_cast<TelemetryTask*>(owner);
    uint32_t sequence = 0;
    int64_t next_ms = k_uptime_get() + 1000;
    for (;;) {
        const int64_t wait_ms = next_ms - k_uptime_get();
        if (wait_ms > 0) { k_msleep(wait_ms); }
        char frame[256];
        constexpr char heartbeat[] = "heartbeat\r\n";
        memcpy(frame, heartbeat, sizeof(heartbeat) - 1);
        size_t length = sizeof(heartbeat) - 1;
        messaging::Sensors sensors;
        messaging::LoadCell load;
        char load_frame[protocol::LOAD_CELL_FRAME_CAPACITY];
        int load_length = 0;
        int ret = sensor_logging::snapshot(sensors, &load);
        if (ret == 0) {
            sensors.sequence = sequence;
            load.sequence = sequence++;
            load_length = protocol::encode(load, load_frame, sizeof(load_frame));
            ret = protocol::encode(sensors, frame + length, sizeof(frame) - length);
            if (ret > 0) { length += ret; }
        }
        if (ret < 0) { LOG_WRN("Sensor snapshot failed: %d", ret); }
        if (load_length < 0) { LOG_WRN("Load-cell encoding failed: %d", load_length); }
        // Separate bounded queue entries; each is copied before DMA starts.
        k_mutex_lock(&self.tx_mutex_, K_FOREVER);
        ret = self.uart_.write(reinterpret_cast<const uint8_t*>(frame), length);
        if (ret == 0 && load_length > 0) {
            ret = self.uart_.write(reinterpret_cast<const uint8_t*>(load_frame), load_length);
        }
        k_mutex_unlock(&self.tx_mutex_);
        if (ret < 0) { LOG_WRN("Live telemetry could not be queued: %d", ret); }
        next_ms += 1000;
        // Skip missed periods after slow IO; never burst old snapshots.
        if (next_ms <= k_uptime_get()) { next_ms = k_uptime_get() + 1000; }
    }
}
