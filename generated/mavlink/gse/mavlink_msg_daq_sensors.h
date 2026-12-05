#pragma once
// MESSAGE DAQ_SENSORS PACKING

#include <stdint.h>

#define MAVLINK_MSG_ID_DAQ_SENSORS 42001


typedef struct __mavlink_daq_sensors_t {
 uint32_t sequence; /*<  Snapshot counter; wraps at 32 bits.*/
 uint32_t time_boot_ms; /*<  DAQ snapshot uptime in ms.*/
 uint32_t temperature_time_ms; /*<  DAQ uptime when temperatures were acquired.*/
 uint32_t pressure_time_ms; /*<  DAQ uptime when pressure inputs were acquired.*/
 uint32_t acceleration_time_ms; /*<  DAQ uptime when acceleration was acquired.*/
 int32_t temperature_mc[4]; /*<  Thermocouple temperatures in millidegrees Celsius; use tc_valid_mask.*/
 int32_t cold_junction_mc[4]; /*<  Cold-junction temperatures in millidegrees Celsius; use cj_valid_mask.*/
 int32_t pressure_ua[4]; /*<  Pressure input loop currents in microamperes; no pressure calibration is applied.*/
 int32_t acceleration_mg[3]; /*<  Acceleration XYZ in milli-g; use acceleration_flags bit 0.*/
 uint16_t pressure_raw[4]; /*<  Pressure ADC counts, ordered PC0 through PC3.*/
 int16_t acceleration_raw[3]; /*<  Raw acceleration XYZ counts.*/
 uint8_t tc_fault[4]; /*<  MAX31856 fault registers; use fault_valid_mask.*/
 uint8_t tc_enabled_mask; /*<  Enabled thermocouple channels, bits 0 through 3.*/
 uint8_t tc_valid_mask; /*<  Valid thermocouple temperatures, bits 0 through 3.*/
 uint8_t cj_valid_mask; /*<  Valid cold-junction temperatures, bits 0 through 3.*/
 uint8_t fault_valid_mask; /*<  Valid fault registers, bits 0 through 3.*/
 uint8_t pressure_valid_mask; /*<  Valid ADC/current measurements, bits 0 through 3; does not certify sensor connection.*/
 uint8_t acceleration_flags; /*<  Bit 0 valid XYZ; bit 1 FIFO overrun reported for this sample.*/
 uint8_t logging; /*<  1 when SD acquisition workers are active, otherwise 0.*/
} mavlink_daq_sensors_t;

#define MAVLINK_MSG_ID_DAQ_SENSORS_LEN 105
#define MAVLINK_MSG_ID_DAQ_SENSORS_MIN_LEN 105
#define MAVLINK_MSG_ID_42001_LEN 105
#define MAVLINK_MSG_ID_42001_MIN_LEN 105

#define MAVLINK_MSG_ID_DAQ_SENSORS_CRC 103
#define MAVLINK_MSG_ID_42001_CRC 103

#define MAVLINK_MSG_DAQ_SENSORS_FIELD_TEMPERATURE_MC_LEN 4
#define MAVLINK_MSG_DAQ_SENSORS_FIELD_COLD_JUNCTION_MC_LEN 4
#define MAVLINK_MSG_DAQ_SENSORS_FIELD_PRESSURE_UA_LEN 4
#define MAVLINK_MSG_DAQ_SENSORS_FIELD_ACCELERATION_MG_LEN 3
#define MAVLINK_MSG_DAQ_SENSORS_FIELD_PRESSURE_RAW_LEN 4
#define MAVLINK_MSG_DAQ_SENSORS_FIELD_ACCELERATION_RAW_LEN 3
#define MAVLINK_MSG_DAQ_SENSORS_FIELD_TC_FAULT_LEN 4

