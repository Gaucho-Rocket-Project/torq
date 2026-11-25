#ifndef NETWORK_ETHERNET_TRANSPORT_H
#define NETWORK_ETHERNET_TRANSPORT_H

#include "network/transport.hpp"

#include <zephyr/net/socket.h>

namespace gse::network {

class EthernetTransport final : public Transport {
public:
    const char* name() const override {
        return "Ethernet/UDP";
    }

    int open() override;
    void close() override;

    bool ready() const override {
        return socket_fd_ >= 0;
    }

    int send(const uint8_t* data, size_t length) override;
    int receive(uint8_t* data, size_t capacity, int timeout_ms) override;

private:
    static constexpr uint16_t local_port_ = 14551;
    static constexpr uint16_t ground_port_ = 14550;
    static constexpr const char* ground_ip_ = "192.168.10.1";

    int socket_fd_ = -1;
    sockaddr_in ground_address_{};
};

}  // namespace gse::network

#endif // NETWORK_ETHERNET_TRANSPORT_H