#ifndef CONTROL_SERVO_H
#define CONTROL_SERVO_H

#include <stdint.h>
#include <zephyr/drivers/pwm.h>

namespace gse::control {

class Servo {
public:
    static constexpr uint32_t PERIOD_US  = 20000;
    static constexpr uint32_t MIN_US     = 500;
    static constexpr uint32_t CENTER_US  = 1500;
    static constexpr uint32_t MAX_US     = 2500;
    // Boot / rest position: SERVO_HOME_US in the ESP-NOW vehicle.ino.
    static constexpr uint32_t HOME_US    = 2500;

    [[nodiscard]] int initialize(const pwm_dt_spec& pwm);
    [[nodiscard]] int disable();

    [[nodiscard]] int setPulseWidth(uint32_t pulse_us);
    [[nodiscard]] int center();
    [[nodiscard]] int home();

private:
    pwm_dt_spec pwm_;
    bool initialized_;
};

} // namespace gse::control

#endif // CONTROL_SERVO_CONTROLLER_H