#if MAVLINK_COMMAND_24BIT
#define MAVLINK_MESSAGE_INFO_DAQ_SENSORS { \
    42001, \
    "DAQ_SENSORS", \
    19, \
    {  { "sequence", NULL, MAVLINK_TYPE_UINT32_T, 0, 0, offsetof(mavlink_daq_sensors_t, sequence) }, \
         { "time_boot_ms", NULL, MAVLINK_TYPE_UINT32_T, 0, 4, offsetof(mavlink_daq_sensors_t, time_boot_ms) }, \
         { "temperature_time_ms", NULL, MAVLINK_TYPE_UINT32_T, 0, 8, offsetof(mavlink_daq_sensors_t, temperature_time_ms) }, \
         { "pressure_time_ms", NULL, MAVLINK_TYPE_UINT32_T, 0, 12, offsetof(mavlink_daq_sensors_t, pressure_time_ms) }, \
         { "acceleration_time_ms", NULL, MAVLINK_TYPE_UINT32_T, 0, 16, offsetof(mavlink_daq_sensors_t, acceleration_time_ms) }, \
         { "temperature_mc", NULL, MAVLINK_TYPE_INT32_T, 4, 20, offsetof(mavlink_daq_sensors_t, temperature_mc) }, \
         { "cold_junction_mc", NULL, MAVLINK_TYPE_INT32_T, 4, 36, offsetof(mavlink_daq_sensors_t, cold_junction_mc) }, \
         { "pressure_ua", NULL, MAVLINK_TYPE_INT32_T, 4, 52, offsetof(mavlink_daq_sensors_t, pressure_ua) }, \
         { "acceleration_mg", NULL, MAVLINK_TYPE_INT32_T, 3, 68, offsetof(mavlink_daq_sensors_t, acceleration_mg) }, \
         { "pressure_raw", NULL, MAVLINK_TYPE_UINT16_T, 4, 80, offsetof(mavlink_daq_sensors_t, pressure_raw) }, \
         { "acceleration_raw", NULL, MAVLINK_TYPE_INT16_T, 3, 88, offsetof(mavlink_daq_sensors_t, acceleration_raw) }, \
         { "tc_fault", NULL, MAVLINK_TYPE_UINT8_T, 4, 94, offsetof(mavlink_daq_sensors_t, tc_fault) }, \
         { "tc_enabled_mask", NULL, MAVLINK_TYPE_UINT8_T, 0, 98, offsetof(mavlink_daq_sensors_t, tc_enabled_mask) }, \
         { "tc_valid_mask", NULL, MAVLINK_TYPE_UINT8_T, 0, 99, offsetof(mavlink_daq_sensors_t, tc_valid_mask) }, \
         { "cj_valid_mask", NULL, MAVLINK_TYPE_UINT8_T, 0, 100, offsetof(mavlink_daq_sensors_t, cj_valid_mask) }, \
         { "fault_valid_mask", NULL, MAVLINK_TYPE_UINT8_T, 0, 101, offsetof(mavlink_daq_sensors_t, fault_valid_mask) }, \
         { "pressure_valid_mask", NULL, MAVLINK_TYPE_UINT8_T, 0, 102, offsetof(mavlink_daq_sensors_t, pressure_valid_mask) }, \
         { "acceleration_flags", NULL, MAVLINK_TYPE_UINT8_T, 0, 103, offsetof(mavlink_daq_sensors_t, acceleration_flags) }, \
         { "logging", NULL, MAVLINK_TYPE_UINT8_T, 0, 104, offsetof(mavlink_daq_sensors_t, logging) }, \
         } \
}
#else
#define MAVLINK_MESSAGE_INFO_DAQ_SENSORS { \
    "DAQ_SENSORS", \
    19, \
    {  { "sequence", NULL, MAVLINK_TYPE_UINT32_T, 0, 0, offsetof(mavlink_daq_sensors_t, sequence) }, \
         { "time_boot_ms", NULL, MAVLINK_TYPE_UINT32_T, 0, 4, offsetof(mavlink_daq_sensors_t, time_boot_ms) }, \
         { "temperature_time_ms", NULL, MAVLINK_TYPE_UINT32_T, 0, 8, offsetof(mavlink_daq_sensors_t, temperature_time_ms) }, \
         { "pressure_time_ms", NULL, MAVLINK_TYPE_UINT32_T, 0, 12, offsetof(mavlink_daq_sensors_t, pressure_time_ms) }, \
         { "acceleration_time_ms", NULL, MAVLINK_TYPE_UINT32_T, 0, 16, offsetof(mavlink_daq_sensors_t, acceleration_time_ms) }, \
         { "temperature_mc", NULL, MAVLINK_TYPE_INT32_T, 4, 20, offsetof(mavlink_daq_sensors_t, temperature_mc) }, \
         { "cold_junction_mc", NULL, MAVLINK_TYPE_INT32_T, 4, 36, offsetof(mavlink_daq_sensors_t, cold_junction_mc) }, \
         { "pressure_ua", NULL, MAVLINK_TYPE_INT32_T, 4, 52, offsetof(mavlink_daq_sensors_t, pressure_ua) }, \
         { "acceleration_mg", NULL, MAVLINK_TYPE_INT32_T, 3, 68, offsetof(mavlink_daq_sensors_t, acceleration_mg) }, \
         { "pressure_raw", NULL, MAVLINK_TYPE_UINT16_T, 4, 80, offsetof(mavlink_daq_sensors_t, pressure_raw) }, \
         { "acceleration_raw", NULL, MAVLINK_TYPE_INT16_T, 3, 88, offsetof(mavlink_daq_sensors_t, acceleration_raw) }, \
         { "tc_fault", NULL, MAVLINK_TYPE_UINT8_T, 4, 94, offsetof(mavlink_daq_sensors_t, tc_fault) }, \
         { "tc_enabled_mask", NULL, MAVLINK_TYPE_UINT8_T, 0, 98, offsetof(mavlink_daq_sensors_t, tc_enabled_mask) }, \
         { "tc_valid_mask", NULL, MAVLINK_TYPE_UINT8_T, 0, 99, offsetof(mavlink_daq_sensors_t, tc_valid_mask) }, \
         { "cj_valid_mask", NULL, MAVLINK_TYPE_UINT8_T, 0, 100, offsetof(mavlink_daq_sensors_t, cj_valid_mask) }, \
         { "fault_valid_mask", NULL, MAVLINK_TYPE_UINT8_T, 0, 101, offsetof(mavlink_daq_sensors_t, fault_valid_mask) }, \
         { "pressure_valid_mask", NULL, MAVLINK_TYPE_UINT8_T, 0, 102, offsetof(mavlink_daq_sensors_t, pressure_valid_mask) }, \
         { "acceleration_flags", NULL, MAVLINK_TYPE_UINT8_T, 0, 103, offsetof(mavlink_daq_sensors_t, acceleration_flags) }, \
         { "logging", NULL, MAVLINK_TYPE_UINT8_T, 0, 104, offsetof(mavlink_daq_sensors_t, logging) }, \
         } \
}
#endif

/**
 * @brief Pack a daq_sensors message
 * @param system_id ID of this system
 * @param component_id ID of this component (e.g. 200 for IMU)
 * @param msg The MAVLink message to compress the data into
 *
 * @param sequence  Snapshot counter; wraps at 32 bits.
 * @param time_boot_ms  DAQ snapshot uptime in ms.
 * @param temperature_time_ms  DAQ uptime when temperatures were acquired.
 * @param pressure_time_ms  DAQ uptime when pressure inputs were acquired.
 * @param acceleration_time_ms  DAQ uptime when acceleration was acquired.
 * @param temperature_mc  Thermocouple temperatures in millidegrees Celsius; use tc_valid_mask.
 * @param cold_junction_mc  Cold-junction temperatures in millidegrees Celsius; use cj_valid_mask.
 * @param pressure_ua  Pressure input loop currents in microamperes; no pressure calibration is applied.
 * @param acceleration_mg  Acceleration XYZ in milli-g; use acceleration_flags bit 0.
 * @param pressure_raw  Pressure ADC counts, ordered PC0 through PC3.
 * @param acceleration_raw  Raw acceleration XYZ counts.
 * @param tc_fault  MAX31856 fault registers; use fault_valid_mask.
 * @param tc_enabled_mask  Enabled thermocouple channels, bits 0 through 3.
 * @param tc_valid_mask  Valid thermocouple temperatures, bits 0 through 3.
 * @param cj_valid_mask  Valid cold-junction temperatures, bits 0 through 3.
 * @param fault_valid_mask  Valid fault registers, bits 0 through 3.
 * @param pressure_valid_mask  Valid ADC/current measurements, bits 0 through 3; does not certify sensor connection.
 * @param acceleration_flags  Bit 0 valid XYZ; bit 1 FIFO overrun reported for this sample.
 * @param logging  1 when SD acquisition workers are active, otherwise 0.
 * @return length of the message in bytes (excluding serial stream start sign)
 */
