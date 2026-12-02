#include "network/lora_transport.hpp"

#include <errno.h>

// STUB

namespace gse::network {

int LoRaTransport::open() {
    return -ENODEV;
}

void LoRaTransport::close() {
}

int LoRaTransport::send(const uint8_t*, size_t) {
    return -ENODEV;
}

int LoRaTransport::receive(uint8_t*, size_t, int) {
    return -ENODEV;
}

}  // namespace gse::network
