#include "daq/link.hpp"
#include "daq/client.hpp"

#include <zephyr/device.h>
#include <zephyr/drivers/uart.h>
#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>
#include <zephyr/random/random.h>
#include <zephyr/sys/atomic.h>
#include <zephyr/sys/ring_buffer.h>
#include <errno.h>

LOG_MODULE_REGISTER(daq_link, LOG_LEVEL_INF);

namespace {
const device* const uart = DEVICE_DT_GET(DT_ALIAS(daq_uart));
RING_BUF_DECLARE(rx_ring, 512);
K_MUTEX_DEFINE(client_mutex);
K_THREAD_STACK_DEFINE(receiver_stack, 2048);
k_thread receiver_thread;
// Preserve the hardware error flags; keep software overflow in a separate bit.
constexpr atomic_val_t buffer_overflow = 1 << 16;
atomic_t rx_loss = ATOMIC_INIT(0);
gse::daq::Client client;
gse::daq::Control control;
bool ready = false;
messaging::Sensors latest_sensors{};
messaging::LoadCell latest_load_cell{};
bool load_cell_pending = false;
int64_t load_cell_received_ms = 0;
bool sensors_pending = false;
int64_t sensors_received_ms = 0;

void log_heartbeat(int64_t now_ms)
{
    const int64_t age = client.heartbeat_age(now_ms);
    if (age < 0) {
        LOG_INF("DAQ heartbeat: not seen");
    } else {
        LOG_INF("DAQ heartbeat: %s (last received %lld ms ago)",
                age <= 3000 ? "active" : "stale", static_cast<long long>(age));
    }
}

void uart_callback(const device* dev, void*)
{
    uart_irq_update(dev);
    const int errors = uart_err_check(dev);
    if (errors > 0) {
        atomic_or(&rx_loss, errors);
    }
    if (uart_irq_rx_ready(dev) <= 0) {
        return;
    }
    uint8_t bytes[32];
    int count;
    do {
        count = uart_fifo_read(dev, bytes, sizeof(bytes));
        if (count > 0 && ring_buf_put(&rx_ring, bytes, count) != static_cast<uint32_t>(count)) {
            atomic_or(&rx_loss, buffer_overflow);
        }
    } while (count == static_cast<int>(sizeof(bytes)));
}

void receive_loop(void*, void*, void*)
{
    atomic_val_t recent_loss = 0;
    int64_t next_loss_log_ms = 0;
    int64_t next_invalid_log_ms = 0;
    bool heartbeat_seen = false;
    bool sensors_seen = false;
    for (;;) {
        k_mutex_lock(&client_mutex, K_FOREVER);
        const auto loss = atomic_set(&rx_loss, 0);
        if (loss != 0) {
            // Keep the ring's producer/consumer ownership intact while draining.
            uint8_t discarded[32];
            for (unsigned i = 0; i < 16; ++i) {
                if (ring_buf_get(&rx_ring, discarded, sizeof(discarded)) == 0) {
                    break;
                }
            }
            client.invalidate();
            recent_loss |= loss;
        }
        const int64_t now_ms = k_uptime_get();
        if (recent_loss != 0 && now_ms >= next_loss_log_ms) {
            LOG_WRN("DAQ UART RX loss: overrun=%d parity=%d framing=%d noise=%d break=%d buffer_overflow=%d; resynchronizing",
                    !!(recent_loss & UART_ERROR_OVERRUN),
                    !!(recent_loss & UART_ERROR_PARITY),
                    !!(recent_loss & UART_ERROR_FRAMING),
                    !!(recent_loss & UART_ERROR_NOISE),
                    !!(recent_loss & UART_BREAK),
                    !!(recent_loss & buffer_overflow));
            recent_loss = 0;
            next_loss_log_ms = now_ms + 1000;
        }
        uint8_t byte;
        for (unsigned i = 0; i < 256 && ring_buf_get(&rx_ring, &byte, 1) == 1; ++i) {
            messaging::Message message{};
            const auto received = client.receive(byte, message, now_ms);
            using Received = gse::daq::Client::Received;
            if (received == Received::LoadCell) {
                latest_load_cell = client.load_cell();
                load_cell_pending = true;
                load_cell_received_ms = now_ms;
            } else if (received == Received::Sensors) {
                latest_sensors = client.sensors();
                sensors_received_ms = now_ms;
                sensors_pending = true;
                if (!sensors_seen) {
                    LOG_INF("DAQ sensor stream received; forwarding via MAVLink");
                    sensors_seen = true;
                }
            } else if (received == Received::Status) {
                const auto& status = client.status();
                log_heartbeat(now_ms);
                LOG_INF("DAQ state: %s (last FSM error: %ld)", messaging::to_string(status.state),
                        static_cast<long>(status.error));
                LOG_INF("DAQ SD: %s (last write error: %ld)",
                        status.sd_mounted ? "mounted" : "unmounted",
                        static_cast<long>(status.sd_error));
                LOG_INF("DAQ SD log folder: %s", status.folder[0] ? status.folder : "none");
            } else if (received == Received::Reply) {
                control.receive(message);
                if (message.type == messaging::MessageType::FAILED ||
                    message.type == messaging::MessageType::REJECTED) {
                    LOG_WRN("DAQ RX: %lu,%s,%s", static_cast<unsigned long>(message.request_id),
                            messaging::to_string(message.type), messaging::to_string(message.result));
                } else {
                    LOG_INF("DAQ RX: %lu,%s,%s", static_cast<unsigned long>(message.request_id),
                            messaging::to_string(message.type), messaging::to_string(message.result));
                }
            } else if (received == Received::Unmatched) {
                LOG_WRN("DAQ unmatched RX: %lu,%s,%s", static_cast<unsigned long>(message.request_id),
                        messaging::to_string(message.type), messaging::to_string(message.result));
            } else if (received == Received::Invalid && now_ms >= next_invalid_log_ms) {
                LOG_WRN("Invalid DAQ response frame");
                next_invalid_log_ms = now_ms + 1000;
            } else if (received == Received::Heartbeat && !heartbeat_seen) {
                heartbeat_seen = true;
                LOG_INF("DAQ heartbeat received; UART RX verified");
            }
            // Report only the first heartbeat; it does not complete a request.
        }
        if (client.status_timed_out(now_ms)) {
            LOG_WRN("DAQ status query timed out after 5 s; state, SD and log folder unknown");
            log_heartbeat(now_ms);
        }
        uint32_t id;
        if (client.timed_out(k_uptime_get(), id)) {
            control.timeout(id);
            LOG_WRN("DAQ request %lu has no final reply after 30 s; repeat the same command to retry",
                    static_cast<unsigned long>(id));
        }
        k_mutex_unlock(&client_mutex);
        k_msleep(10);
    }
}
} // namespace