static inline uint16_t mavlink_msg_daq_sensors_pack(uint8_t system_id, uint8_t component_id, mavlink_message_t* msg,
                               uint32_t sequence, uint32_t time_boot_ms, uint32_t temperature_time_ms, uint32_t pressure_time_ms, uint32_t acceleration_time_ms, const int32_t *temperature_mc, const int32_t *cold_junction_mc, const int32_t *pressure_ua, const int32_t *acceleration_mg, const uint16_t *pressure_raw, const int16_t *acceleration_raw, const uint8_t *tc_fault, uint8_t tc_enabled_mask, uint8_t tc_valid_mask, uint8_t cj_valid_mask, uint8_t fault_valid_mask, uint8_t pressure_valid_mask, uint8_t acceleration_flags, uint8_t logging)
{
#if MAVLINK_NEED_BYTE_SWAP || !MAVLINK_ALIGNED_FIELDS
    char buf[MAVLINK_MSG_ID_DAQ_SENSORS_LEN];
    _mav_put_uint32_t(buf, 0, sequence);
    _mav_put_uint32_t(buf, 4, time_boot_ms);
    _mav_put_uint32_t(buf, 8, temperature_time_ms);
    _mav_put_uint32_t(buf, 12, pressure_time_ms);
    _mav_put_uint32_t(buf, 16, acceleration_time_ms);
    _mav_put_uint8_t(buf, 98, tc_enabled_mask);
    _mav_put_uint8_t(buf, 99, tc_valid_mask);
    _mav_put_uint8_t(buf, 100, cj_valid_mask);
    _mav_put_uint8_t(buf, 101, fault_valid_mask);
    _mav_put_uint8_t(buf, 102, pressure_valid_mask);
    _mav_put_uint8_t(buf, 103, acceleration_flags);
    _mav_put_uint8_t(buf, 104, logging);
    _mav_put_int32_t_array(buf, 20, temperature_mc, 4);
    _mav_put_int32_t_array(buf, 36, cold_junction_mc, 4);
    _mav_put_int32_t_array(buf, 52, pressure_ua, 4);
    _mav_put_int32_t_array(buf, 68, acceleration_mg, 3);
    _mav_put_uint16_t_array(buf, 80, pressure_raw, 4);
    _mav_put_int16_t_array(buf, 88, acceleration_raw, 3);
    _mav_put_uint8_t_array(buf, 94, tc_fault, 4);
        memcpy(_MAV_PAYLOAD_NON_CONST(msg), buf, MAVLINK_MSG_ID_DAQ_SENSORS_LEN);
#else
    mavlink_daq_sensors_t packet;
    packet.sequence = sequence;
    packet.time_boot_ms = time_boot_ms;
    packet.temperature_time_ms = temperature_time_ms;
    packet.pressure_time_ms = pressure_time_ms;
    packet.acceleration_time_ms = acceleration_time_ms;
    packet.tc_enabled_mask = tc_enabled_mask;
    packet.tc_valid_mask = tc_valid_mask;
    packet.cj_valid_mask = cj_valid_mask;
    packet.fault_valid_mask = fault_valid_mask;
    packet.pressure_valid_mask = pressure_valid_mask;
    packet.acceleration_flags = acceleration_flags;
    packet.logging = logging;
    mav_array_memcpy(packet.temperature_mc, temperature_mc, sizeof(int32_t)*4);
    mav_array_memcpy(packet.cold_junction_mc, cold_junction_mc, sizeof(int32_t)*4);
    mav_array_memcpy(packet.pressure_ua, pressure_ua, sizeof(int32_t)*4);
    mav_array_memcpy(packet.acceleration_mg, acceleration_mg, sizeof(int32_t)*3);
    mav_array_memcpy(packet.pressure_raw, pressure_raw, sizeof(uint16_t)*4);
    mav_array_memcpy(packet.acceleration_raw, acceleration_raw, sizeof(int16_t)*3);
    mav_array_memcpy(packet.tc_fault, tc_fault, sizeof(uint8_t)*4);
        memcpy(_MAV_PAYLOAD_NON_CONST(msg), &packet, MAVLINK_MSG_ID_DAQ_SENSORS_LEN);
#endif

    msg->msgid = MAVLINK_MSG_ID_DAQ_SENSORS;
    return mavlink_finalize_message(msg, system_id, component_id, MAVLINK_MSG_ID_DAQ_SENSORS_MIN_LEN, MAVLINK_MSG_ID_DAQ_SENSORS_LEN, MAVLINK_MSG_ID_DAQ_SENSORS_CRC);
}

/**
 * @brief Pack a daq_sensors message
 * @param system_id ID of this system
 * @param component_id ID of this component (e.g. 200 for IMU)
 * @param status MAVLink status structure
 * @param msg The MAVLink message to compress the data into
 *
 * @param sequence  Snapshot counter; wraps at 32 bits.
 * @param time_boot_ms  DAQ snapshot uptime in ms.
 * @param temperature_time_ms  DAQ uptime when temperatures were acquired.
 * @param pressure_time_ms  DAQ uptime when pressure inputs were acquired.
 * @param acceleration_time_ms  DAQ uptime when acceleration was acquired.
 * @param temperature_mc  Thermocouple temperatures in millidegrees Celsius; use tc_valid_mask.
 * @param cold_junction_mc  Cold-junction temperatures in millidegrees Celsius; use cj_valid_mask.
 * @param pressure_ua  Pressure input loop currents in microamperes; no pressure calibration is applied.
 * @param acceleration_mg  Acceleration XYZ in milli-g; use acceleration_flags bit 0.
 * @param pressure_raw  Pressure ADC counts, ordered PC0 through PC3.
 * @param acceleration_raw  Raw acceleration XYZ counts.
 * @param tc_fault  MAX31856 fault registers; use fault_valid_mask.
 * @param tc_enabled_mask  Enabled thermocouple channels, bits 0 through 3.
 * @param tc_valid_mask  Valid thermocouple temperatures, bits 0 through 3.
 * @param cj_valid_mask  Valid cold-junction temperatures, bits 0 through 3.
 * @param fault_valid_mask  Valid fault registers, bits 0 through 3.
 * @param pressure_valid_mask  Valid ADC/current measurements, bits 0 through 3; does not certify sensor connection.
 * @param acceleration_flags  Bit 0 valid XYZ; bit 1 FIFO overrun reported for this sample.
 * @param logging  1 when SD acquisition workers are active, otherwise 0.
 * @return length of the message in bytes (excluding serial stream start sign)
 */
