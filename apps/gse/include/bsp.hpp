#ifndef BSP_H
#define BSP_H

#include <zephyr/device.h>
#include <zephyr/drivers/gpio.h>
#include <zephyr/drivers/pwm.h>

#include <stdint.h>

#include "control/servo.hpp"

#define MAX_SERVOS ::gse::control::SERVO_COUNT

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

// In servo number order: PD14/TIM4_CH3, PD15/TIM4_CH4,
// PE9/TIM1_CH1, PE11/TIM1_CH2. See the board overlay and doc/servo-pins.md.
constexpr uint8_t GREEN_LED_PIN  = 0;   // PB0
constexpr uint8_t YELLOW_LED_PIN = 1;   // PE1



} // namespace pins

/**
 * @brief Servo configuration.
 */
extern ::gse::control::Servo servo1, servo2, servo3, servo4;
extern ::gse::control::Servo* servos[MAX_SERVOS];

/**
 * @brief Access hardware devices defined by devicetree.
 */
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