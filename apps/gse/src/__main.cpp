#include <zephyr/kernel.h>
#include <zephyr/device.h>
#include <zephyr/drivers/uart.h>
#include <zephyr/sys/printk.h>
#include <zephyr/sys/ring_buffer.h>
#include <zephyr/sys/atomic.h>

#include "demo_protocol.hpp"

static const struct device* const uart =
    DEVICE_DT_GET(DT_ALIAS(test_uart));

static constexpr size_t RX_BUFFER_SIZE = 128;
static constexpr int64_t RX_IDLE_TIMEOUT_MS = 20;

RING_BUF_DECLARE(rx_ring, 256);

static atomic_t dropped_bytes = ATOMIC_INIT(0);

/**
 * @brief UART receive interrupt callback.
 */
static void uart_callback(const struct device* dev, void* user_data)
{
    ARG_UNUSED(user_data);

    uart_irq_update(dev);

    if (uart_irq_rx_ready(dev) <= 0) {
        return;
    }

    uint8_t buffer[32];
    int received;

    do {
        received = uart_fifo_read(
            dev, buffer, sizeof(buffer)
        );

        if (received > 0) {
            const uint32_t written = ring_buf_put(
                &rx_ring,
                buffer,
                received
            );

            if (written < static_cast<uint32_t>(received)) {
                atomic_add(&dropped_bytes, received - written);
            }
        }

    } while (received == sizeof(buffer));
}

/**
 * @brief Decode and display a complete diagnostic frame.
 *
 * @param buffer Received frame.
 * @param length Frame length in bytes.
 */
static void inspect_message(const char* buffer,
                            size_t length)
{
    messaging::Message message{};

    if (!protocol::decode(buffer, length, message)) {
        printk("Invalid protocol message\n");
        return;
    }

    printk("Decoded message:\n");

    printk("  Request ID: %lu\n",
           static_cast<unsigned long>(message.request_id));

    printk("  Type:       %s\n",
           messaging::to_string(message.type));

    printk("  Result:     %s\n",
           messaging::to_string(message.result));
}

int main()
{
    if (!device_is_ready(uart)) {
        printk("UART device not ready\n");
        return -1;
    }

    const int ret = uart_irq_callback_user_data_set(
        uart, uart_callback, nullptr
    );

    if (ret < 0) {
        printk("UART callback registration failed: %d\n", ret);
        return ret;
    }

    uart_irq_rx_enable(uart);

    printk("UART line reception test ready\n");

    char rx_buffer[RX_BUFFER_SIZE]{};
    size_t rx_length = 0;

    bool discard_line = false;

    while (true) {
        const atomic_val_t dropped =
            atomic_set(&dropped_bytes, 0);

        if (dropped > 0) {
            printk("Diagnostic overflow: %ld bytes lost\n",
                   static_cast<long>(dropped));

            uart_irq_rx_disable(uart);
            return -1;
        }

        uint8_t byte;

        while (ring_buf_get(&rx_ring, &byte, 1) == 1) {

            if (byte == '\n') {
                if (!discard_line && rx_length > 0) {
                    rx_buffer[rx_length] = '\0';

                    printk("Received line: %s\n", rx_buffer);

                    inspect_message(rx_buffer, rx_length);
                }

                rx_length = 0;
                discard_line = false;

                continue;
            }

            if (byte == '\r') {
                continue;
            }

            if (discard_line) {
                continue;
            }

            if (rx_length >= RX_BUFFER_SIZE - 1) {
                printk("Diagnostic line too long\n");

                discard_line = true;
                rx_length = 0;

                continue;
            }

            rx_buffer[rx_length++] = static_cast<char>(byte);
        }

        k_msleep(1);
    }

    return 0;
}