static inline uint16_t mavlink_msg_daq_sensors_pack_status(uint8_t system_id, uint8_t component_id, mavlink_status_t *_status, mavlink_message_t* msg,
                               uint32_t sequence, uint32_t time_boot_ms, uint32_t temperature_time_ms, uint32_t pressure_time_ms, uint32_t acceleration_time_ms, const int32_t *temperature_mc, const int32_t *cold_junction_mc, const int32_t *pressure_ua, const int32_t *acceleration_mg, const uint16_t *pressure_raw, const int16_t *acceleration_raw, const uint8_t *tc_fault, uint8_t tc_enabled_mask, uint8_t tc_valid_mask, uint8_t cj_valid_mask, uint8_t fault_valid_mask, uint8_t pressure_valid_mask, uint8_t acceleration_flags, uint8_t logging)
{
#if MAVLINK_NEED_BYTE_SWAP || !MAVLINK_ALIGNED_FIELDS
    char buf[MAVLINK_MSG_ID_DAQ_SENSORS_LEN];
    _mav_put_uint32_t(buf, 0, sequence);
    _mav_put_uint32_t(buf, 4, time_boot_ms);
    _mav_put_uint32_t(buf, 8, temperature_time_ms);
    _mav_put_uint32_t(buf, 12, pressure_time_ms);
    _mav_put_uint32_t(buf, 16, acceleration_time_ms);
    _mav_put_uint8_t(buf, 98, tc_enabled_mask);
    _mav_put_uint8_t(buf, 99, tc_valid_mask);
    _mav_put_uint8_t(buf, 100, cj_valid_mask);
    _mav_put_uint8_t(buf, 101, fault_valid_mask);
    _mav_put_uint8_t(buf, 102, pressure_valid_mask);
    _mav_put_uint8_t(buf, 103, acceleration_flags);
    _mav_put_uint8_t(buf, 104, logging);
    _mav_put_int32_t_array(buf, 20, temperature_mc, 4);
    _mav_put_int32_t_array(buf, 36, cold_junction_mc, 4);
    _mav_put_int32_t_array(buf, 52, pressure_ua, 4);
    _mav_put_int32_t_array(buf, 68, acceleration_mg, 3);
    _mav_put_uint16_t_array(buf, 80, pressure_raw, 4);
    _mav_put_int16_t_array(buf, 88, acceleration_raw, 3);
    _mav_put_uint8_t_array(buf, 94, tc_fault, 4);
        memcpy(_MAV_PAYLOAD_NON_CONST(msg), buf, MAVLINK_MSG_ID_DAQ_SENSORS_LEN);
#else
    mavlink_daq_sensors_t packet;
    packet.sequence = sequence;
    packet.time_boot_ms = time_boot_ms;
    packet.temperature_time_ms = temperature_time_ms;
    packet.pressure_time_ms = pressure_time_ms;
    packet.acceleration_time_ms = acceleration_time_ms;
    packet.tc_enabled_mask = tc_enabled_mask;
    packet.tc_valid_mask = tc_valid_mask;
    packet.cj_valid_mask = cj_valid_mask;
    packet.fault_valid_mask = fault_valid_mask;
    packet.pressure_valid_mask = pressure_valid_mask;
    packet.acceleration_flags = acceleration_flags;
    packet.logging = logging;
    mav_array_memcpy(packet.temperature_mc, temperature_mc, sizeof(int32_t)*4);
    mav_array_memcpy(packet.cold_junction_mc, cold_junction_mc, sizeof(int32_t)*4);
    mav_array_memcpy(packet.pressure_ua, pressure_ua, sizeof(int32_t)*4);
    mav_array_memcpy(packet.acceleration_mg, acceleration_mg, sizeof(int32_t)*3);
    mav_array_memcpy(packet.pressure_raw, pressure_raw, sizeof(uint16_t)*4);
    mav_array_memcpy(packet.acceleration_raw, acceleration_raw, sizeof(int16_t)*3);
    mav_array_memcpy(packet.tc_fault, tc_fault, sizeof(uint8_t)*4);
        memcpy(_MAV_PAYLOAD_NON_CONST(msg), &packet, MAVLINK_MSG_ID_DAQ_SENSORS_LEN);
#endif

    msg->msgid = MAVLINK_MSG_ID_DAQ_SENSORS;
#if MAVLINK_CRC_EXTRA
    return mavlink_finalize_message_buffer(msg, system_id, component_id, _status, MAVLINK_MSG_ID_DAQ_SENSORS_MIN_LEN, MAVLINK_MSG_ID_DAQ_SENSORS_LEN, MAVLINK_MSG_ID_DAQ_SENSORS_CRC);
#else
    return mavlink_finalize_message_buffer(msg, system_id, component_id, _status, MAVLINK_MSG_ID_DAQ_SENSORS_MIN_LEN, MAVLINK_MSG_ID_DAQ_SENSORS_LEN);
#endif
}

/**
 * @brief Pack a daq_sensors message on a channel
 * @param system_id ID of this system
 * @param component_id ID of this component (e.g. 200 for IMU)
 * @param chan The MAVLink channel this message will be sent over
 * @param msg The MAVLink message to compress the data into
 * @param sequence  Snapshot counter; wraps at 32 bits.
 * @param time_boot_ms  DAQ snapshot uptime in ms.
 * @param temperature_time_ms  DAQ uptime when temperatures were acquired.
 * @param pressure_time_ms  DAQ uptime when pressure inputs were acquired.
 * @param acceleration_time_ms  DAQ uptime when acceleration was acquired.
 * @param temperature_mc  Thermocouple temperatures in millidegrees Celsius; use tc_valid_mask.
 * @param cold_junction_mc  Cold-junction temperatures in millidegrees Celsius; use cj_valid_mask.
 * @param pressure_ua  Pressure input loop currents in microamperes; no pressure calibration is applied.
 * @param acceleration_mg  Acceleration XYZ in milli-g; use acceleration_flags bit 0.
 * @param pressure_raw  Pressure ADC counts, ordered PC0 through PC3.
 * @param acceleration_raw  Raw acceleration XYZ counts.
 * @param tc_fault  MAX31856 fault registers; use fault_valid_mask.
 * @param tc_enabled_mask  Enabled thermocouple channels, bits 0 through 3.
 * @param tc_valid_mask  Valid thermocouple temperatures, bits 0 through 3.
 * @param cj_valid_mask  Valid cold-junction temperatures, bits 0 through 3.
 * @param fault_valid_mask  Valid fault registers, bits 0 through 3.
 * @param pressure_valid_mask  Valid ADC/current measurements, bits 0 through 3; does not certify sensor connection.
 * @param acceleration_flags  Bit 0 valid XYZ; bit 1 FIFO overrun reported for this sample.
 * @param logging  1 when SD acquisition workers are active, otherwise 0.
 * @return length of the message in bytes (excluding serial stream start sign)
 */
static inline uint16_t mavlink_msg_daq_sensors_pack_chan(uint8_t system_id, uint8_t component_id, uint8_t chan,
                               mavlink_message_t* msg,
                                   uint32_t sequence,uint32_t time_boot_ms,uint32_t temperature_time_ms,uint32_t pressure_time_ms,uint32_t acceleration_time_ms,const int32_t *temperature_mc,const int32_t *cold_junction_mc,const int32_t *pressure_ua,const int32_t *acceleration_mg,const uint16_t *pressure_raw,const int16_t *acceleration_raw,const uint8_t *tc_fault,uint8_t tc_enabled_mask,uint8_t tc_valid_mask,uint8_t cj_valid_mask,uint8_t fault_valid_mask,uint8_t pressure_valid_mask,uint8_t acceleration_flags,uint8_t logging)
{
#if MAVLINK_NEED_BYTE_SWAP || !MAVLINK_ALIGNED_FIELDS
    char buf[MAVLINK_MSG_ID_DAQ_SENSORS_LEN];
    _mav_put_uint32_t(buf, 0, sequence);
    _mav_put_uint32_t(buf, 4, time_boot_ms);
    _mav_put_uint32_t(buf, 8, temperature_time_ms);
    _mav_put_uint32_t(buf, 12, pressure_time_ms);
    _mav_put_uint32_t(buf, 16, acceleration_time_ms);
    _mav_put_uint8_t(buf, 98, tc_enabled_mask);
    _mav_put_uint8_t(buf, 99, tc_valid_mask);
    _mav_put_uint8_t(buf, 100, cj_valid_mask);
    _mav_put_uint8_t(buf, 101, fault_valid_mask);
    _mav_put_uint8_t(buf, 102, pressure_valid_mask);
    _mav_put_uint8_t(buf, 103, acceleration_flags);
    _mav_put_uint8_t(buf, 104, logging);
    _mav_put_int32_t_array(buf, 20, temperature_mc, 4);
    _mav_put_int32_t_array(buf, 36, cold_junction_mc, 4);
    _mav_put_int32_t_array(buf, 52, pressure_ua, 4);
    _mav_put_int32_t_array(buf, 68, acceleration_mg, 3);
    _mav_put_uint16_t_array(buf, 80, pressure_raw, 4);
    _mav_put_int16_t_array(buf, 88, acceleration_raw, 3);
    _mav_put_uint8_t_array(buf, 94, tc_fault, 4);
        memcpy(_MAV_PAYLOAD_NON_CONST(msg), buf, MAVLINK_MSG_ID_DAQ_SENSORS_LEN);
#else
    mavlink_daq_sensors_t packet;
    packet.sequence = sequence;
    packet.time_boot_ms = time_boot_ms;
    packet.temperature_time_ms = temperature_time_ms;
    packet.pressure_time_ms = pressure_time_ms;
    packet.acceleration_time_ms = acceleration_time_ms;
    packet.tc_enabled_mask = tc_enabled_mask;
    packet.tc_valid_mask = tc_valid_mask;
    packet.cj_valid_mask = cj_valid_mask;
    packet.fault_valid_mask = fault_valid_mask;
    packet.pressure_valid_mask = pressure_valid_mask;
    packet.acceleration_flags = acceleration_flags;
    packet.logging = logging;
    mav_array_memcpy(packet.temperature_mc, temperature_mc, sizeof(int32_t)*4);
    mav_array_memcpy(packet.cold_junction_mc, cold_junction_mc, sizeof(int32_t)*4);
    mav_array_memcpy(packet.pressure_ua, pressure_ua, sizeof(int32_t)*4);
    mav_array_memcpy(packet.acceleration_mg, acceleration_mg, sizeof(int32_t)*3);
    mav_array_memcpy(packet.pressure_raw, pressure_raw, sizeof(uint16_t)*4);
    mav_array_memcpy(packet.acceleration_raw, acceleration_raw, sizeof(int16_t)*3);
    mav_array_memcpy(packet.tc_fault, tc_fault, sizeof(uint8_t)*4);
        memcpy(_MAV_PAYLOAD_NON_CONST(msg), &packet, MAVLINK_MSG_ID_DAQ_SENSORS_LEN);
#endif

    msg->msgid = MAVLINK_MSG_ID_DAQ_SENSORS;
    return mavlink_finalize_message_chan(msg, system_id, component_id, chan, MAVLINK_MSG_ID_DAQ_SENSORS_MIN_LEN, MAVLINK_MSG_ID_DAQ_SENSORS_LEN, MAVLINK_MSG_ID_DAQ_SENSORS_CRC);
}

