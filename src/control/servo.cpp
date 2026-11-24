#include "control/servo.hpp"
#include "bsp.hpp"

#include <zephyr/drivers/pwm.h>

#include <errno.h>

namespace gse::control {

namespace {

Servo controller;

} // namespace

Servo& servoController()
{
    return controller;
}

int Servo::initialize()
{
    const auto& pwm = bsp::servoPwm();

    if (!pwm_is_ready_dt(&pwm)) {
        return -ENODEV;
    }

    const int ret = pwm_set_pulse_dt(&pwm, 0);

    if (ret == 0) {
        initialized_ = true;
    }

    return ret;
}

int Servo::setPulseUs(uint32_t pulse_us)
{
    if (!initialized_) {
        return -ENODEV;
    }

    if (pulse_us < bsp::servo::MIN_PULSE_US ||
        pulse_us > bsp::servo::MAX_PULSE_US) {
        return -EINVAL;
    }

    return pwm_set_pulse_dt(
        &bsp::servoPwm(),
        PWM_USEC(pulse_us)
    );
}

int Servo::disable()
{
    if (!initialized_) {
        return -ENODEV;
    }

    return pwm_set_pulse_dt(
        &bsp::servoPwm(),
        0
    );
}

} // namespace gse::control
