#include "control/servo.hpp"
#include "bsp.hpp"

#include <zephyr/shell/shell.h>

#include <errno.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

void print_servo_status(const struct shell* sh, size_t servo_num, ::gse::control::Servo* servo)
{
    if (servo == nullptr) {
        shell_warn(sh, "Servo %zu: not configured", servo_num);
        return;
    }

    ::gse::control::ServoStatus status{};
    if (const int ret = servo->getStatus(&status); ret < 0) {
        shell_error(sh, "Servo %zu: failed to get status (%d)", servo_num, ret);
        return;
    }

    const auto [period, pulse, duty] = status;
    shell_print(
        sh,
        "Servo %zu: \n\tPeriod: %u us\n\tPulse: %u us\n\tDuty: %.2f%%\n",
        servo_num,
        period,
        pulse,
        static_cast<double>(duty)
    );
}

int parse_servo_index(const struct shell* sh, const char* arg, size_t* out_idx)
{
    char* end = nullptr;
    const unsigned long servo_num = strtoul(arg, &end, 10);

    if (end == arg || *end != '\0' || servo_num < 1 || servo_num > MAX_SERVOS) {
        shell_error(sh, "Valid servo numbers: 1-%u", MAX_SERVOS);
        return -EINVAL;
    }

    *out_idx = static_cast<size_t>(servo_num - 1);
    return 0;
}

int cmd_servo_status(const struct shell* sh, size_t argc, char** argv)
{
    if (argc == 1) {
        for (size_t i = 0; i < MAX_SERVOS; ++i) {
            print_servo_status(sh, i + 1, ::gse::bsp::servos[i]);
        }
        return 0;
    }

    size_t idx = 0;
    if (const int err = parse_servo_index(sh, argv[1], &idx); err != 0) {
        return err;
    }

    print_servo_status(sh, idx + 1, ::gse::bsp::servos[idx]);
    return 0;
}

int cmd_servo_set(const struct shell* sh, size_t argc, char** argv)
{
    ARG_UNUSED(argc);

    size_t idx = 0;
    if (const int err = parse_servo_index(sh, argv[1], &idx); err != 0) {
        return err;
    }

    ::gse::control::Servo* servo = ::gse::bsp::servos[idx];
    if (servo == nullptr) {
        shell_error(sh, "Servo %zu not configured", idx + 1);
        return -ENODEV;
    }

    if (strcmp(argv[2], "off") == 0) {
        if (const int ret = servo->disable(); ret != 0) {
            shell_error(sh, "Failed: %d", ret);
            return ret;
        }
        shell_print(sh, "Servo %zu PWM disabled", idx + 1);
        return 0;
    }

    char* end = nullptr;
    const long pulse = strtol(argv[2], &end, 10);

    if (end == argv[2] || *end != '\0' || pulse < 500 || pulse > 2500) {
        shell_error(sh, "Valid range: 500-2500 us");
        return -EINVAL;
    }

    if (const int ret = servo->setPulseWidth(static_cast<uint32_t>(pulse)); ret != 0) {
        shell_error(sh, "PWM failed: %d", ret);
        return ret;
    }

    shell_print(sh, "Servo %zu pulse set to %ld us", idx + 1, pulse);
    return 0;
}

SHELL_STATIC_SUBCMD_SET_CREATE(
    sub_servo,
    SHELL_CMD_ARG(
        status,
        NULL,
        "Get active stats for all servos or a specific servo.\n"
        "Usage: servo status [1-N]",
        cmd_servo_status,
        1,
        1
    ),
    SHELL_CMD_ARG(
        set,
        NULL,
        "Set servo pulse width (500-2500 us) or turn off.\n"
        "Usage: servo set <1-N> <500-2500|off>",
        cmd_servo_set,
        3,
        0
    ),
    SHELL_SUBCMD_SET_END
);

SHELL_CMD_REGISTER(
    servo,
    &sub_servo,
    "Servo control commands.",
    NULL
);