/**
 * @brief Encode a daq_sensors struct
 *
 * @param system_id ID of this system
 * @param component_id ID of this component (e.g. 200 for IMU)
 * @param msg The MAVLink message to compress the data into
 * @param daq_sensors C-struct to read the message contents from
 */
static inline uint16_t mavlink_msg_daq_sensors_encode(uint8_t system_id, uint8_t component_id, mavlink_message_t* msg, const mavlink_daq_sensors_t* daq_sensors)
{
    return mavlink_msg_daq_sensors_pack(system_id, component_id, msg, daq_sensors->sequence, daq_sensors->time_boot_ms, daq_sensors->temperature_time_ms, daq_sensors->pressure_time_ms, daq_sensors->acceleration_time_ms, daq_sensors->temperature_mc, daq_sensors->cold_junction_mc, daq_sensors->pressure_ua, daq_sensors->acceleration_mg, daq_sensors->pressure_raw, daq_sensors->acceleration_raw, daq_sensors->tc_fault, daq_sensors->tc_enabled_mask, daq_sensors->tc_valid_mask, daq_sensors->cj_valid_mask, daq_sensors->fault_valid_mask, daq_sensors->pressure_valid_mask, daq_sensors->acceleration_flags, daq_sensors->logging);
}

/**
 * @brief Encode a daq_sensors struct on a channel
 *
 * @param system_id ID of this system
 * @param component_id ID of this component (e.g. 200 for IMU)
 * @param chan The MAVLink channel this message will be sent over
 * @param msg The MAVLink message to compress the data into
 * @param daq_sensors C-struct to read the message contents from
 */
static inline uint16_t mavlink_msg_daq_sensors_encode_chan(uint8_t system_id, uint8_t component_id, uint8_t chan, mavlink_message_t* msg, const mavlink_daq_sensors_t* daq_sensors)
{
    return mavlink_msg_daq_sensors_pack_chan(system_id, component_id, chan, msg, daq_sensors->sequence, daq_sensors->time_boot_ms, daq_sensors->temperature_time_ms, daq_sensors->pressure_time_ms, daq_sensors->acceleration_time_ms, daq_sensors->temperature_mc, daq_sensors->cold_junction_mc, daq_sensors->pressure_ua, daq_sensors->acceleration_mg, daq_sensors->pressure_raw, daq_sensors->acceleration_raw, daq_sensors->tc_fault, daq_sensors->tc_enabled_mask, daq_sensors->tc_valid_mask, daq_sensors->cj_valid_mask, daq_sensors->fault_valid_mask, daq_sensors->pressure_valid_mask, daq_sensors->acceleration_flags, daq_sensors->logging);
}

/**
 * @brief Encode a daq_sensors struct with provided status structure
 *
 * @param system_id ID of this system
 * @param component_id ID of this component (e.g. 200 for IMU)
 * @param status MAVLink status structure
 * @param msg The MAVLink message to compress the data into
 * @param daq_sensors C-struct to read the message contents from
 */
static inline uint16_t mavlink_msg_daq_sensors_encode_status(uint8_t system_id, uint8_t component_id, mavlink_status_t* _status, mavlink_message_t* msg, const mavlink_daq_sensors_t* daq_sensors)
{
    return mavlink_msg_daq_sensors_pack_status(system_id, component_id, _status, msg,  daq_sensors->sequence, daq_sensors->time_boot_ms, daq_sensors->temperature_time_ms, daq_sensors->pressure_time_ms, daq_sensors->acceleration_time_ms, daq_sensors->temperature_mc, daq_sensors->cold_junction_mc, daq_sensors->pressure_ua, daq_sensors->acceleration_mg, daq_sensors->pressure_raw, daq_sensors->acceleration_raw, daq_sensors->tc_fault, daq_sensors->tc_enabled_mask, daq_sensors->tc_valid_mask, daq_sensors->cj_valid_mask, daq_sensors->fault_valid_mask, daq_sensors->pressure_valid_mask, daq_sensors->acceleration_flags, daq_sensors->logging);
}

/**
 * @brief Send a daq_sensors message
 * @param chan MAVLink channel to send the message
 *
 * @param sequence  Snapshot counter; wraps at 32 bits.
 * @param time_boot_ms  DAQ snapshot uptime in ms.
 * @param temperature_time_ms  DAQ uptime when temperatures were acquired.
 * @param pressure_time_ms  DAQ uptime when pressure inputs were acquired.
 * @param acceleration_time_ms  DAQ uptime when acceleration was acquired.
 * @param temperature_mc  Thermocouple temperatures in millidegrees Celsius; use tc_valid_mask.
 * @param cold_junction_mc  Cold-junction temperatures in millidegrees Celsius; use cj_valid_mask.
 * @param pressure_ua  Pressure input loop currents in microamperes; no pressure calibration is applied.
 * @param acceleration_mg  Acceleration XYZ in milli-g; use acceleration_flags bit 0.
 * @param pressure_raw  Pressure ADC counts, ordered PC0 through PC3.
 * @param acceleration_raw  Raw acceleration XYZ counts.
 * @param tc_fault  MAX31856 fault registers; use fault_valid_mask.
 * @param tc_enabled_mask  Enabled thermocouple channels, bits 0 through 3.
 * @param tc_valid_mask  Valid thermocouple temperatures, bits 0 through 3.
 * @param cj_valid_mask  Valid cold-junction temperatures, bits 0 through 3.
 * @param fault_valid_mask  Valid fault registers, bits 0 through 3.
 * @param pressure_valid_mask  Valid ADC/current measurements, bits 0 through 3; does not certify sensor connection.
 * @param acceleration_flags  Bit 0 valid XYZ; bit 1 FIFO overrun reported for this sample.
 * @param logging  1 when SD acquisition workers are active, otherwise 0.
 */
