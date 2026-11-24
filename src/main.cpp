#include <zephyr/kernel.h>
#include <zephyr/net/socket.h>
#include <zephyr/logging/log.h>

#include <gse/mavlink.h>

#include "bsp.hpp"
#include "control/servo.hpp"

#include <stdint.h>
#include <errno.h>

LOG_MODULE_REGISTER(gse, LOG_LEVEL_INF);

namespace {

constexpr uint8_t SYSTEM_ID = 1;
constexpr uint8_t COMPONENT_ID = 1;

constexpr uint16_t GSE_PORT = 14551;
constexpr uint16_t GROUND_PORT = 14550;

constexpr const char* GROUND_IP = "192.168.10.1";
constexpr uint8_t GROUND_SYSTEM_ID = 250;
constexpr uint8_t GROUND_COMPONENT_ID = 1;

constexpr int64_t HEARTBEAT_TIMEOUT_MS = 3000;

int socket_fd = -1;
sockaddr_in ground_address{};

int64_t last_ground_heartbeat_ms = -1;
bool ground_connected = false;

bool sendMavlink(const mavlink_message_t& msg)
{
    uint8_t buffer[MAVLINK_MAX_PACKET_LEN];
    const uint16_t length = mavlink_msg_to_send_buffer(buffer, &msg);
    const int sent = zsock_sendto(
        socket_fd,
        buffer,
        length,
        0,
        reinterpret_cast<sockaddr*>(&ground_address),
        sizeof(ground_address)
    );
    return sent == length;
}

bool sendHeartbeat()
{
    mavlink_message_t msg{};

    mavlink_msg_heartbeat_pack(
        SYSTEM_ID,
        COMPONENT_ID,
        &msg,
        MAV_TYPE_GENERIC,
        MAV_AUTOPILOT_INVALID,
        0,
        0,
        MAV_STATE_STANDBY
    );

    const bool success = sendMavlink(msg);
    static bool previously_failed = false;
    if (!success && !previously_failed) {
        LOG_WRN("Heartbeat transmission failed");
    }
    previously_failed = !success;

    return success;
}

void sendCommandAck(
    uint16_t command,
    MAV_RESULT result,
    uint8_t target_system,
    uint8_t target_component
)
{
    mavlink_command_ack_t ack{};
    ack.command = command;
    ack.result = result;
    ack.target_system = target_system;
    ack.target_component = target_component;
    mavlink_message_t msg{};
    mavlink_msg_command_ack_encode(
        SYSTEM_ID,
        COMPONENT_ID,
        &msg,
        &ack
    );
    if (!sendMavlink(msg)) {
        LOG_WRN("Failed to send command ACK");
    }
}

void handleCommand(const mavlink_message_t& message)
{
    mavlink_command_long_t cmd{};
    mavlink_msg_command_long_decode(
        &message,
        &cmd
    );
    // Ignore commands not addressed to this GSE.
    if (cmd.target_system != SYSTEM_ID ||
        (cmd.target_component != COMPONENT_ID &&
         cmd.target_component != 0)) {
        return;
    }
    MAV_RESULT result = MAV_RESULT_UNSUPPORTED;
    if (cmd.command == MAV_CMD_DO_SET_SERVO) {
        // Our single servo is output number 1.
        // Only accept finite, whole-us values
        // in the tested pulse range.
        if (cmd.param1 == 1.0f && cmd.param2 >= gse::bsp::servo::MIN_PULSE_US && cmd.param2 <= gse::bsp::servo::MAX_PULSE_US) {
            const uint32_t pulse = static_cast<uint32_t>(cmd.param2);

            if (static_cast<float>(pulse) != cmd.param2) {
                result = MAV_RESULT_DENIED;
            } else {
                const int ret = gse::control::servoController().setPulseUs(pulse);
                if (ret == 0) {
                    LOG_INF("Servo commanded: %u us", (unsigned int)pulse);
                    result = MAV_RESULT_ACCEPTED;
                } else {
                    LOG_ERR("Servo PWM failed: %d", ret);
                    result = MAV_RESULT_FAILED;
                }
            }
        } else {
            LOG_WRN("Invalid servo command");
            result = MAV_RESULT_DENIED;
        }
    }

    sendCommandAck(
        cmd.command,
        result,
        message.sysid,
        message.compid
    );
}

void handleMessage(const mavlink_message_t& message)
{
    switch (message.msgid) {
    case MAVLINK_MSG_ID_HEARTBEAT:
        if (message.sysid == GROUND_SYSTEM_ID &&
            message.compid == GROUND_COMPONENT_ID) {
            last_ground_heartbeat_ms = k_uptime_get();
            if(!ground_connected) {
                LOG_DBG("Ground station connected");
            }
        }
        break;
    case MAVLINK_MSG_ID_COMMAND_LONG:
        handleCommand(message);
        break;

    default:
        break;
    }
}

void updateConnectionStatus()
{
    const int64_t now = k_uptime_get();

    const bool connected = last_ground_heartbeat_ms >= 0 &&
                           (now - last_ground_heartbeat_ms) < HEARTBEAT_TIMEOUT_MS;

    if (connected != ground_connected) {
        ground_connected = connected;

        gse::bsp::setYellowLed(connected);

        if (connected) {
            LOG_INF("Ground station connected");
        } else {
            LOG_WRN("Ground station heartbeat timeout");
        }
    }
}

int initializeNetwork()
{
    socket_fd = zsock_socket(
        AF_INET,
        SOCK_DGRAM,
        IPPROTO_UDP
    );

    if (socket_fd < 0) {
        LOG_ERR("UDP socket creation failed");
        return -1;
    }

    sockaddr_in local{};

    local.sin_family = AF_INET;
    local.sin_port = htons(GSE_PORT);
    local.sin_addr.s_addr = htonl(INADDR_ANY);

    if (zsock_bind(
            socket_fd,
            reinterpret_cast<sockaddr*>(&local),
            sizeof(local)) < 0) {
        LOG_ERR("UDP bind failed");
        zsock_close(socket_fd);
        socket_fd = -1;
        return -1;
    }

    ground_address.sin_family = AF_INET;
    ground_address.sin_port = htons(GROUND_PORT);

    if (zsock_inet_pton(
            AF_INET,
            GROUND_IP,
            &ground_address.sin_addr) != 1) {
        LOG_ERR("Invalid ground station address");
        zsock_close(socket_fd);
        socket_fd = -1;
        return -1;
    }

    LOG_INF("MAVLink UDP listening on port %u", GSE_PORT);

    return 0;
}

void runNetworkLoop()
{
    uint8_t rx_buffer[512];

    mavlink_message_t rx_message{};
    mavlink_status_t rx_status{};

    int64_t last_heartbeat_ms = 0;

    zsock_pollfd pollfd{};
    pollfd.fd = socket_fd;
    pollfd.events = ZSOCK_POLLIN;

    while (true) {

        const int64_t now = k_uptime_get();
        if (now - last_heartbeat_ms >= 1000) {
            sendHeartbeat();
            last_heartbeat_ms = now;
        }

        const int64_t current_time = k_uptime_get();
        const bool ground_connected = last_ground_heartbeat_ms >= 0 && 
                                    (current_time - last_ground_heartbeat_ms) < HEARTBEAT_TIMEOUT_MS;
        gse::bsp::setYellowLed(ground_connected);

        pollfd.revents = 0;

        const int ready = zsock_poll(&pollfd, 1, 100);

        if (ready < 0) {
            LOG_ERR("UDP poll failed: errno=%d", errno);
            k_sleep(K_MSEC(100));
            continue;
        }

        if (ready == 0) {
            updateConnectionStatus();
            continue;
        }

        if (!(pollfd.revents & ZSOCK_POLLIN)) {
            LOG_WRN("Unexpected socket event: 0x%x",
                    static_cast<unsigned int>(pollfd.revents));

            updateConnectionStatus();
            continue;
        }

        sockaddr_in sender{};
        socklen_t sender_len = sizeof(sender);

        const int received = zsock_recvfrom(
            socket_fd,
            rx_buffer,
            sizeof(rx_buffer),
            0,
            reinterpret_cast<sockaddr*>(&sender),
            &sender_len
        );

        if (received <= 0) {
            continue;
        }

        // Restrict this bench test to the Mac's IP.
        if (sender.sin_addr.s_addr !=
            ground_address.sin_addr.s_addr) {
            LOG_WRN("Ignoring unknown UDP sender");
            continue;
        }

        for (int i = 0; i < received; ++i) {
            if (mavlink_parse_char(
                    MAVLINK_COMM_0,
                    rx_buffer[i],
                    &rx_message,
                    &rx_status)) {

                handleMessage(rx_message);
            }
        }
        updateConnectionStatus();
    }
}

} // namespace

int main()
{
    LOG_INF("GSE Firmware Starting");

    int ret = gse::bsp::initialize();
    if (ret != 0) {
        LOG_ERR("BSP initialization failed: %d", ret);
        return ret;
    }

    auto& servo = gse::control::servoController();
    ret = servo.initialize();
    if (ret != 0) {
        LOG_ERR("Servo initialization failed: %d", ret);
        return ret;
    }

    LOG_INF("Servo initialized on PD14 / D10");

    gse::bsp::setGreenLed(true);

    ret = initializeNetwork();

    if (ret != 0) {
        return ret;
    }

    runNetworkLoop();

    return 0;

    return 0;
}
