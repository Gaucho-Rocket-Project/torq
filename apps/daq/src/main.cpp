#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>

#include <stdio.h>
#include <errno.h>

#include "app/config.hpp"
#include "app/system_log.hpp"
#include "bsp.hpp"
#include "drivers/led.hpp"
#include "drivers/thermocouples.hpp"
#include "drivers/pressure.hpp"
#include "drivers/adxl345.hpp"
#include "drivers/uart.hpp"
#include "drivers/sd.hpp"
#include "app/fsm.hpp"
#include "app/telemetry.hpp"
#include "app/rtc_uart.hpp"
#include "app/sensor_logging.hpp"

LOG_MODULE_REGISTER(daq, LOG_LEVEL_INF);

namespace {

UART uart(bsp::uart1); // UART and DMA contexts persist for the firmware lifetime.

} // namespace

int main()
{
    LOG_INF("STM32L496 Data Logger Starting");

    // Initialize the SD owner / RAM queue / worker before logging any events.
    const int sd_init_ret = storage::SDCard::instance().initialize();
    if (sd_init_ret < 0) {
        LOG_ERR("SD logger initialization failed: %d", sd_init_ret);
        return sd_init_ret;
    }

    SYS_LOG_INF("DAQ firmware started");

    static LED status_led(bsp::user_led);
    static Thermocouples thermocouples;
    static PressureTransducers pressure;
    static ADXL345 accelerometer;

    const int uart_ret = uart.init();
    if (uart_ret < 0) {
        SYS_LOG_ERR("USART1 initialization failed: %d", uart_ret);
        return uart_ret;
    }
    SYS_LOG_INF("USART1 initialized");

    k_mutex tx_mutex;
    k_mutex_init(&tx_mutex);
    FSM fsm(status_led, uart, tx_mutex, thermocouples, pressure, accelerometer);
    RtcUart rtc_uart(uart, tx_mutex);

    const int ret = fsm.start();

    if (ret < 0) {
        SYS_LOG_ERR("Application FSM initialization failed: %d", ret);
    } else {
        SYS_LOG_INF("DAQ application ready");
    }

    while (true) {
        const int step_ret = fsm.step();
        if (step_ret != 0) {
            SYS_LOG_ERR("FSM terminated: %d", step_ret);
            return step_ret;
        }
        rtc_uart.poll();
        k_msleep(10);
    }

    return 0;
}
