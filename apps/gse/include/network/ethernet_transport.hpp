#ifndef NETWORK_ETHERNET_TRANSPORT_H
#define NETWORK_ETHERNET_TRANSPORT_H

#include "network/transport.hpp"

#include <zephyr/sys/atomic.h>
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
     * @brief Returns the most recent peer reachability result.
     *
     * Retrieves the cached result of the last completed
     * diagnostic probe without performing network I/O.
     *
     * @return Most recently observed reachability state.
     *
     * @note The result may become stale after a probe completes.
     */
    Reachability reachability() const override {
        return static_cast<Reachability>(
            atomic_get(&reachability_)
        );
    }

    /**
     * @brief Performs a UDP peer reachability diagnostic.
     *
     * Sends a diagnostic PING datagram and waits for a matching
     * PONG response using an independent UDP socket.
     * Retries every 500 milliseconds within the original timeout.
     *
     * Unrelated or malformed responses are ignored until the
     * receive deadline expires.
     *
     * @param timeout_ms Maximum response wait time in milliseconds.
     *                   Defaults to 500 milliseconds.
     *
     * @retval 0 A matching response was received.
     * @retval -ETIMEDOUT No matching response arrived before timeout.
     * @retval -EINVAL The timeout or peer address is invalid.
     * @return Other negative error codes on socket or I/O failure.
     *
     * @warning This method blocks the calling thread while waiting
     *          for a response and must not be called from an ISR.
     *
     * @note Probe invocations should be serialized by the caller.
     * @note This diagnostic does not authenticate the remote peer.
     */
    int probe(int timeout_ms = 500) override;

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

    /// Destination UDP port for isolated connectivity diagnostics.
    static constexpr uint16_t diagnostic_port_ = 14560;
    /// Atomically stored result of the most recent diagnostic probe.
    atomic_t reachability_ = ATOMIC_INIT(static_cast<atomic_val_t>(Reachability::Unknown));

    int socket_fd_ = -1; // -1 indicates socket not initialized or been closed.
    sockaddr_in ground_address_{};

    /**
     * @brief Atomically updates the cached reachability state.
     *
     * @param state Most recent diagnostic reachability result.
     *
     * @note Safe to call concurrently with reachability().
     */
    void set_reachability(Reachability state) {
        atomic_set(
            &reachability_,
            static_cast<atomic_val_t>(state)
        );
    }
};

}  // namespace gse::network

#endif // NETWORK_ETHERNET_TRANSPORT_H