#ifdef MAVLINK_USE_CONVENIENCE_FUNCTIONS

static inline void mavlink_msg_daq_sensors_send(mavlink_channel_t chan, uint32_t sequence, uint32_t time_boot_ms, uint32_t temperature_time_ms, uint32_t pressure_time_ms, uint32_t acceleration_time_ms, const int32_t *temperature_mc, const int32_t *cold_junction_mc, const int32_t *pressure_ua, const int32_t *acceleration_mg, const uint16_t *pressure_raw, const int16_t *acceleration_raw, const uint8_t *tc_fault, uint8_t tc_enabled_mask, uint8_t tc_valid_mask, uint8_t cj_valid_mask, uint8_t fault_valid_mask, uint8_t pressure_valid_mask, uint8_t acceleration_flags, uint8_t logging)
{
#if MAVLINK_NEED_BYTE_SWAP || !MAVLINK_ALIGNED_FIELDS
    char buf[MAVLINK_MSG_ID_DAQ_SENSORS_LEN];
    _mav_put_uint32_t(buf, 0, sequence);
    _mav_put_uint32_t(buf, 4, time_boot_ms);
    _mav_put_uint32_t(buf, 8, temperature_time_ms);
    _mav_put_uint32_t(buf, 12, pressure_time_ms);
    _mav_put_uint32_t(buf, 16, acceleration_time_ms);
    _mav_put_uint8_t(buf, 98, tc_enabled_mask);
    _mav_put_uint8_t(buf, 99, tc_valid_mask);
    _mav_put_uint8_t(buf, 100, cj_valid_mask);
    _mav_put_uint8_t(buf, 101, fault_valid_mask);
    _mav_put_uint8_t(buf, 102, pressure_valid_mask);
    _mav_put_uint8_t(buf, 103, acceleration_flags);
    _mav_put_uint8_t(buf, 104, logging);
    _mav_put_int32_t_array(buf, 20, temperature_mc, 4);
    _mav_put_int32_t_array(buf, 36, cold_junction_mc, 4);
    _mav_put_int32_t_array(buf, 52, pressure_ua, 4);
    _mav_put_int32_t_array(buf, 68, acceleration_mg, 3);
    _mav_put_uint16_t_array(buf, 80, pressure_raw, 4);
    _mav_put_int16_t_array(buf, 88, acceleration_raw, 3);
    _mav_put_uint8_t_array(buf, 94, tc_fault, 4);
    _mav_finalize_message_chan_send(chan, MAVLINK_MSG_ID_DAQ_SENSORS, buf, MAVLINK_MSG_ID_DAQ_SENSORS_MIN_LEN, MAVLINK_MSG_ID_DAQ_SENSORS_LEN, MAVLINK_MSG_ID_DAQ_SENSORS_CRC);
#else
    mavlink_daq_sensors_t packet;
    packet.sequence = sequence;
    packet.time_boot_ms = time_boot_ms;
    packet.temperature_time_ms = temperature_time_ms;
    packet.pressure_time_ms = pressure_time_ms;
    packet.acceleration_time_ms = acceleration_time_ms;
    packet.tc_enabled_mask = tc_enabled_mask;
    packet.tc_valid_mask = tc_valid_mask;
    packet.cj_valid_mask = cj_valid_mask;
    packet.fault_valid_mask = fault_valid_mask;
    packet.pressure_valid_mask = pressure_valid_mask;
    packet.acceleration_flags = acceleration_flags;
    packet.logging = logging;
    mav_array_memcpy(packet.temperature_mc, temperature_mc, sizeof(int32_t)*4);
    mav_array_memcpy(packet.cold_junction_mc, cold_junction_mc, sizeof(int32_t)*4);
    mav_array_memcpy(packet.pressure_ua, pressure_ua, sizeof(int32_t)*4);
    mav_array_memcpy(packet.acceleration_mg, acceleration_mg, sizeof(int32_t)*3);
    mav_array_memcpy(packet.pressure_raw, pressure_raw, sizeof(uint16_t)*4);
    mav_array_memcpy(packet.acceleration_raw, acceleration_raw, sizeof(int16_t)*3);
    mav_array_memcpy(packet.tc_fault, tc_fault, sizeof(uint8_t)*4);
    _mav_finalize_message_chan_send(chan, MAVLINK_MSG_ID_DAQ_SENSORS, (const char *)&packet, MAVLINK_MSG_ID_DAQ_SENSORS_MIN_LEN, MAVLINK_MSG_ID_DAQ_SENSORS_LEN, MAVLINK_MSG_ID_DAQ_SENSORS_CRC);
#endif
}

/**
 * @brief Send a daq_sensors message
 * @param chan MAVLink channel to send the message
 * @param struct The MAVLink struct to serialize
 */
static inline void mavlink_msg_daq_sensors_send_struct(mavlink_channel_t chan, const mavlink_daq_sensors_t* daq_sensors)
{
#if MAVLINK_NEED_BYTE_SWAP || !MAVLINK_ALIGNED_FIELDS
    mavlink_msg_daq_sensors_send(chan, daq_sensors->sequence, daq_sensors->time_boot_ms, daq_sensors->temperature_time_ms, daq_sensors->pressure_time_ms, daq_sensors->acceleration_time_ms, daq_sensors->temperature_mc, daq_sensors->cold_junction_mc, daq_sensors->pressure_ua, daq_sensors->acceleration_mg, daq_sensors->pressure_raw, daq_sensors->acceleration_raw, daq_sensors->tc_fault, daq_sensors->tc_enabled_mask, daq_sensors->tc_valid_mask, daq_sensors->cj_valid_mask, daq_sensors->fault_valid_mask, daq_sensors->pressure_valid_mask, daq_sensors->acceleration_flags, daq_sensors->logging);
#else
    _mav_finalize_message_chan_send(chan, MAVLINK_MSG_ID_DAQ_SENSORS, (const char *)daq_sensors, MAVLINK_MSG_ID_DAQ_SENSORS_MIN_LEN, MAVLINK_MSG_ID_DAQ_SENSORS_LEN, MAVLINK_MSG_ID_DAQ_SENSORS_CRC);
#endif
}

#if MAVLINK_MSG_ID_DAQ_SENSORS_LEN <= MAVLINK_MAX_PAYLOAD_LEN
/*
  This variant of _send() can be used to save stack space by reusing
  memory from the receive buffer.  The caller provides a
  mavlink_message_t which is the size of a full mavlink message. This
  is usually the receive buffer for the channel, and allows a reply to an
  incoming message with minimum stack space usage.
 */
