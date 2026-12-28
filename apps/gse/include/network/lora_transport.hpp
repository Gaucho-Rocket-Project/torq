#ifndef NETWORK_LORA_TRANSPORT_H
#define NETWORK_LORA_TRANSPORT_H

#include "network/transport.hpp"

namespace gse::network {

// Intentionally unavailable until a real radio driver
// and framing are added.
class LoRaTransport final : public Transport {
public:
    const char* name() const override {
        return "LoRa";
    }

    int open() override;
    void close() override;

    bool ready() const override {
        return false;
    }

    Reachability reachability() const override {
        return Reachability::Unreachable;
    }

    int probe(int timeout_ms = 500) override;

    int send(const uint8_t* data, size_t length) override;
    int receive(uint8_t* data, size_t capacity, int timeout_ms) override;
};

}  // namespace gse::network

#endif // NETWORK_LORA_TRANSPORT_H

