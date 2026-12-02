#ifndef CONTROL_IGNITER_H
#define CONTROL_IGNITER_H

#include <stdint.h>
#include <zephyr/drivers/gpio.h>
#include <zephyr/kernel.h>

namespace gse::control {

/**
 * @brief Igniter output (IGN, PE13 / D3, active HIGH).
 *
 * Owns the output pin and the timing that must not depend on the link:
 * a test pulse ends on a board timer even if no further command arrives,
 * and the arm countdown is measured on the board.
 *
 * States, as in the ESP-NOW vehicle.ino:
 *   Off    -> arm()   -> Arming -> (countdown elapses) -> Armed
 *   Armed  -> fire()  -> On      (latched until safe())
 *   Off    -> pulse() -> Pulse   (ends by itself after the pulse time)
 *   any    -> safe()  -> Off     (output LOW, disarmed, pulse cancelled)
 *
 * Interlocks with the valves are the caller's job (GseController).
 *
 * @note Thread-safe: callable from any thread; the pulse end runs on the
 *       system work queue.
 */
class Igniter {
public:
    static constexpr uint32_t DEFAULT_PULSE_MS = 1000;   // ESP-NOW ground.ino IGN_ON_MS
    static constexpr uint32_t MAX_PULSE_MS     = 2000;   // ESP-NOW vehicle.ino MAX_IGN_ON_MS
    static constexpr uint32_t DEFAULT_ARM_MS   = 5000;   // ESP-NOW ground.ino IGN_ARM default
    static constexpr uint32_t MAX_ARM_MS       = 60000;  // ESP-NOW vehicle.ino MAX_IGN_ARM_MS

    enum class State : uint8_t {
        Off,
        Arming,   ///< Countdown running; fire() refused.
        Armed,    ///< Countdown finished; fire() allowed.
        On,       ///< Latched on by fire().
        Pulse,    ///< Timed test pulse.
    };

    /**
     * @brief Configure the pin as an output driven LOW.
     *
     * Call before anything else at boot.
     */
    [[nodiscard]] int initialize(const gpio_dt_spec& gpio);

    /**
     * @brief Arm and start the countdown (0..MAX_ARM_MS).
     *
     * @retval -EBUSY  Output is on or pulsing.
     * @retval -EINVAL Countdown above MAX_ARM_MS.
     */
    [[nodiscard]] int arm(uint32_t countdown_ms);

    /**
     * @brief Latch the output on.
     *
     * @retval -EPERM  Not armed.
     * @retval -EAGAIN Countdown still running.
     */
    [[nodiscard]] int fire();

    /**
     * @brief Output on for duration_ms (capped at MAX_PULSE_MS), then off.
     *
     * @retval -EBUSY Not in the Off state.
     */
    [[nodiscard]] int pulse(uint32_t duration_ms);

    /**
     * @brief Output LOW, disarmed, any pulse cancelled. Always attempted.
     */
    int safe();

    /** @brief Current state (Arming becomes Armed when the countdown ends). */
    State state() const;

    /** @brief Milliseconds left on the arm countdown (0 unless Arming). */
    uint32_t armRemainingMs() const;

private:
    struct WorkContext {
        k_work_delayable work{};
        Igniter* owner = nullptr;
    };

    static void pulseEnd(k_work* work);
    int drive(bool on);
    State stateLocked() const;

    gpio_dt_spec gpio_{};
    mutable k_spinlock lock_{};
    State state_ = State::Off;
    int64_t arm_start_ms_ = 0;
    uint32_t arm_required_ms_ = 0;
    WorkContext pulse_end_{};
    bool initialized_ = false;
};

} // namespace gse::control

#endif // CONTROL_IGNITER_H
