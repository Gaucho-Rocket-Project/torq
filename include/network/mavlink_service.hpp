#ifndef NETWORK_MAVLINK_SERVICE_H
#define NETWORK_MAVLINK_SERVICE_H

#include "network/transport_manager.hpp"

#include <gse/mavlink.h>
#include <stdint.h>

namespace gse::network {

/**
 * @brief Manages MAVLink communication with the ground station.
 *
 * Handles MAVLink message transmission, reception, heartbeat
 * monitoring, and command processing independently of the
 * underlying communication transport.
 *
 * The service uses TransportManager to select the active
 * communication interface, preferring Ethernet with LoRa
 * as a fallback.
 *
 * @note This class does not own TransportManager. The manager
 *       must remain valid for the lifetime of this service.
 */
class MavlinkService {
public:
    /**
     * @brief Constructs a MAVLink communication service.
     *
     * @param transports Reference to the transport manager.
     */
    explicit MavlinkService(TransportManager& transports) 
        : transports_(transports) {}

    /**
     * @brief Runs the MAVLink communication loop.
     *
     * Periodically transmits heartbeat messages, receives
     * incoming MAVLink packets, processes commands, and
     * monitors the ground station connection.
     *
     * @note This function blocks during normal operation.
     */
    void run();

private:
    /**
     * @brief Transmits the GSE MAVLink heartbeat.
     */
    void sendHeartbeat();

    /**
     * @brief Sends an acknowledgment for a MAVLink command.
     *
     * @param command MAVLink command identifier.
     * @param result Command execution result.
     * @param reason GSE_REJECT_REASON, sent in result_param2 (0 = none).
     * @param target_system System ID of the command sender.
     * @param target_component Component ID of the sender.
     */
    void sendAck(
        uint16_t command,
        MAV_RESULT result,
        int32_t reason,
        uint8_t target_system,
        uint8_t target_component
    );

    /**
     * @brief Processes a received MAVLink message.
     *
     * @param message Decoded MAVLink message.
     */
    void handleMessage(const mavlink_message_t& message);

    /**
     * @brief Validates and executes a COMMAND_LONG message.
     *
     * Sends a COMMAND_ACK containing the execution result.
     *
     * @param message Incoming COMMAND_LONG message.
     */
    void handleCommand(const mavlink_message_t& message);

    /**
     * @brief Updates ground station connection status.
     *
     * Checks whether the most recent ground station
     * heartbeat has expired and updates the status LED.
     * Losing an established connection applies the GSE
     * safe state (GseController::safe()).
     */
    void updateConnectionStatus();

    /**
     * @brief Encodes and transmits a MAVLink message.
     *
     * @param message MAVLink message to transmit.
     * @retval true Message successfully submitted to transport.
     * @retval false Message transmission failed.
     */
    bool sendMessage(const mavlink_message_t& message);

    /**
     * @brief Checks heartbeat health and attempts failover.
     *
     * Detects missing or expired ground station heartbeats.
     * If the timeout has elapsed, attempts to switch to an
     * available backup transport.
     *
     * @param[in,out] transport_start_ms Timestamp indicating
     *        when the current transport was activated.
     *
     * @note Heartbeat failure does not necessarily mean
     *       physical Ethernet carrier loss.
     */
    void checkTransportHealth(int64_t& transport_start_ms);
    
    /** @brief Manager responsible for communication transports. */
    TransportManager& transports_;
    /** @brief Uptime of the last valid ground station heartbeat. */
    int64_t last_ground_heartbeat_ms_ = -1;
    /** @brief Prevents duplicate connection failure logs. */
    bool transport_failure_reported_ = false;
    /** @brief True when the ground station heartbeat is healthy. */
    bool ground_connected_ = false;
    /** @brief Prevents repeated failover attempts per failure. */
    bool failover_attempted_ = false;
};

}  // namespace gse::network

#endif // NETWORK_MAVLINK_SERVICE_H
