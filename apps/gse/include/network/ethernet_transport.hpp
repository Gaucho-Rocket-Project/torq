#ifndef NETWORK_ETHERNET_TRANSPORT_H
#define NETWORK_ETHERNET_TRANSPORT_H

#include "network/transport.hpp"

#include <zephyr/net/socket.h>

namespace gse::network {

/**
 * @brief Ethernet UDP communication transport for the GSE.
 *
 * Implements the Transport interface using Zephyr's
 * BSD-compatible UDP socket API.
 *
 * Receives MAVLink packets on the configured local UDP
 * port and transmits packets to the ground station's
 * configured IP address and port.
 *
 * @note UDP is connectionless. A successfully initialized
 *       socket does not guarantee Ethernet carrier status
 *       or ground station connectivity.
 *
 * @note Ground station heartbeat monitoring and transport
 *       failover decisions are handled by MavlinkService
 *       and TransportManager.
 */
class EthernetTransport final : public Transport {
public:
    const char* name() const override {
        return "Ethernet/UDP";
    }

    /**
     * @brief Initializes the Ethernet UDP socket.
     *
     * Creates a UDP socket, binds it to the configured
     * local port, and configures the destination address
     * for outgoing MAVLink messages.
     *
     * @retval 0 Socket initialized successfully.
     * @return Negative error code on failure.
     */
    int open() override;
    /**
     * @brief Closes the Ethernet UDP socket.
     *
     * Releases the socket and marks the transport
     * as unavailable.
     */
    void close() override;

    bool ready() const override {
        return socket_fd_ >= 0;
    }

    /**
     * @brief Transmits a UDP packet to the ground station.
     *
     * @param data Pointer to the packet data.
     * @param length Number of bytes to transmit.
     *
     * @retval 0 Datagram successfully submitted for transmission.
     * @return Negative error code on failure.
     *
     * @note UDP does not guarantee packet delivery.
     */
    int send(const uint8_t* data, size_t length) override;
    
    /**
     * @brief Receives an incoming UDP packet.
     *
     * Waits for a UDP datagram on the configured local
     * port and copies its contents into the provided buffer.
     *
     * The implementation accepts packets only from the
     * configured ground station IP address.
     *
     * @param data Buffer for received packet data.
     * @param capacity Maximum buffer capacity in bytes.
     * @param timeout_ms Receive timeout in milliseconds.
     *
     * @return Number of bytes received if positive.
     * @retval 0 No valid packet received before timeout.
     * @return Negative error code on failure.
     */
    int receive(uint8_t* data, size_t capacity, int timeout_ms) override;

private:
    static constexpr uint16_t local_port_ = 14551; //  Local UDP port.
    static constexpr uint16_t ground_port_ = 14550; // Destination UDP port.
    static constexpr const char* ground_ip_ = "192.168.10.1";

    int socket_fd_ = -1; // -1 indicates socket not initialized or been closed.
    sockaddr_in ground_address_{};
};

}  // namespace gse::network

#endif // NETWORK_ETHERNET_TRANSPORT_H