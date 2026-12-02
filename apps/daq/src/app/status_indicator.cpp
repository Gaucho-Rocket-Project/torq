#include "app/status_indicator.hpp"
#include "drivers/led.hpp"

#include <zephyr/kernel.h>
#include <zephyr/sys/atomic.h>

#include <errno.h>

namespace {

using status_indicator::Pattern;

constexpr uint32_t UPDATE_PERIOD_MS = 50;

LED* status_led = nullptr;

atomic_t requested_pattern = static_cast<atomic_val_t>(Pattern::RAPID);
Pattern active_pattern = Pattern::RAPID;

int64_t pattern_start_ms = 0;

bool led_on = false;
bool first_update = true;

void update_handler(k_work* work);

K_WORK_DELAYABLE_DEFINE(
    indicator_work,
    update_handler
);

/**
 * @brief Determine the LED output for a pattern.
 *
 * @param pattern Active blink pattern.
 * @param elapsed_ms Time since the pattern began.
 * @return true when the LED should be illuminated.
 */
bool evaluate_pattern(Pattern pattern, uint32_t elapsed_ms)
{
    switch (pattern) {

    case Pattern::RAPID:
        return (elapsed_ms % 200) < 100;

    case Pattern::SLOW:
        return (elapsed_ms % 1000) < 500;

    case Pattern::SOLID:
        return true;
    }

    return false;
}

/**
 * @brief Periodic status indicator work handler.
 */
void update_handler(k_work* work)
{
    (void)work;

    const int64_t now = k_uptime_get();

    const auto requested = static_cast<Pattern>(atomic_get(&requested_pattern));

    const bool pattern_changed = first_update || requested != active_pattern;

    if (pattern_changed) {
        active_pattern = requested;
        pattern_start_ms = now;
    }

    const uint32_t elapsed_ms = static_cast<uint32_t>(now - pattern_start_ms);

    const bool desired = evaluate_pattern(active_pattern, elapsed_ms);

    if (first_update || desired != led_on) {
        if (desired) {
            status_led->on();
        } else {
            status_led->off();
        }
        led_on = desired;
    }

    first_update = false;

    k_work_schedule(
        &indicator_work,
        K_MSEC(UPDATE_PERIOD_MS)
    );
}

} // namespace

namespace status_indicator {

int initialize(LED& led)
{
    if (status_led != nullptr) {
        return -EALREADY;
    }

    status_led = &led;

    const int ret = k_work_schedule(
        &indicator_work,
        K_NO_WAIT
    );

    if (ret < 0) {
        status_led = nullptr;
        return ret;
    }

    return 0;
}

void set_pattern(Pattern pattern)
{
    atomic_set(
        &requested_pattern,
        static_cast<atomic_val_t>(pattern)
    );
}

} // namespace status_indicator
