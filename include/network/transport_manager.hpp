#ifndef NETWORK_TRANSPORT_MANAGER_H
#define NETWORK_TRANSPORT_MANAGER_H

#include "network/ethernet_transport.hpp"
#include "network/lora_transport.hpp"

namespace gse::network {

class TransportManager {
public:
    int initialize();

    Transport* active() const {
        return active_;
    }

    // Switch only if the alternative reports ready.
    // Returns true if the active transport changed.
    bool failover();

private:
    EthernetTransport ethernet_;
    LoRaTransport lora_;

    Transport* active_ = nullptr;
};

}  // namespace gse::network

#endif // NETWORK_TRANSPORT_MANAGER_H