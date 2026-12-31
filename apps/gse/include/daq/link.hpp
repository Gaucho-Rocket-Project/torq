#pragma once

#include "demo_protocol.hpp"
#include "sensor_protocol.hpp"
#include "daq/control.hpp"

namespace gse::daq {
int initialize();
ControlReply request_remote(uint32_t id, messaging::Command command);
bool take_control_reply(ControlReply& reply);
// Consume the latest new snapshot, never replaying data older than 3 seconds.
bool take_sensors(messaging::Sensors& sensors);
bool take_load_cell(messaging::LoadCell& sample);
int send(messaging::Command command, uint32_t& request_id);
}