static inline void mavlink_msg_daq_sensors_send_buf(mavlink_message_t *msgbuf, mavlink_channel_t chan,  uint32_t sequence, uint32_t time_boot_ms, uint32_t temperature_time_ms, uint32_t pressure_time_ms, uint32_t acceleration_time_ms, const int32_t *temperature_mc, const int32_t *cold_junction_mc, const int32_t *pressure_ua, const int32_t *acceleration_mg, const uint16_t *pressure_raw, const int16_t *acceleration_raw, const uint8_t *tc_fault, uint8_t tc_enabled_mask, uint8_t tc_valid_mask, uint8_t cj_valid_mask, uint8_t fault_valid_mask, uint8_t pressure_valid_mask, uint8_t acceleration_flags, uint8_t logging)
{
#if MAVLINK_NEED_BYTE_SWAP || !MAVLINK_ALIGNED_FIELDS
    char *buf = (char *)msgbuf;
    _mav_put_uint32_t(buf, 0, sequence);
    _mav_put_uint32_t(buf, 4, time_boot_ms);
    _mav_put_uint32_t(buf, 8, temperature_time_ms);
    _mav_put_uint32_t(buf, 12, pressure_time_ms);
    _mav_put_uint32_t(buf, 16, acceleration_time_ms);
    _mav_put_uint8_t(buf, 98, tc_enabled_mask);
    _mav_put_uint8_t(buf, 99, tc_valid_mask);
    _mav_put_uint8_t(buf, 100, cj_valid_mask);
    _mav_put_uint8_t(buf, 101, fault_valid_mask);
    _mav_put_uint8_t(buf, 102, pressure_valid_mask);
    _mav_put_uint8_t(buf, 103, acceleration_flags);
    _mav_put_uint8_t(buf, 104, logging);
    _mav_put_int32_t_array(buf, 20, temperature_mc, 4);
    _mav_put_int32_t_array(buf, 36, cold_junction_mc, 4);
    _mav_put_int32_t_array(buf, 52, pressure_ua, 4);
    _mav_put_int32_t_array(buf, 68, acceleration_mg, 3);
    _mav_put_uint16_t_array(buf, 80, pressure_raw, 4);
    _mav_put_int16_t_array(buf, 88, acceleration_raw, 3);
    _mav_put_uint8_t_array(buf, 94, tc_fault, 4);
    _mav_finalize_message_chan_send(chan, MAVLINK_MSG_ID_DAQ_SENSORS, buf, MAVLINK_MSG_ID_DAQ_SENSORS_MIN_LEN, MAVLINK_MSG_ID_DAQ_SENSORS_LEN, MAVLINK_MSG_ID_DAQ_SENSORS_CRC);
#else
    mavlink_daq_sensors_t *packet = (mavlink_daq_sensors_t *)msgbuf;
    packet->sequence = sequence;
    packet->time_boot_ms = time_boot_ms;
    packet->temperature_time_ms = temperature_time_ms;
    packet->pressure_time_ms = pressure_time_ms;
    packet->acceleration_time_ms = acceleration_time_ms;
    packet->tc_enabled_mask = tc_enabled_mask;
    packet->tc_valid_mask = tc_valid_mask;
    packet->cj_valid_mask = cj_valid_mask;
    packet->fault_valid_mask = fault_valid_mask;
    packet->pressure_valid_mask = pressure_valid_mask;
    packet->acceleration_flags = acceleration_flags;
    packet->logging = logging;
    mav_array_memcpy(packet->temperature_mc, temperature_mc, sizeof(int32_t)*4);
    mav_array_memcpy(packet->cold_junction_mc, cold_junction_mc, sizeof(int32_t)*4);
    mav_array_memcpy(packet->pressure_ua, pressure_ua, sizeof(int32_t)*4);
    mav_array_memcpy(packet->acceleration_mg, acceleration_mg, sizeof(int32_t)*3);
    mav_array_memcpy(packet->pressure_raw, pressure_raw, sizeof(uint16_t)*4);
    mav_array_memcpy(packet->acceleration_raw, acceleration_raw, sizeof(int16_t)*3);
    mav_array_memcpy(packet->tc_fault, tc_fault, sizeof(uint8_t)*4);
    _mav_finalize_message_chan_send(chan, MAVLINK_MSG_ID_DAQ_SENSORS, (const char *)packet, MAVLINK_MSG_ID_DAQ_SENSORS_MIN_LEN, MAVLINK_MSG_ID_DAQ_SENSORS_LEN, MAVLINK_MSG_ID_DAQ_SENSORS_CRC);
#endif
}
#endif

#endif

// MESSAGE DAQ_SENSORS UNPACKING


/**
 * @brief Get field sequence from daq_sensors message
 *
 * @return  Snapshot counter; wraps at 32 bits.
 */
static inline uint32_t mavlink_msg_daq_sensors_get_sequence(const mavlink_message_t* msg)
{
    return _MAV_RETURN_uint32_t(msg,  0);
}

/**
 * @brief Get field time_boot_ms from daq_sensors message
 *
 * @return  DAQ snapshot uptime in ms.
 */
static inline uint32_t mavlink_msg_daq_sensors_get_time_boot_ms(const mavlink_message_t* msg)
{
    return _MAV_RETURN_uint32_t(msg,  4);
}

/**
 * @brief Get field temperature_time_ms from daq_sensors message
 *
 * @return  DAQ uptime when temperatures were acquired.
 */
static inline uint32_t mavlink_msg_daq_sensors_get_temperature_time_ms(const mavlink_message_t* msg)
{
    return _MAV_RETURN_uint32_t(msg,  8);
}

/**
 * @brief Get field pressure_time_ms from daq_sensors message
 *
 * @return  DAQ uptime when pressure inputs were acquired.
 */
static inline uint32_t mavlink_msg_daq_sensors_get_pressure_time_ms(const mavlink_message_t* msg)
{
    return _MAV_RETURN_uint32_t(msg,  12);
}

/**
 * @brief Get field acceleration_time_ms from daq_sensors message
 *
 * @return  DAQ uptime when acceleration was acquired.
 */
static inline uint32_t mavlink_msg_daq_sensors_get_acceleration_time_ms(const mavlink_message_t* msg)
{
    return _MAV_RETURN_uint32_t(msg,  16);
}

/**
 * @brief Get field temperature_mc from daq_sensors message
 *
 * @return  Thermocouple temperatures in millidegrees Celsius; use tc_valid_mask.
 */
static inline uint16_t mavlink_msg_daq_sensors_get_temperature_mc(const mavlink_message_t* msg, int32_t *temperature_mc)
{
    return _MAV_RETURN_int32_t_array(msg, temperature_mc, 4,  20);
}

/**
 * @brief Get field cold_junction_mc from daq_sensors message
 *
 * @return  Cold-junction temperatures in millidegrees Celsius; use cj_valid_mask.
 */
static inline uint16_t mavlink_msg_daq_sensors_get_cold_junction_mc(const mavlink_message_t* msg, int32_t *cold_junction_mc)
{
    return _MAV_RETURN_int32_t_array(msg, cold_junction_mc, 4,  36);
}

/**
 * @brief Get field pressure_ua from daq_sensors message
 *
 * @return  Pressure input loop currents in microamperes; no pressure calibration is applied.
 */
