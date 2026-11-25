#ifndef NETWORK_MAVLINK_SERVICE_H
#define NETWORK_MAVLINK_SERVICE_H

#include "network/transport_manager.hpp"

#include <gse/mavlink.h>
#include <stdint.h>

namespace gse::network {

class MavlinkService {
public:
    explicit MavlinkService(TransportManager& transports) : transports_(transports) {}

    void run();

private:
    void sendHeartbeat();

    void sendAck(
        uint16_t command,
        MAV_RESULT result,
        uint8_t target_system,
        uint8_t target_component
    );

    void handleMessage(const mavlink_message_t& message);
    void handleCommand(const mavlink_message_t& message);
    void updateConnectionStatus();

    bool sendMessage(const mavlink_message_t& message);

    TransportManager& transports_;

    int64_t last_ground_heartbeat_ms_ = -1;
    bool ground_connected_ = false;
};

}  // namespace gse::network

#endif // NETWORK_MAVLINK_SERVICE_H
