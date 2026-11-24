#include "control/servo.hpp"

#include <zephyr/shell/shell.h>

#include <errno.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

using gse::control::servoController;

static int cmd_servo(
    const struct shell* sh,
    size_t argc,
    char** argv
)
{
    if (argc != 2) {
        shell_error(sh, "Usage: servo <500-2500|off>");
        return -EINVAL;
    }

    if (strcmp(argv[1], "off") == 0) {
        int ret = servoController().disable();

        if (ret != 0) {
            shell_error(sh, "Failed: %d", ret);
            return ret;
        }

        shell_print(sh, "Servo PWM disabled");
        return 0;
    }

    char* end = nullptr;
    long pulse = strtol(argv[1], &end, 10);

    if (end == argv[1] || *end != '\0' ||
        pulse < 500 || pulse > 2500) {
        shell_error(sh, "Valid range: 500-2500 us");
        return -EINVAL;
    }

    int ret = servoController().setPulseUs(
        static_cast<uint32_t>(pulse)
    );

    if (ret != 0) {
        shell_error(sh, "PWM failed: %d", ret);
        return ret;
    }

    shell_print(
        sh,
        "Servo pulse set to %ld us",
        pulse
    );

    return 0;
}

SHELL_CMD_ARG_REGISTER(
    servo,
    NULL,
    "Servo control: servo <1400-1600|off>",
    cmd_servo,
    2,
    0
);
