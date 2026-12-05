#include "control/servo.hpp"
#include "bsp.hpp"

#include <zephyr/drivers/pwm.h>
#include <zephyr/kernel.h>

#include <cstdint>
#include <errno.h>

namespace gse::control {

int Servo::initialize(const pwm_dt_spec& pwm)
{
    this->pwm_ = pwm;
    if (!pwm_is_ready_dt(&pwm_)) {
        return -ENODEV;
    }

    const int ret = pwm_set_pulse_dt(&pwm_, 0);
    if (ret == 0) {
        initialized_ = true;
    }

    return ret;
}

unsigned long long Servo::getCyclesPerSecond() 
{
    uint64_t cycles_per_second = 0;
    const int ret = pwm_get_cycles_per_sec(
        pwm_.dev,
        pwm_.channel,
        &cycles_per_second
    );

    if (ret != 0) {
        return -EINVAL;
    }
    return static_cast<unsigned long long>(cycles_per_second);
}

int Servo::disable()
{
    if (!initialized_) {
        return -ENODEV;
    }
    return pwm_set_pulse_dt(&pwm_, 0);
}

int Servo::setPulseWidth(uint32_t pulse_us) {
    if (pulse_us < MIN_US || pulse_us > MAX_US) {
        return -EINVAL;
    }

    if (!initialized_ || !device_is_ready(pwm_.dev)) {
        return -ENODEV;
    }

    const int ret = pwm_set(
        pwm_.dev,
        pwm_.channel,
        PWM_USEC(PERIOD_US),
        PWM_USEC(pulse_us),
        pwm_.flags
    );

    if (ret == 0) {
        period_usec_ = PERIOD_US;
        pulse_usec_ = pulse_us;
        duty_cycle_ = (static_cast<float>(pulse_us) * 100.0f) / static_cast<float>(PERIOD_US);
    }
    return ret;
}

[[nodiscard]] int Servo::getStatus(ServoStatus *status) const {
    if (status == nullptr) {
        return -EINVAL;
    }
    if (!initialized_) {
        return -ENODEV;
    }
    status->period_usec = static_cast<uint32_t>(period_usec_);
    status->pulse_usec = static_cast<uint32_t>(pulse_usec_);
    status->duty_cycle = duty_cycle_;
    return 0;
}

int Servo::center() {
    return setPulseWidth(CENTER_US);
}

} // namespace gse::control
