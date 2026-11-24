#include "bsp.hpp"

#include <zephyr/devicetree.h>
#include <zephyr/logging/log.h>

#include <errno.h>

LOG_MODULE_REGISTER(bsp, LOG_LEVEL_INF);

namespace gse::bsp {

namespace {

static const pwm_dt_spec servo_pwm = PWM_DT_SPEC_GET(DT_NODELABEL(servo_pwm));
static const gpio_dt_spec green_led = GPIO_DT_SPEC_GET(DT_ALIAS(led0), gpios);
static const gpio_dt_spec yellow_led = GPIO_DT_SPEC_GET(DT_ALIAS(led1), gpios);

bool initialized = false;

} // namespace

const pwm_dt_spec& servoPwm()
{
    return servo_pwm;
}

const gpio_dt_spec& greenLed()
{
    return green_led;
}

const gpio_dt_spec& yellowLed()
{
    return yellow_led;
}

int initialize()
{
    if (initialized) {
        return 0;
    }

    LOG_INF("Initializing %s", Board::NAME);

    if (!pwm_is_ready_dt(&servo_pwm)) {
        LOG_ERR("Servo PWM device not ready");
        return -ENODEV;
    }

    if (!gpio_is_ready_dt(&green_led)) {
        LOG_ERR("Green LED GPIO not ready");
        return -ENODEV;
    }

    if (!gpio_is_ready_dt(&yellow_led)) {
        LOG_ERR("Yellow LED GPIO not ready");
        return -ENODEV;
    }

    int ret = gpio_pin_configure_dt(
        &green_led,
        GPIO_OUTPUT_INACTIVE
    );

    if (ret != 0) {
        LOG_ERR("Green LED configuration failed");
        return ret;
    }

    ret = gpio_pin_configure_dt(
        &yellow_led,
        GPIO_OUTPUT_INACTIVE
    );

    if (ret != 0) {
        LOG_ERR("Yellow LED configuration failed");
        return ret;
    }

    ret = pwm_set_pulse_dt(&servo_pwm, 0);

    if (ret != 0) {
        LOG_ERR("Servo PWM initialization failed");
        return ret;
    }

    initialized = true;

    LOG_INF("BSP initialization complete");

    return 0;
}

int setGreenLed(bool enabled)
{
    if (!initialized) {
        return -ENODEV;
    }

    return gpio_pin_set_dt(
        &green_led,
        enabled ? 1 : 0
    );
}

int setYellowLed(bool enabled)
{
    if (!initialized) {
        return -ENODEV;
    }

    return gpio_pin_set_dt(
        &yellow_led,
        enabled ? 1 : 0
    );
}

} // namespace gse::bsp