namespace gse::daq {

bool take_load_cell(messaging::LoadCell& sample)
{
    k_mutex_lock(&client_mutex, K_FOREVER);
    const bool available = load_cell_pending && k_uptime_get() - load_cell_received_ms <= 3000;
    if (available) { sample = latest_load_cell; }
    load_cell_pending = false;
    k_mutex_unlock(&client_mutex);
    return available;
}

bool take_sensors(messaging::Sensors& sensors)
{
    k_mutex_lock(&client_mutex, K_FOREVER);
    const bool available = sensors_pending && k_uptime_get() - sensors_received_ms <= 3000;
    if (available) { sensors = latest_sensors; }
    sensors_pending = false;
    k_mutex_unlock(&client_mutex);
    return available;
}

int initialize()
{
    k_mutex_lock(&client_mutex, K_FOREVER);
    int ret = 0;
    if (ready) {
        ret = -EALREADY;
    } else if (!device_is_ready(uart)) {
        ret = -ENODEV;
    } else {
        ret = uart_irq_callback_user_data_set(uart, uart_callback, nullptr);
        if (ret == 0) {
            // Avoid restarting at the same request ID after a GSE-only reboot.
            client.reset(sys_rand32_get());
            ready = true;
            uart_irq_rx_enable(uart);
            k_thread_create(&receiver_thread, receiver_stack,
                            K_THREAD_STACK_SIZEOF(receiver_stack), receive_loop,
                            nullptr, nullptr, nullptr, 7, 0, K_NO_WAIT);
            LOG_INF("DAQ link ready on %s at 115200 baud", uart->name);
        }
    }
    k_mutex_unlock(&client_mutex);
    return ret;
}

static int send_locked(messaging::Command command, uint32_t& request_id)
{
    uint8_t frame[128]{};
    const bool retry = command != messaging::Command::STATUS && client.awaiting_reply();
    const int length = ready
        ? client.prepare(command, frame, sizeof(frame), request_id, k_uptime_get()) : -ENODEV;
    if (command == messaging::Command::STATUS) {
        log_heartbeat(k_uptime_get());
    }
    if (length >= 0) {
        // Short command frames take only a few milliseconds at 115200 baud.
        // Serialize complete frames with RX bookkeeping and other shell callers.
        if (retry) {
            uart_poll_out(uart, 0x00); // Resynchronize a partial previous request.
        }
        for (int i = 0; i < length; ++i) {
            uart_poll_out(uart, frame[i]);
        }
        LOG_INF("DAQ TX: %lu,REQUEST,NONE,%s", static_cast<unsigned long>(request_id),
                messaging::to_string(command));
    }
    return length < 0 ? length : 0;
}

int send(messaging::Command command, uint32_t& request_id)
{
    k_mutex_lock(&client_mutex, K_FOREVER);
    const int ret = control.pending() && command != messaging::Command::STATUS
        ? -EBUSY : send_locked(command, request_id);
    k_mutex_unlock(&client_mutex);
    return ret;
}

ControlReply request_remote(uint32_t id, messaging::Command command)
{
    k_mutex_lock(&client_mutex, K_FOREVER);
    ControlReply reply;
    if (control.request(id, command, client.awaiting_reply(), reply)) {
        uint32_t uart_id = 0;
        const int ret = send_locked(command, uart_id);
        reply = control.submitted(ret, uart_id);
    }
    k_mutex_unlock(&client_mutex);
    return reply;
}

bool take_control_reply(ControlReply& reply)
{
    k_mutex_lock(&client_mutex, K_FOREVER);
    const bool available = control.take_reply(reply);
    k_mutex_unlock(&client_mutex);
    return available;
}

} // namespace gse::daq