static inline uint16_t mavlink_msg_daq_sensors_get_pressure_ua(const mavlink_message_t* msg, int32_t *pressure_ua)
{
    return _MAV_RETURN_int32_t_array(msg, pressure_ua, 4,  52);
}

/**
 * @brief Get field acceleration_mg from daq_sensors message
 *
 * @return  Acceleration XYZ in milli-g; use acceleration_flags bit 0.
 */
static inline uint16_t mavlink_msg_daq_sensors_get_acceleration_mg(const mavlink_message_t* msg, int32_t *acceleration_mg)
{
    return _MAV_RETURN_int32_t_array(msg, acceleration_mg, 3,  68);
}

/**
 * @brief Get field pressure_raw from daq_sensors message
 *
 * @return  Pressure ADC counts, ordered PC0 through PC3.
 */
static inline uint16_t mavlink_msg_daq_sensors_get_pressure_raw(const mavlink_message_t* msg, uint16_t *pressure_raw)
{
    return _MAV_RETURN_uint16_t_array(msg, pressure_raw, 4,  80);
}

/**
 * @brief Get field acceleration_raw from daq_sensors message
 *
 * @return  Raw acceleration XYZ counts.
 */
static inline uint16_t mavlink_msg_daq_sensors_get_acceleration_raw(const mavlink_message_t* msg, int16_t *acceleration_raw)
{
    return _MAV_RETURN_int16_t_array(msg, acceleration_raw, 3,  88);
}

/**
 * @brief Get field tc_fault from daq_sensors message
 *
 * @return  MAX31856 fault registers; use fault_valid_mask.
 */
static inline uint16_t mavlink_msg_daq_sensors_get_tc_fault(const mavlink_message_t* msg, uint8_t *tc_fault)
{
    return _MAV_RETURN_uint8_t_array(msg, tc_fault, 4,  94);
}

/**
 * @brief Get field tc_enabled_mask from daq_sensors message
 *
 * @return  Enabled thermocouple channels, bits 0 through 3.
 */
static inline uint8_t mavlink_msg_daq_sensors_get_tc_enabled_mask(const mavlink_message_t* msg)
{
    return _MAV_RETURN_uint8_t(msg,  98);
}

/**
 * @brief Get field tc_valid_mask from daq_sensors message
 *
 * @return  Valid thermocouple temperatures, bits 0 through 3.
 */
static inline uint8_t mavlink_msg_daq_sensors_get_tc_valid_mask(const mavlink_message_t* msg)
{
    return _MAV_RETURN_uint8_t(msg,  99);
}

/**
 * @brief Get field cj_valid_mask from daq_sensors message
 *
 * @return  Valid cold-junction temperatures, bits 0 through 3.
 */
static inline uint8_t mavlink_msg_daq_sensors_get_cj_valid_mask(const mavlink_message_t* msg)
{
    return _MAV_RETURN_uint8_t(msg,  100);
}

/**
 * @brief Get field fault_valid_mask from daq_sensors message
 *
 * @return  Valid fault registers, bits 0 through 3.
 */
static inline uint8_t mavlink_msg_daq_sensors_get_fault_valid_mask(const mavlink_message_t* msg)
{
    return _MAV_RETURN_uint8_t(msg,  101);
}

/**
 * @brief Get field pressure_valid_mask from daq_sensors message
 *
 * @return  Valid ADC/current measurements, bits 0 through 3; does not certify sensor connection.
 */
static inline uint8_t mavlink_msg_daq_sensors_get_pressure_valid_mask(const mavlink_message_t* msg)
{
    return _MAV_RETURN_uint8_t(msg,  102);
}

/**
 * @brief Get field acceleration_flags from daq_sensors message
 *
 * @return  Bit 0 valid XYZ; bit 1 FIFO overrun reported for this sample.
 */
static inline uint8_t mavlink_msg_daq_sensors_get_acceleration_flags(const mavlink_message_t* msg)
{
    return _MAV_RETURN_uint8_t(msg,  103);
}

/**
 * @brief Get field logging from daq_sensors message
 *
 * @return  1 when SD acquisition workers are active, otherwise 0.
 */
static inline uint8_t mavlink_msg_daq_sensors_get_logging(const mavlink_message_t* msg)
{
    return _MAV_RETURN_uint8_t(msg,  104);
}

/**
 * @brief Decode a daq_sensors message into a struct
 *
 * @param msg The message to decode
 * @param daq_sensors C-struct to decode the message contents into
 */
static inline void mavlink_msg_daq_sensors_decode(const mavlink_message_t* msg, mavlink_daq_sensors_t* daq_sensors)
{
#if MAVLINK_NEED_BYTE_SWAP || !MAVLINK_ALIGNED_FIELDS
    daq_sensors->sequence = mavlink_msg_daq_sensors_get_sequence(msg);
    daq_sensors->time_boot_ms = mavlink_msg_daq_sensors_get_time_boot_ms(msg);
    daq_sensors->temperature_time_ms = mavlink_msg_daq_sensors_get_temperature_time_ms(msg);
    daq_sensors->pressure_time_ms = mavlink_msg_daq_sensors_get_pressure_time_ms(msg);
    daq_sensors->acceleration_time_ms = mavlink_msg_daq_sensors_get_acceleration_time_ms(msg);
    mavlink_msg_daq_sensors_get_temperature_mc(msg, daq_sensors->temperature_mc);
    mavlink_msg_daq_sensors_get_cold_junction_mc(msg, daq_sensors->cold_junction_mc);
    mavlink_msg_daq_sensors_get_pressure_ua(msg, daq_sensors->pressure_ua);
    mavlink_msg_daq_sensors_get_acceleration_mg(msg, daq_sensors->acceleration_mg);
    mavlink_msg_daq_sensors_get_pressure_raw(msg, daq_sensors->pressure_raw);
    mavlink_msg_daq_sensors_get_acceleration_raw(msg, daq_sensors->acceleration_raw);
    mavlink_msg_daq_sensors_get_tc_fault(msg, daq_sensors->tc_fault);
    daq_sensors->tc_enabled_mask = mavlink_msg_daq_sensors_get_tc_enabled_mask(msg);
    daq_sensors->tc_valid_mask = mavlink_msg_daq_sensors_get_tc_valid_mask(msg);
    daq_sensors->cj_valid_mask = mavlink_msg_daq_sensors_get_cj_valid_mask(msg);
    daq_sensors->fault_valid_mask = mavlink_msg_daq_sensors_get_fault_valid_mask(msg);
    daq_sensors->pressure_valid_mask = mavlink_msg_daq_sensors_get_pressure_valid_mask(msg);
    daq_sensors->acceleration_flags = mavlink_msg_daq_sensors_get_acceleration_flags(msg);
    daq_sensors->logging = mavlink_msg_daq_sensors_get_logging(msg);
#else
        uint8_t len = msg->len < MAVLINK_MSG_ID_DAQ_SENSORS_LEN? msg->len : MAVLINK_MSG_ID_DAQ_SENSORS_LEN;
        memset(daq_sensors, 0, MAVLINK_MSG_ID_DAQ_SENSORS_LEN);
    memcpy(daq_sensors, _MAV_PAYLOAD(msg), len);
#endif
}
