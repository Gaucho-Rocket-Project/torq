#ifndef APP_TELEMETRY_H
#define APP_TELEMETRY_H
#include <zephyr/kernel.h>
class UART;
class TelemetryTask {
public:
    TelemetryTask(UART& uart, k_mutex& tx_mutex) : uart_(uart), tx_mutex_(tx_mutex) {}
    int start();
private:
    UART& uart_;
    k_mutex& tx_mutex_;
    k_thread thread_{};
    bool started_ = false;
    static void run(void* owner, void*, void*);
};
#endif
