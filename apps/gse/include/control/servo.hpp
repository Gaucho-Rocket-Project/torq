#ifndef CONTROL_SERVO_H
#define CONTROL_SERVO_H

#include <stdint.h>
#include <zephyr/drivers/pwm.h>

namespace gse::control {

struct ServoStatus {
    uint32_t period_usec{0};
    uint32_t pulse_usec{0};
    float duty_cycle{0.0f};
};

class Servo {
public:
    static constexpr uint32_t PERIOD_US  = 20000;
    static constexpr uint32_t MIN_US     = 500;
    static constexpr uint32_t CENTER_US  = 1500;
    static constexpr uint32_t MAX_US     = 2500;

    [[nodiscard]] int initialize(const pwm_dt_spec& pwm);
    [[nodiscard]] int disable();

    [[nodiscard]] int setPulseWidth(uint32_t pulse_us);
    [[nodiscard]] int center();

    [[nodiscard]] unsigned long long getCyclesPerSecond();
    [[nodiscard]] unsigned int getPeriod() 
    {
        return static_cast<unsigned int>(pwm_.period / 1000U);
    }

    [[nodiscard]] int getStatus(ServoStatus *status) const;
private:
    pwm_dt_spec pwm_;
    bool initialized_;
    uint64_t period_usec_{0};
    uint64_t pulse_usec_{0};
    float duty_cycle_{0.0f};
};

} // namespace gse::control

#endif // CONTROL_SERVO_CONTROLLER_H