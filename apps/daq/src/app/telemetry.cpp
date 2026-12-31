#include "app/telemetry.hpp"
#include "app/sensor_logging.hpp"
#include "uart.hpp"

#include "typed_packet.hpp"
#include "frame.hpp"
#include "cobs.hpp"

#include <zephyr/logging/log.h>

#include <array>
#include <cerrno>
#include <cstddef>
#include <cstdint>
#include <span>

LOG_MODULE_REGISTER(telemetry, LOG_LEVEL_INF);

K_THREAD_STACK_DEFINE(telemetry_stack, 4096);

namespace {

// ============================================================
// Telemetry frame capacities
// ============================================================

template<messaging::PacketPayload T>
constexpr size_t frame_capacity()
{
    constexpr size_t packet_size =
        protocol::PACKET_HEADER_SIZE +
        messaging::PacketTraits<T>::payload_size +
        protocol::PACKET_CRC_SIZE;

    return protocol::cobs::encoded_capacity(packet_size);
}

constexpr size_t HEARTBEAT_FRAME_CAPACITY =
    frame_capacity<messaging::Heartbeat>();

constexpr size_t SENSORS_FRAME_CAPACITY =
    frame_capacity<messaging::Sensors>();

constexpr size_t LOAD_CELL_FRAME_CAPACITY =
    frame_capacity<messaging::LoadCell>();

constexpr size_t TELEMETRY_FRAME_CAPACITY =
    HEARTBEAT_FRAME_CAPACITY +
    SENSORS_FRAME_CAPACITY;

static_assert(TELEMETRY_FRAME_CAPACITY <= 256);
static_assert(LOAD_CELL_FRAME_CAPACITY <= 256);

// ============================================================
// Telemetry frame encoding
// ============================================================

template<messaging::PacketPayload T>
int encode_telemetry(
    const T& value,
    std::span<uint8_t> output
)
{
    constexpr size_t payload_size =
        messaging::PacketTraits<T>::payload_size;

    constexpr size_t packet_size =
        protocol::PACKET_HEADER_SIZE +
        payload_size +
        protocol::PACKET_CRC_SIZE;

    std::array<uint8_t, payload_size> payload{};
    std::array<uint8_t, packet_size> workspace{};

    protocol::PacketView packet{};

    const int length = messaging::make_packet(
        value,
        payload,
        packet
    );

    if (length < 0) {
        return length;
    }

    return protocol::encode_frame(
        packet,
        workspace,
        output
    );
}

} // namespace

// ============================================================
// Telemetry task initialization
// ============================================================

int TelemetryTask::start()
{
    if (started_) {
        return -EALREADY;
    }

    started_ = true;

    k_thread_create(
        &thread_,
        telemetry_stack,
        K_THREAD_STACK_SIZEOF(telemetry_stack),
        run,
        this,
        nullptr,
        nullptr,
        6,
        0,
        K_NO_WAIT
    );

    k_thread_name_set(&thread_, "live_telemetry");

    return 0;
}

// ============================================================
// Telemetry task
// ============================================================

void TelemetryTask::run(void* owner, void*, void*)
{
    auto& self = *static_cast<TelemetryTask*>(owner);

    uint32_t sequence = 0;
    int64_t next_ms = k_uptime_get() + 1000;

    for (;;) {
        const int64_t wait_ms =
            next_ms - k_uptime_get();

        if (wait_ms > 0) {
            k_msleep(wait_ms);
        }

        std::array<uint8_t, TELEMETRY_FRAME_CAPACITY> frame{};

        std::array<uint8_t, LOAD_CELL_FRAME_CAPACITY> load_frame{};

        size_t length = 0;
        int load_length = 0;

        // Heartbeat.
        const messaging::Heartbeat heartbeat{
            .time_boot_ms = static_cast<uint32_t>(
                k_uptime_get()
            )
        };

        int ret = encode_telemetry(
            heartbeat,
            frame
        );

        if (ret > 0) {
            length = static_cast<size_t>(ret);
        } else {
            LOG_WRN(
                "Heartbeat encoding failed: %d",
                ret
            );
        }

        // Sensor snapshot.
        messaging::Sensors sensors{};
        messaging::LoadCell load{};

        ret = sensor_logging::snapshot(
            sensors,
            &load
        );

        if (ret == 0) {
            sensors.sequence = sequence;
            load.sequence = sequence++;

            ret = encode_telemetry(
                sensors,
                std::span<uint8_t>(frame).subspan(length)
            );

            if (ret > 0) {
                length += static_cast<size_t>(ret);
            } else {
                LOG_WRN(
                    "Sensor encoding failed: %d",
                    ret
                );
            }

            load_length = encode_telemetry(
                load,
                load_frame
            );

            if (load_length < 0) {
                LOG_WRN(
                    "Load-cell encoding failed: %d",
                    load_length
                );
            }
        } else {
            LOG_WRN(
                "Sensor snapshot failed: %d",
                ret
            );
        }

        // Queue complete binary frames.
        ret = 0;

        k_mutex_lock(
            &self.tx_mutex_,
            K_FOREVER
        );

        if (length > 0) {
            ret = self.uart_.write(
                frame.data(),
                length
            );
        }

        if (ret == 0 && load_length > 0) {
            ret = self.uart_.write(
                load_frame.data(),
                static_cast<size_t>(load_length)
            );
        }

        k_mutex_unlock(&self.tx_mutex_);

        if (ret < 0) {
            LOG_WRN(
                "Live telemetry could not be queued: %d",
                ret
            );
        }

        next_ms += 1000;

        // Skip missed periods after slow IO;
        // never burst old snapshots.
        if (next_ms <= k_uptime_get()) {
            next_ms = k_uptime_get() + 1000;
        }
    }
}