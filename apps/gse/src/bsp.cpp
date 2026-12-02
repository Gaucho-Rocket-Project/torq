#include "bsp.hpp"

#include <zephyr/devicetree.h>
#include <zephyr/logging/log.h>

#include <errno.h>

LOG_MODULE_REGISTER(bsp, LOG_LEVEL_INF);

namespace gse::bsp {

::gse::control::Servo servo1;
::gse::control::Servo* servos[MAX_SERVOS] = {&servo1};

namespace {

static const pwm_dt_spec servo_pwm[MAX_SERVOS] = {
    PWM_DT_SPEC_GET(DT_NODELABEL(servo_pwm1))
};


static const gpio_dt_spec green_led = GPIO_DT_SPEC_GET(DT_ALIAS(led0), gpios);
static const gpio_dt_spec yellow_led = GPIO_DT_SPEC_GET(DT_ALIAS(led1), gpios);

bool initialized = false;

} // namespace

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

    for (int i = 0; i < MAX_SERVOS; ++i) {
        if (!pwm_is_ready_dt(&servo_pwm[i])) {
            LOG_ERR("Servo PWM %d device not ready", i+1);
            return -ENODEV;
        }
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
    
    for (int i = 0; i < MAX_SERVOS; ++i) {
        ret = servos[i]->initialize(servo_pwm[i]);
        if (ret != 0) {
            LOG_ERR("Servo %d initialization failed: %d", i+1, ret);
            return ret;
        }
        LOG_INF("PWM %d frequency: %llu cycles/sec", i+1, servos[i]->getCyclesPerSecond());
        LOG_INF("PWM %d period: %u us", i+1, servos[i]->getPeriod());
    }

    for (int i = 0; i < MAX_SERVOS; ++i) {
        ret = pwm_set_pulse_dt(&servo_pwm[i], 0);
        if (ret != 0) {
            LOG_ERR("Servo %d PWM initialization failed", i+1);
            return ret;
        }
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
