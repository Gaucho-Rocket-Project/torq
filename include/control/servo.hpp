#ifndef CONTROL_SERVO_H
#define CONTROL_SERVO_H

#include <stdint.h>

namespace gse::control {

class Servo {
public:
    int initialize();

    // Set a servo pulse width in microseconds.
    int setPulseUs(uint32_t pulse_us);

    // Disable PWM pulses, not electrical power.
    int disable();

private:
    bool initialized_ = false;
};

Servo& servoController();

} // namespace gse::control

#endif // CONTROL_SERVO_CONTROLLER_H