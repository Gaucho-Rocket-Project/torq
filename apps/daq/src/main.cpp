#include <zephyr/kernel.h>
#include <zephyr/device.h>
#include <zephyr/logging/log.h>

#include "uart.hpp"

LOG_MODULE_REGISTER(uart_test, LOG_LEVEL_INF);

namespace {

UART uart(DEVICE_DT_GET(DT_ALIAS(test_uart)));

constexpr uint8_t message[] = "Hello World!\r\n";

} // namespace

int main()
{
    LOG_INF("UART test starting");

    const int ret = uart.init();

    if (ret < 0) {
        LOG_ERR("UART initialization failed: %d", ret);
        return ret;
    }

    LOG_INF("UART initialized");

    while (true) {
        const int ret = uart.write(
            message,
            sizeof(message) - 1
        );

        if (ret < 0) {
            LOG_ERR("UART write failed: %d", ret);
        }

        k_msleep(1000);
    }

    return 0;
}