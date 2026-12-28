#ifndef NETWORK_TRANSPORT_H
#define NETWORK_TRANSPORT_H

#include <stddef.h>
#include <stdint.h>

namespace gse::network {

/**
 * @brief Abstract interface for GSE communication transports.
 *
 * Defines a common interface for transmitting and receiving
 * MAVLink data over different physical communication links,
 * including Ethernet and LoRa.
 *
 * Each transport is responsible for its own initialization,
 * resource management, and packet transmission.
 *
 * @note A packet is expected to contain one complete MAVLink
 *       frame. Implementations must preserve packet boundaries.
 *
 * @note Transport readiness indicates that the underlying
 *       transport is initialized and available for communication.
 *       It does not guarantee that the ground station is connected.
 */
class Transport {
public:
    virtual ~Transport() = default;

    virtual const char* name() const = 0;

    virtual int open() = 0;
    virtual void close() = 0;

    /**
     * @brief Result of the most recent peer reachability probe.
     *
     * Represents the observed responsiveness of a remote
     * diagnostic endpoint, independently of local transport
     * initialization.
     *
     * @note Reachability is a diagnostic observation and does
     *       not guarantee continued connectivity.
     */
    enum class Reachability : uint8_t {
        Unknown,   ///< No diagnostic result is available.
        Reachable, ///< A matching diagnostic response was received.
        TimedOut,  ///< No matching response arrived before the deadline.
        Error,      ///< A socket or communication error occurred.
        Unreachable
    };

    virtual bool ready() const = 0;

    // Last observed diagnostic result.
    virtual Reachability reachability() const;

    // Explicit diagnostic operation with configurable timeout.
    virtual int probe(int timeout_ms = 500);

    /**
     * @brief Transmits a packet over the active transport.
     *
     * @param data Pointer to the packet data.
     * @param length Number of bytes to transmit.
     *
     * @retval 0 Packet successfully submitted for transmission.
     * @return Negative error code on failure.
     *
     * @note Successful transmission does not guarantee
     *       reception by the ground station.
     */
    virtual int send(const uint8_t* data, size_t length) = 0;
    
    /**
     * @brief Receives a packet from the transport.
     *
     * Waits for incoming data until a packet is received
     * or the specified timeout expires.
     *
     * @param data Buffer used to store received data.
     * @param capacity Maximum number of bytes the buffer can hold.
     * @param timeout_ms Maximum time to wait, in milliseconds.
     *
     * @return Number of bytes received if positive.
     * @retval 0 No packet received before timeout.
     * @return Negative error code on failure.
     *
     * @warning The caller must provide a buffer large enough
     *          for the expected MAVLink packet.
     */
    virtual int receive(uint8_t* data, size_t capacity, int timeout_ms) = 0;
};

}  // namespace gse::network

#endif // NETWORK_TRANSPORT_H
