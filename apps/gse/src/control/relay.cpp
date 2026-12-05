#include "control/relay.hpp"
#include <zephyr/drivers/gpio.h>
#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>
#include <zephyr/random/random.h>

LOG_MODULE_REGISTER(gse_relay, LOG_LEVEL_INF);

namespace gse::relay {
namespace {
const gpio_dt_spec pin = GPIO_DT_SPEC_GET(DT_NODELABEL(timed_relay), gpios);
control::RelayState state;
k_spinlock lock;
int set_output(bool on) { return gpio_pin_set_dt(&pin, on); }

void expired(k_timer*) {
    const auto key = k_spin_lock(&lock);
    // Direct STM32 GPIO write in timer ISR: no dependency on network or workqueue.
    state.expire(k_uptime_get(), set_output);
    k_spin_unlock(&lock, key);
}
K_TIMER_DEFINE(off_timer, expired, nullptr);

Status snapshot() {
    return {state.next_token, state.request_token, state.remaining(k_uptime_get()), state.output, state.result};
}
}

int initialize() {
    if (!gpio_is_ready_dt(&pin)) { return -ENODEV; }
    const int rc = gpio_pin_configure_dt(&pin, GPIO_OUTPUT_INACTIVE);
    if (rc != 0) { return rc; }
    state = control::RelayState(sys_rand32_get());
    LOG_INF("Timed relay ready: PG12 / D7 / CN10-2, inactive");
    return 0;
}

Status request(uint32_t token, uint32_t duration_ms) {
    const auto key = k_spin_lock(&lock);
    const auto old_deadline = state.deadline;
    state.request(token, duration_ms, k_uptime_get(), set_output);
    if (state.output != control::RelayOutput::On) {
        k_timer_stop(&off_timer);
    } else if (state.deadline != old_deadline) {
        k_timer_start(&off_timer, K_MSEC(duration_ms), K_NO_WAIT);
    }
    const auto reply = snapshot();
    k_spin_unlock(&lock, key);
    LOG_INF("Relay request: %u ms, result %u, output %u", duration_ms,
            static_cast<unsigned>(reply.result), static_cast<unsigned>(reply.output));
    return reply;
}

Status status() {
    const auto key = k_spin_lock(&lock);
    const auto value = snapshot();
    k_spin_unlock(&lock, key);
    return value;
}
} // namespace gse::relay
