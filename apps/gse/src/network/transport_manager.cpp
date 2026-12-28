#include "network/transport_manager.hpp"
#include <zephyr/logging/log.h>


#include <errno.h>

LOG_MODULE_REGISTER(tm, LOG_LEVEL_INF);

namespace gse::network {

int TransportManager::initialize(int ethernet_probe_timeout_ms) {
    if (ethernet_probe_timeout_ms < 0) {
        return -EINVAL;
    }

    active_ = nullptr;
    int eth_result = ethernet_.open();
    const int lora_result = lora_.open();

    if (eth_result == 0 && ethernet_probe_timeout_ms > 0) {
        LOG_INF("Attempting Ethernet PING");
        eth_result = ethernet_.probe(ethernet_probe_timeout_ms);
        if (eth_result != 0) {
            LOG_WRN("Ethernet probe failed: %d", eth_result);
        } else {
            LOG_INF("Ethernet PONG received");
        }
    }

    active_ = eth_result == 0 && ethernet_.ready()
        ? static_cast<Transport*>(&ethernet_)
        : lora_result == 0 && lora_.ready()
            ? static_cast<Transport*>(&lora_) : nullptr;

    if (active_) {
        return 0;
    }

    return eth_result != 0 
        ? eth_result : 
        lora_result != 0 
            ? lora_result : -ENODEV;
}

bool TransportManager::failover() {
    if (active_ == &ethernet_ && lora_.ready()) {
        active_ = &lora_;
        return true;
    }
    if (active_ == &lora_ && ethernet_.ready()) {
        active_ = &ethernet_;
        return true;
    }
    return false;
}

}  // namespace gse::network
