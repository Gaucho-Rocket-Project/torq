#include "network/transport_manager.hpp"

#include <errno.h>

namespace gse::network {

int TransportManager::initialize() {
    const int eth_result = ethernet_.open();
    const int lora_result = lora_.open();

    active_ = ethernet_.ready()
        ? static_cast<Transport*>(&ethernet_)
        : lora_.ready() 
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
