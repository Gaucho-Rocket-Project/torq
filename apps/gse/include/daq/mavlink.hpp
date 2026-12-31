#ifndef DAQ_MAVLINK_HPP
#define DAQ_MAVLINK_HPP

#include "sensors.hpp"
#include <gse/mavlink.h>
#include <string.h>

namespace gse::daq {
inline void pack_sensors(const messaging::Sensors& s, mavlink_message_t& message)
{
    mavlink_daq_sensors_t packet{};
    packet.sequence = s.sequence;
    packet.time_boot_ms = s.time_boot_ms;
    packet.temperature_time_ms = s.temperature_time_ms;
    packet.pressure_time_ms = s.pressure_time_ms;
    packet.acceleration_time_ms = s.acceleration_time_ms;
    memcpy(packet.temperature_mc, s.temperature_mc, sizeof(s.temperature_mc));
    memcpy(packet.cold_junction_mc, s.cold_junction_mc, sizeof(s.cold_junction_mc));
    memcpy(packet.pressure_ua, s.pressure_ua, sizeof(s.pressure_ua));
    memcpy(packet.acceleration_mg, s.acceleration_mg, sizeof(s.acceleration_mg));
    memcpy(packet.pressure_raw, s.pressure_raw, sizeof(s.pressure_raw));
    memcpy(packet.acceleration_raw, s.acceleration_raw, sizeof(s.acceleration_raw));
    memcpy(packet.tc_fault, s.tc_fault, sizeof(s.tc_fault));
    packet.tc_enabled_mask = s.tc_enabled_mask;
    packet.tc_valid_mask = s.tc_valid_mask;
    packet.cj_valid_mask = s.cj_valid_mask;
    packet.fault_valid_mask = s.fault_valid_mask;
    packet.pressure_valid_mask = s.pressure_valid_mask;
    packet.acceleration_flags = s.acceleration_flags;
    packet.logging = s.logging;
    mavlink_msg_daq_sensors_encode(1, 1, &message, &packet);
}
inline void pack_load_cell(const messaging::LoadCell& s, mavlink_message_t& message)
{
    mavlink_daq_load_cell_t packet{};
    packet.sequence = s.sequence;
    packet.time_boot_ms = s.time_boot_ms;
    packet.sample_time_ms = s.sample_time_ms;
    packet.raw = s.raw;
    packet.input_uv = s.input_uv;
    packet.force_mn = s.force_mn;
    packet.error = s.error;
    packet.flags = s.flags;
    mavlink_msg_daq_load_cell_encode(1, 1, &message, &packet);
}

}

#endif // DAQ_MAVLINK_HPP