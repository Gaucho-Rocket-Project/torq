#ifndef NETWORK_TRANSPORT_MANAGER_H
#define NETWORK_TRANSPORT_MANAGER_H

#include "network/ethernet_transport.hpp"
#include "network/lora_transport.hpp"

namespace gse::network {

/**
 * @brief Manages communication transport selection and failover.
 *
 * Initializes the available communication transports and
 * maintains a pointer to the currently selected transport.
 *
 * Ethernet is preferred during initialization. If Ethernet
 * is unavailable, LoRa may be selected as an alternative.
 *
 * The manager supports switching to another available
 * transport when requested by the MAVLink service.
 *
 * @note Transport availability is determined by the
 *       ready() method of each implementation.
 *
 * @note Ground station heartbeat monitoring is handled
 *       separately by MavlinkService.
 */
class TransportManager {
public:
    /**
     * @brief Initializes and selects a communication transport.
     *
     * Attempts to initialize both Ethernet and LoRa, then
     * selects a locally available transport according to
     * the configured transport preference.
     *
     * Optionally performs an Ethernet peer reachability
     * diagnostic during initialization.
     *
     * @param ethernet_probe_timeout_ms Maximum response wait
     *        time in milliseconds for the Ethernet diagnostic.
     *        A value of zero disables the diagnostic.
     *
     * @retval 0 A transport was selected.
     * @retval -EINVAL The diagnostic timeout is negative.
     * @return Negative error code if no transport is available.
     *
     * @note A successful initialization does not guarantee
     *       ground station connectivity.
     *
     * @note When enabled, the Ethernet diagnostic must succeed
     *       for Ethernet to be selected. Otherwise LoRa is tried.
     *
     * @warning Enabling the diagnostic may block the calling
     *          thread while waiting for a response.
     */
    int initialize(int ethernet_probe_timeout_ms = 0);
    
    /**
     * @brief Gets the currently selected transport.
     *
     * @return Pointer to the active transport.
     * @retval nullptr No active transport is available.
     *
     * @warning The returned pointer is owned by TransportManager
     *          and must not be deleted by the caller.
     */
    Transport* active() const {
        return active_;
    }

    /**
     * @brief Attempts to switch to an alternative transport.
     *
     * Checks whether an alternative transport reports ready
     * and selects it if available.
     *
     * @retval true The active transport was changed.
     * @retval false No alternative transport was selected.
     *
     * @note This method does not verify ground station
     *       connectivity on the new transport.
     *
     * @note The caller is responsible for resetting
     *       heartbeat and connection state after failover.
     */
    bool failover();

private:
    /** @brief Ethernet communication transport instance. */
    EthernetTransport ethernet_;
    /** @brief LoRa communication transport instance. */
    LoRaTransport lora_;
    /**
     * @brief Pointer to the currently selected transport.
     *
     * Points to ethernet_, lora_, or nullptr when no
     * transport has been selected.
     */
    Transport* active_ = nullptr;
};

}  // namespace gse::network

#endif // NETWORK_TRANSPORT_MANAGER_H
