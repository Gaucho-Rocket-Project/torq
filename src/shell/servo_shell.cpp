#include "control/gse_controller.hpp"
#include "control/servo.hpp"
#include "bsp.hpp"

#include <zephyr/shell/shell.h>

#include <errno.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

static int cmd_servo(const struct shell* sh, size_t argc, char** argv)
{
    if (argc != 3) {
        shell_error(sh, "Usage: servo <number> <500-2500|off>");
        return -EINVAL;
    }

    char* end = nullptr;
    unsigned long servo_num = strtoul(argv[1], &end, 10);

    if (end == argv[1] || *end != '\0' ||
        servo_num < 1 || servo_num > MAX_SERVOS) {
        shell_error(sh, "Valid servo numbers: 1-%d", MAX_SERVOS);
        return -EINVAL;
    }

    ::gse::control::Servo* servo = ::gse::bsp::servos[static_cast<uint8_t>(servo_num-1)];
    if (servo == nullptr) {
        shell_error(sh, "Servo %lu not configured", servo_num);
        return -ENODEV;
    }

    // Same rule as MAV_CMD_DO_SET_SERVO: FILL/SRV belong to the GSE
    // controller, and raw servo control is TEST only.
    const ::gse::control::Result raw =
        ::gse::control::controller().checkRawServo(servo_num - 1);
    if (!raw.accepted()) {
        shell_error(sh, "Servo %lu: %s", servo_num, ::gse::control::reasonText(raw.reason));
        return -EPERM;
    }

    // Disable selected servo.
    if (strcmp(argv[2], "off") == 0) {
        int ret = servo->disable();

        if (ret != 0) {
            shell_error(sh, "Failed: %d", ret);
            return ret;
        }

        shell_print(
            sh,
            "Servo %lu PWM disabled",
            servo_num
        );
        return 0;
    }

    // Parse pulse width.
    end = nullptr;
    long pulse = strtol(argv[2], &end, 10);

    if (end == argv[2] || *end != '\0' ||
        pulse < 500 || pulse > 2500) {
        shell_error(sh, "Valid range: 500-2500 us");
        return -EINVAL;
    }

    int ret = servo->setPulseWidth(static_cast<uint32_t>(pulse));
    if (ret != 0) {
        shell_error(sh, "PWM failed: %d", ret);
        return ret;
    }

    shell_print(
        sh,
        "Servo %lu pulse set to %ld us",
        servo_num,
        pulse
    );

    return 0;
}

SHELL_CMD_ARG_REGISTER(
    servo,
    NULL,
    "Servo control: servo <number> <500-2500|off>",
    cmd_servo,
    3,
    0
);