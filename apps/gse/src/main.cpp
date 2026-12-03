#include <zephyr/kernel.h>
#include <zephyr/device.h>
#include <zephyr/drivers/uart.h>
#include <zephyr/logging/log.h>

#include <errno.h>

LOG_MODULE_REGISTER(uart_test, LOG_LEVEL_INF);

namespace {

const struct device* const uart =
    DEVICE_DT_GET(DT_ALIAS(test_uart));

constexpr char message[] = "Hello World!\r\n";

} // namespace

int main()
{
    LOG_INF("UART polling test starting");

    if (!device_is_ready(uart)) {
        LOG_ERR("UART device not ready");
        return -ENODEV;
    }

    LOG_INF("UART initialized");

    while (true) {
        for (size_t i = 0; i < sizeof(message) - 1; ++i) {
            uart_poll_out(uart, message[i]);
        }

        k_msleep(1000);
    }

    return 0;
}