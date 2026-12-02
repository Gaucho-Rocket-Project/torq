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

    if (!device_is_ready(pwm_.dev)) {
        return -ENODEV;
    }

    return pwm_set(
        pwm_.dev,
        pwm_.channel,
        PWM_USEC(PERIOD_US),
        PWM_USEC(pulse_us),
        pwm_.flags
    );
}

int Servo::center() {
    return setPulseWidth(CENTER_US);
}

int Servo::home() {
    return setPulseWidth(HOME_US);
}

} // namespace gse::control
