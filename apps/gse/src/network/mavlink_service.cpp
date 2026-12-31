#include "network/mavlink_service.hpp"

#include "bsp.hpp"
#include "daq/link.hpp"
#include "daq/mavlink.hpp"
#include "control/servo.hpp"

#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>
#include <stdint.h>

LOG_MODULE_REGISTER(gse_mavlink, LOG_LEVEL_INF);

namespace gse::network {

namespace {

constexpr uint8_t SYSTEM_ID = 1;
constexpr uint8_t COMPONENT_ID = 1;

constexpr uint8_t GROUND_SYSTEM_ID = 250;
constexpr uint8_t GROUND_COMPONENT_ID = 1;

constexpr int64_t HEARTBEAT_TIMEOUT_MS = 3000;

}  // namespace

bool MavlinkService::sendMessage(const mavlink_message_t& message) {
    Transport* transport = transports_.active();
    if (!transport) {
        return false;
    }
    uint8_t buffer[MAVLINK_MAX_PACKET_LEN];
    const auto length = mavlink_msg_to_send_buffer(buffer, &message);
    return transport->send(buffer, length) == 0;
}


void MavlinkService::sendDaqReply(const gse::daq::ControlReply& reply) {
    static_assert(static_cast<uint8_t>(gse::daq::ControlStage::Completed) == DAQ_CONTROL_STAGE_COMPLETED);
    static_assert(static_cast<uint8_t>(messaging::Command::EJECT_SD) == DAQ_CONTROL_ACTION_EJECT);
    static_assert(static_cast<uint8_t>(messaging::Result::INTERNAL_ERROR) == DAQ_CONTROL_RESULT_INTERNAL_ERROR);
    mavlink_message_t message{};
    mavlink_msg_daq_control_ack_pack(SYSTEM_ID, COMPONENT_ID, &message,
        reply.request_id, GROUND_SYSTEM_ID, GROUND_COMPONENT_ID,
        static_cast<uint8_t>(reply.command), static_cast<uint8_t>(reply.stage),
        static_cast<uint8_t>(reply.result));
    if (!sendMessage(message)) { LOG_WRN("DAQ control reply send failed; retry will replay status"); }
}

void MavlinkService::sendRelayStatus(const gse::relay::Status& status) {
    static_assert(static_cast<unsigned>(gse::control::RelayResult::Failed) == MAV_RESULT_FAILED);
    mavlink_message_t message{};
    mavlink_msg_gse_relay_status_pack(SYSTEM_ID, COMPONENT_ID, &message,
        status.next_token, status.request_token, status.remaining_ms,
        GROUND_SYSTEM_ID, GROUND_COMPONENT_ID,
        static_cast<uint8_t>(status.output), static_cast<uint8_t>(status.result));
    sendMessage(message);
}

void MavlinkService::sendHeartbeat() {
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

    const bool success = sendMessage(message);
    static bool previously_failed = false;
    if (!success && !previously_failed) {
        LOG_WRN("Heartbeat transmission failed");
    }
    previously_failed = !success;
}

void MavlinkService::sendAck(
    uint16_t command,
    MAV_RESULT result,
    uint8_t target_system,
    uint8_t target_component
) {
    mavlink_command_ack_t ack{};

    ack.command = command;
    ack.result = result;
    ack.target_system = target_system;
    ack.target_component = target_component;

    mavlink_message_t message{};

    mavlink_msg_command_ack_encode(
        SYSTEM_ID,
        COMPONENT_ID,
        &message,
        &ack
    );

    if (!sendMessage(message)) {
        LOG_WRN("Command ACK send failed");
    }
}

void MavlinkService::handleCommand(const mavlink_message_t& message) {
    mavlink_command_long_t cmd{};

    mavlink_msg_command_long_decode(
        &message,
        &cmd
    );

    if (cmd.target_system != SYSTEM_ID ||
        (cmd.target_component != COMPONENT_ID && cmd.target_component != 0)) {
        return;
    }

    MAV_RESULT result = MAV_RESULT_UNSUPPORTED;

    if (cmd.command == MAV_CMD_DO_SET_SERVO) {
        uint32_t servo_num, pulse;
        if (!gse::control::decode_servo_request(cmd.param1, cmd.param2, servo_num, pulse)) {
            LOG_WRN("Invalid servo command: require channel 1-%u and integer pulse 500-2500 us", MAX_SERVOS);
            result = MAV_RESULT_DENIED;
        } else {
            const int ret = gse::bsp::servos[servo_num - 1]->setPulseWidth(pulse);
            if (ret == 0) {
                LOG_INF("Servo %u commanded: %u us", static_cast<unsigned>(servo_num), static_cast<unsigned>(pulse));
                result = MAV_RESULT_ACCEPTED;
            } else {
                LOG_ERR("Servo PWM failed: %d", ret);
                result = MAV_RESULT_FAILED;
            }
        }
    }

    sendAck(
        cmd.command,
        result,
        message.sysid,
        message.compid
    );
}

void MavlinkService::handleMessage(const mavlink_message_t& message) {
    switch (message.msgid) {
    case MAVLINK_MSG_ID_HEARTBEAT:
        if (message.sysid == GROUND_SYSTEM_ID &&
            message.compid == GROUND_COMPONENT_ID) {
            last_ground_heartbeat_ms_ = k_uptime_get();
            transport_failure_reported_ = false;
        }
        break;

    case MAVLINK_MSG_ID_GSE_RELAY_CONTROL: {
        if (message.sysid != GROUND_SYSTEM_ID || message.compid != GROUND_COMPONENT_ID) { break; }
        mavlink_gse_relay_control_t command{};
        mavlink_msg_gse_relay_control_decode(&message, &command);
        if (command.target_system != SYSTEM_ID || command.target_component != COMPONENT_ID) { break; }
        sendRelayStatus(gse::relay::request(command.token, command.duration_ms));
        break;
    }

    case MAVLINK_MSG_ID_DAQ_CONTROL: {
        if (message.sysid != GROUND_SYSTEM_ID || message.compid != GROUND_COMPONENT_ID) { break; }
        mavlink_daq_control_t command{};
        mavlink_msg_daq_control_decode(&message, &command);
        if (command.target_system != SYSTEM_ID || command.target_component != COMPONENT_ID) { break; }
        sendDaqReply(gse::daq::request_remote(command.request_id,
            static_cast<messaging::Command>(command.action)));
        break;
    }

    case MAVLINK_MSG_ID_COMMAND_LONG:
        handleCommand(message);
        break;

    default:
        break;
    }
}

void MavlinkService::updateConnectionStatus() {
    const auto now = k_uptime_get();

    const bool connected =
        (last_ground_heartbeat_ms_ >= 0) && (now - last_ground_heartbeat_ms_ < HEARTBEAT_TIMEOUT_MS);

    if (connected == ground_connected_) {
        return;
    }

    ground_connected_ = connected;
    gse::bsp::setYellowLed(connected);

    if (connected) {
        LOG_INF("Ground station connected");
    } else {
        LOG_WRN("Ground station heartbeat timeout");
    }
}

void MavlinkService::checkTransportHealth(int64_t& transport_start_ms) {
    Transport* transport = transports_.active();

    if (transport == nullptr) {
        return;
    }

    const auto now = k_uptime_get();

    const bool heartbeat_missing = last_ground_heartbeat_ms_ < transport_start_ms;
    const bool heartbeat_expired = last_ground_heartbeat_ms_ >= transport_start_ms &&
                                    now - last_ground_heartbeat_ms_ >= HEARTBEAT_TIMEOUT_MS;
    const bool grace_period_elapsed =  now - transport_start_ms >= HEARTBEAT_TIMEOUT_MS;

    if (!grace_period_elapsed || !(heartbeat_missing || heartbeat_expired)) {
        transport_failure_reported_ = false;
        return;
    }

    if (!transport_failure_reported_) {
        if (heartbeat_missing) {
            LOG_WRN("%s: Ground station heartbeat not established", transport->name());
        } else {
            LOG_WRN("%s: Ground station heartbeat lost", transport->name());
        }
        transport_failure_reported_ = true;
    }

    if (failover_attempted_) {
        return;
    }

    failover_attempted_ = true;

    LOG_WRN("Attempting transport failover from %s", transport->name());

    if (transports_.failover()) {
        LOG_INF("Transport failover successful: %s", transports_.active()->name());

        transport_start_ms = now;
        last_ground_heartbeat_ms_ = -1;

        ground_connected_ = false;
        gse::bsp::setYellowLed(false);

        failover_attempted_ = false;
    } else {
        LOG_WRN("Failover unavailable: no backup transport ready");
    }
}

void MavlinkService::run() {
    uint8_t rx_buffer[MAVLINK_MAX_PACKET_LEN];

    mavlink_message_t rx_message{};
    mavlink_status_t rx_status{};

    int64_t last_tx_ms = -1000;
    int64_t transport_start_ms = k_uptime_get();

    for (;;) {
        auto* transport = transports_.active();

        if (!transport) {
            gse::bsp::setYellowLed(false);
            k_sleep(K_MSEC(250));
            continue;
        }

        const int64_t now = k_uptime_get();

        if (now - last_tx_ms >= 1000) {
            sendHeartbeat();
            sendRelayStatus(gse::relay::status());
            last_tx_ms = now;
        }

        gse::daq::ControlReply reply;
        if (gse::daq::take_control_reply(reply)) { sendDaqReply(reply); }

        messaging::Sensors sensors;
        if (gse::daq::take_sensors(sensors)) {
            mavlink_message_t message{};
            gse::daq::pack_sensors(sensors, message);
            const bool sent = sendMessage(message);
            static bool sensor_send_failed = false;
            if (!sent && !sensor_send_failed) { LOG_WRN("DAQ sensor forwarding failed"); }
            sensor_send_failed = !sent;
        }

        messaging::LoadCell load;
        if (gse::daq::take_load_cell(load)) {
            mavlink_message_t message{};
            gse::daq::pack_load_cell(load, message);
            const bool sent = sendMessage(message);
            static bool load_send_failed = false;
            if (!sent && !load_send_failed) { LOG_WRN("DAQ load-cell forwarding failed"); }
            load_send_failed = !sent;
        }

        const int count = transport->receive(
            rx_buffer,
            sizeof(rx_buffer),
            100
        );

        if (count < 0) {
            LOG_WRN(
                "%s receive failed: %d",
                transport->name(),
                count
            );
        }

        if (count > 0) {
            for (int i = 0; i < count; ++i) {
                if (mavlink_parse_char(
                        MAVLINK_COMM_0,
                        rx_buffer[i],
                        &rx_message,
                        &rx_status)) {
                    handleMessage(rx_message);
                }
            }
        }

        updateConnectionStatus();
        checkTransportHealth(transport_start_ms);
    }
}

}  // namespace gse::network
