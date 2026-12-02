#include "network/mavlink_service.hpp"

#include "bsp.hpp"
#include "control/gse_controller.hpp"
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

using gse::control::Outcome;
using gse::control::Reason;
using gse::control::Result;

// The controller's enums are sent as the gse.xml enum values.
static_assert(static_cast<int>(gse::control::Mode::Live) == GSE_MODE_LIVE);
static_assert(static_cast<int>(gse::control::Valve::Srv) == GSE_VALVE_SRV);
static_assert(static_cast<int>(gse::control::TestOutput::Ign) == GSE_TEST_OUTPUT_IGN);
static_assert(static_cast<int>(Reason::ManagedServo) == GSE_REJECT_REASON_MANAGED_SERVO);

MAV_RESULT toMavResult(Outcome outcome)
{
    switch (outcome) {
    case Outcome::Accepted: return MAV_RESULT_ACCEPTED;
    case Outcome::Rejected: return MAV_RESULT_TEMPORARILY_REJECTED;
    case Outcome::Denied:   return MAV_RESULT_DENIED;
    case Outcome::Failed:   return MAV_RESULT_FAILED;
    }
    return MAV_RESULT_FAILED;
}

/**
 * COMMAND_LONG parameters are floats: accept whole numbers 0..max only.
 */
bool paramToU32(float value, uint32_t max, uint32_t& out)
{
    if (!(value >= 0.0f) || value > static_cast<float>(max)) {
        return false;                       // also rejects NaN
    }
    const uint32_t whole = static_cast<uint32_t>(value);
    if (static_cast<float>(whole) != value) {
        return false;
    }
    out = whole;
    return true;
}

constexpr Result badParam() { return {Outcome::Denied, Reason::BadParam}; }

/** Run one GSE_CMD_* command on the controller. */
Result runGseCommand(const mavlink_command_long_t& cmd)
{
    auto& ctl = gse::control::controller();
    uint32_t p1 = 0;
    uint32_t p2 = 0;
    uint32_t p3 = 0;
    uint32_t p4 = 0;

    switch (cmd.command) {
    case GSE_CMD_SET_MODE:
        if (!paramToU32(cmd.param1, GSE_MODE_LIVE, p1)) {
            return badParam();
        }
        return ctl.setMode(static_cast<gse::control::Mode>(p1));

    case GSE_CMD_VALVE:
        if (!paramToU32(cmd.param1, GSE_VALVE_SRV, p1) ||
            !paramToU32(cmd.param2, 1, p2) ||
            !paramToU32(cmd.param3, gse::control::Servo::MAX_US, p3)) {
            return badParam();
        }
        return ctl.valve(static_cast<gse::control::Valve>(p1), p2 == 1, p3);

    case GSE_CMD_TEST_PULSE:
        if (!paramToU32(cmd.param1, GSE_TEST_OUTPUT_IGN, p1) ||
            !paramToU32(cmd.param2, UINT16_MAX, p2) ||
            !paramToU32(cmd.param3, gse::control::Servo::MAX_US, p3) ||
            !paramToU32(cmd.param4, gse::control::Servo::MAX_US, p4)) {
            return badParam();
        }
        return ctl.testPulse(static_cast<gse::control::TestOutput>(p1), p2, p3, p4);

    case GSE_CMD_IGN_ARM:
        if (!paramToU32(cmd.param1, gse::control::Igniter::MAX_ARM_MS, p1)) {
            return badParam();
        }
        return ctl.ignArm(p1);

    case GSE_CMD_IGN_FIRE:
        if (!paramToU32(cmd.param1, gse::control::Servo::MAX_US, p1)) {
            return badParam();
        }
        return ctl.ignFire(p1);

    case GSE_CMD_IGN_OFF:
        return ctl.ignOff();

    case GSE_CMD_ALL_OFF:
        return ctl.allOff();

    case GSE_CMD_SAFE:
        return ctl.safe();

    default:
        return {Outcome::Denied, Reason::BadParam};
    }
}

bool isGseCommand(uint16_t command)
{
    return command >= GSE_CMD_SET_MODE && command <= GSE_CMD_SAFE;
}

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
    int32_t reason,
    uint8_t target_system,
    uint8_t target_component
) {
    mavlink_command_ack_t ack{};

    ack.command = command;
    ack.result = result;
    ack.result_param2 = reason;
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
    Reason reason = Reason::None;

    if (isGseCommand(cmd.command)) {
        const Result outcome = runGseCommand(cmd);
        result = toMavResult(outcome.outcome);
        reason = outcome.reason;
        if (!outcome.accepted()) {
            LOG_WRN(
                "Command %u refused: %s",
                static_cast<unsigned int>(cmd.command),
                gse::control::reasonText(outcome.reason)
            );
        }
    } else if (cmd.command == MAV_CMD_DO_SET_SERVO) {
        if (cmd.param1 >= 1.0f && cmd.param1 <= static_cast<float>(MAX_SERVOS)) {

            const uint32_t servo_num = static_cast<uint32_t>(cmd.param1);
            const uint32_t pulse = static_cast<uint32_t>(cmd.param2);
            // FILL/SRV belong to the GSE controller; raw control only in TEST.
            const Result raw = gse::control::controller().checkRawServo(servo_num - 1);

            if (static_cast<float>(pulse) != cmd.param2) {
                result = MAV_RESULT_DENIED;
                reason = Reason::BadParam;
            } else if (!raw.accepted()) {
                LOG_WRN(
                    "Servo %u command refused: %s",
                    static_cast<unsigned int>(servo_num),
                    gse::control::reasonText(raw.reason)
                );
                result = toMavResult(raw.outcome);
                reason = raw.reason;
            } else {
                const int ret = gse::bsp::servos[servo_num - 1]->setPulseWidth(pulse);
                if (ret == 0) {
                    LOG_INF(
                        "Servo %u commanded: %u us",
                        static_cast<unsigned int>(servo_num),
                        static_cast<unsigned int>(pulse)
                    );

                    result = MAV_RESULT_ACCEPTED;
                } else {
                    LOG_ERR("Servo PWM failed: %d", ret);
                    result = MAV_RESULT_FAILED;
                    reason = Reason::HwError;
                }
            }
        } else {
            LOG_WRN("Invalid servo command");
            result = MAV_RESULT_DENIED;
            reason = Reason::BadParam;
        }
    }

    sendAck(
        cmd.command,
        result,
        static_cast<int32_t>(reason),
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
        // Loss of an established link: HCR-5100 failsafe (FILL closed,
        // SRV open to vent, IGN off and disarmed).
        (void)gse::control::controller().safe();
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
            last_tx_ms = now;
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
