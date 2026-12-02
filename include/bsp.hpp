#ifndef BSP_H
#define BSP_H

#include <zephyr/device.h>
#include <zephyr/drivers/gpio.h>
#include <zephyr/drivers/pwm.h>

#include <stdint.h>

#include "control/igniter.hpp"
#include "control/servo.hpp"

#define MAX_SERVOS 4

namespace gse::bsp {

/**
 * @brief Board identification.
 */
struct Board {
    static constexpr const char* NAME = "NUCLEO-H753ZI";
    static constexpr const char* REVISION = "MB1364";
};

/**
 * @brief Physical board pin definitions.
 *
 * These document the hardware mapping.
 * Actual pin multiplexing is configured in devicetree.
 */
namespace pins {

// Servo signal pins and their timer channels (see boards/nucleo_h753zi.overlay).
constexpr uint8_t SERVO1_PIN = 14;      // PD14, D10, TIM4 CH3
constexpr uint8_t SERVO2_PIN = 9;       // PE9,  D6,  TIM1 CH1 (FILL in GSE docs/HARDWARE.md)
constexpr uint8_t SERVO3_PIN = 11;      // PE11, D5,  TIM1 CH2 (SRV in GSE docs/HARDWARE.md)
constexpr uint8_t SERVO4_PIN = 14;      // PE14, D4,  TIM1 CH4

constexpr uint8_t SERVO1_PWM_CHANNEL = 3; // TIM4 CH3
constexpr uint8_t SERVO2_PWM_CHANNEL = 1; // TIM1 CH1
constexpr uint8_t SERVO3_PWM_CHANNEL = 2; // TIM1 CH2
constexpr uint8_t SERVO4_PWM_CHANNEL = 4; // TIM1 CH4

constexpr uint8_t IGN_PIN = 13;         // PE13, D3, active HIGH (GSE docs/HARDWARE.md)

constexpr uint8_t GREEN_LED_PIN  = 0;   // PB0
constexpr uint8_t YELLOW_LED_PIN = 1;   // PE1

} // namespace pins

/**
 * @brief Servo configuration.
 */
extern ::gse::control::Servo servo1;
extern ::gse::control::Servo servo2;
extern ::gse::control::Servo servo3;
extern ::gse::control::Servo servo4;
extern ::gse::control::Servo* servos[MAX_SERVOS];

/**
 * @brief Igniter output (PE13). Use it through gse::control::controller().
 */
extern ::gse::control::Igniter igniter;

/**
 * @brief Access hardware devices defined by devicetree.
 */
const pwm_dt_spec& servoPwm();
const gpio_dt_spec& greenLed();
const gpio_dt_spec& yellowLed();

/**
 * @brief Initialize board peripherals.
 *
 * @return 0 on success, negative errno on failure.
 */
int initialize();

/**
 * @brief Control user LEDs.
 */
int setGreenLed(bool enabled);
int setYellowLed(bool enabled);

} // namespace gse::bsp

#endif // BSP_H