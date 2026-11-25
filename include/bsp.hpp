#ifndef BSP_H
#define BSP_H

#include <zephyr/device.h>
#include <zephyr/drivers/gpio.h>
#include <zephyr/drivers/pwm.h>

#include <stdint.h>

#include "control/servo.hpp"

#define MAX_SERVOS 1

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

constexpr uint8_t SERVO_PORT_PIN = 14;  // PD14
constexpr uint8_t GREEN_LED_PIN  = 0;   // PB0
constexpr uint8_t YELLOW_LED_PIN = 1;   // PE1

constexpr uint8_t SERVO_PWM_CHANNEL = 3; // TIM4 CH3

} // namespace pins

/**
 * @brief Servo configuration.
 */
extern ::gse::control::Servo servo1;
extern ::gse::control::Servo* servos[MAX_SERVOS];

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