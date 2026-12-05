#pragma once
#include <cstdint>
#include <cstddef>
#include <mutex>
struct device {};
inline device port_a, port_b, port_c, spi_device;
inline bool device_is_ready(const device*) { return true; }
struct k_mutex { std::mutex value; };
#define K_MUTEX_DEFINE(n) k_mutex n
constexpr int K_FOREVER = -1;
inline int k_mutex_lock(k_mutex* m, int) { m->value.lock(); return 0; }
inline void k_mutex_unlock(k_mutex* m) { m->value.unlock(); }
inline int64_t simulated_us = 0;
inline int64_t k_uptime_get() { return simulated_us / 1000; }
#define K_MSEC(n) ((n)*1000)
inline void k_sleep(int t) { simulated_us += t; }
inline void k_busy_wait(unsigned t) { simulated_us += t; }
constexpr uint32_t GPIO_ACTIVE_LOW=1, GPIO_OUTPUT_ACTIVE=2, GPIO_OUTPUT_HIGH=2,
    GPIO_OUTPUT_INACTIVE=4, GPIO_INPUT=8, GPIO_PULL_UP=16;
struct gpio_dt_spec { const device* port; uint8_t pin; uint32_t dt_flags; };
inline bool gpio_is_ready_dt(const gpio_dt_spec*) { return true; }
int gpio_pin_set(const device*, uint8_t, int);
inline int gpio_pin_set_dt(const gpio_dt_spec* s, int value) {
    return gpio_pin_set(s->port, s->pin, value ^ ((s->dt_flags & GPIO_ACTIVE_LOW) ? 1 : 0));
}
inline int gpio_pin_configure(const device* d, uint8_t pin, int flags) { return gpio_pin_set(d, pin, flags == GPIO_OUTPUT_HIGH); }
inline int gpio_pin_configure_dt(const gpio_dt_spec* s, int flags) {
    return flags & GPIO_INPUT ? 0 : gpio_pin_set_dt(s, flags == GPIO_OUTPUT_ACTIVE);
}
int gpio_pin_get_dt(const gpio_dt_spec*);
constexpr uint32_t SPI_MODE_CPHA=1, SPI_MODE_CPOL=2, SPI_HOLD_ON_CS=4, SPI_LOCK_ON=8;
struct spi_config { uint32_t frequency, operation; uint16_t peripheral; };
struct spi_buf { void* buf; size_t len; };
struct spi_buf_set { const spi_buf* buffers; size_t count; };
int spi_transceive(const device*, const spi_config*, const spi_buf_set*, const spi_buf_set*);
int spi_release(const device*, const spi_config*);
