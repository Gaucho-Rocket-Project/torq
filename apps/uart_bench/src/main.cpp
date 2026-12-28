#include <zephyr/kernel.h>
#include <zephyr/device.h>
#include <zephyr/drivers/uart.h>

#include <minimal/mavlink.h>

#define UART_NODE DT_ALIAS(bench_uart)

#define SYSTEM_ID 42
#define COMPONENT_ID 1

static const struct device *const uart =
    DEVICE_DT_GET(UART_NODE);

static void send_heartbeat(void)
{
    mavlink_message_t message;
    uint8_t buffer[MAVLINK_MAX_PACKET_LEN];

    mavlink_msg_heartbeat_pack(
        SYSTEM_ID,
        COMPONENT_ID,
        &message,
        MAV_TYPE_GENERIC,
        MAV_AUTOPILOT_INVALID,
        0,
        0,
        MAV_STATE_STANDBY
    );

    uint16_t length =
        mavlink_msg_to_send_buffer(buffer, &message);

    for (uint16_t i = 0; i < length; i++) {
        uart_poll_out(uart, buffer[i]);

        /*
         * Temporary pacing for the DX-LR42 UART
         * interoperability issue.
         */
        k_msleep(2);
    }
}

int main(void)
{
    if (!device_is_ready(uart)) {
        printk("UART device not ready\n");
        return -1;
    }

    printk("MAVLink heartbeat bench started\n");

    while (1) {
        send_heartbeat();
        k_msleep(1000);
    }

    return 0;
}