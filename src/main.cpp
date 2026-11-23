#include <zephyr/kernel.h>
#include <zephyr/net/socket.h>
#include <zephyr/logging/log.h>

#include <gse/mavlink.h>

#include <stdint.h>

LOG_MODULE_REGISTER(gse, LOG_LEVEL_INF);

namespace {

constexpr uint8_t SYSTEM_ID = 1;
constexpr uint8_t COMPONENT_ID = 1;

constexpr const char* GROUND_STATION_IP = "192.168.10.1";
constexpr uint16_t MAVLINK_PORT = 14550;

int openSocket()
{
    int fd = zsock_socket(
        AF_INET,
        SOCK_DGRAM,
        IPPROTO_UDP
    );

    if (fd < 0) {
        LOG_ERR("Failed to create UDP socket");
    }

    return fd;
}

bool sendHeartbeat(int socket_fd)
{
    mavlink_message_t message{};

    mavlink_msg_heartbeat_pack(
        SYSTEM_ID,
        COMPONENT_ID,
        &message,
        MAV_TYPE_GENERIC,
        MAV_AUTOPILOT_INVALID,
        0,
        0,
        MAV_STATE_STANDBY
    );

    uint8_t buffer[MAVLINK_MAX_PACKET_LEN];

    const uint16_t length =
        mavlink_msg_to_send_buffer(
            buffer,
            &message
        );

    sockaddr_in destination{};

    destination.sin_family = AF_INET;
    destination.sin_port = htons(MAVLINK_PORT);

    if (zsock_inet_pton(
            AF_INET,
            GROUND_STATION_IP,
            &destination.sin_addr
        ) != 1) {
        LOG_ERR("Invalid ground station IP");
        return false;
    }

    const int result = zsock_sendto(
        socket_fd,
        buffer,
        length,
        0,
        reinterpret_cast<sockaddr*>(&destination),
        sizeof(destination)
    );

    return result == length;
}

} // namespace

int main()
{
    LOG_INF("GSE firmware starting");
    LOG_INF("C++17 + Zephyr + MAVLink 2");

    int socket_fd = openSocket();

    if (socket_fd < 0) {
        return -1;
    }

    while (true) {
        if (sendHeartbeat(socket_fd)) {
            LOG_INF("MAVLink heartbeat sent");
        } else {
            LOG_WRN("Heartbeat transmission failed");
        }

        k_sleep(K_SECONDS(1));
    }

    return 0;
}
