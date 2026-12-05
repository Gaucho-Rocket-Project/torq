#pragma once
// MESSAGE DAQ_LOAD_CELL PACKING

#include <stdint.h>

#define MAVLINK_MSG_ID_DAQ_LOAD_CELL 42006


typedef struct __mavlink_daq_load_cell_t {
 uint32_t sequence; /*<  Snapshot counter shared with DAQ_SENSORS.*/
 uint32_t time_boot_ms; /*< [ms] DAQ snapshot uptime.*/
 uint32_t sample_time_ms; /*< [ms] DAQ sample uptime.*/
 int32_t raw; /*<  Signed 24-bit ADS1256 counts.*/
 int32_t input_uv; /*<  Differential ADC input in microvolts.*/
 int32_t force_mn; /*<  Calibrated force in millinewtons; valid only with flags bit 1.*/
 int32_t error; /*<  Zero or negative DAQ errno.*/
 uint8_t flags; /*<  Bit 0 raw/input valid; bit 1 force valid; bit 2 saturated; bit 3 enabled.*/
} mavlink_daq_load_cell_t;

#define MAVLINK_MSG_ID_DAQ_LOAD_CELL_LEN 29
#define MAVLINK_MSG_ID_DAQ_LOAD_CELL_MIN_LEN 29
#define MAVLINK_MSG_ID_42006_LEN 29
#define MAVLINK_MSG_ID_42006_MIN_LEN 29

#define MAVLINK_MSG_ID_DAQ_LOAD_CELL_CRC 124
#define MAVLINK_MSG_ID_42006_CRC 124



#if MAVLINK_COMMAND_24BIT
#define MAVLINK_MESSAGE_INFO_DAQ_LOAD_CELL { \
    42006, \
    "DAQ_LOAD_CELL", \
    8, \
    {  { "sequence", NULL, MAVLINK_TYPE_UINT32_T, 0, 0, offsetof(mavlink_daq_load_cell_t, sequence) }, \
         { "time_boot_ms", NULL, MAVLINK_TYPE_UINT32_T, 0, 4, offsetof(mavlink_daq_load_cell_t, time_boot_ms) }, \
         { "sample_time_ms", NULL, MAVLINK_TYPE_UINT32_T, 0, 8, offsetof(mavlink_daq_load_cell_t, sample_time_ms) }, \
         { "raw", NULL, MAVLINK_TYPE_INT32_T, 0, 12, offsetof(mavlink_daq_load_cell_t, raw) }, \
         { "input_uv", NULL, MAVLINK_TYPE_INT32_T, 0, 16, offsetof(mavlink_daq_load_cell_t, input_uv) }, \
         { "force_mn", NULL, MAVLINK_TYPE_INT32_T, 0, 20, offsetof(mavlink_daq_load_cell_t, force_mn) }, \
         { "error", NULL, MAVLINK_TYPE_INT32_T, 0, 24, offsetof(mavlink_daq_load_cell_t, error) }, \
         { "flags", NULL, MAVLINK_TYPE_UINT8_T, 0, 28, offsetof(mavlink_daq_load_cell_t, flags) }, \
         } \
}
#else
#define MAVLINK_MESSAGE_INFO_DAQ_LOAD_CELL { \
    "DAQ_LOAD_CELL", \
    8, \
    {  { "sequence", NULL, MAVLINK_TYPE_UINT32_T, 0, 0, offsetof(mavlink_daq_load_cell_t, sequence) }, \
         { "time_boot_ms", NULL, MAVLINK_TYPE_UINT32_T, 0, 4, offsetof(mavlink_daq_load_cell_t, time_boot_ms) }, \
         { "sample_time_ms", NULL, MAVLINK_TYPE_UINT32_T, 0, 8, offsetof(mavlink_daq_load_cell_t, sample_time_ms) }, \
         { "raw", NULL, MAVLINK_TYPE_INT32_T, 0, 12, offsetof(mavlink_daq_load_cell_t, raw) }, \
         { "input_uv", NULL, MAVLINK_TYPE_INT32_T, 0, 16, offsetof(mavlink_daq_load_cell_t, input_uv) }, \
         { "force_mn", NULL, MAVLINK_TYPE_INT32_T, 0, 20, offsetof(mavlink_daq_load_cell_t, force_mn) }, \
         { "error", NULL, MAVLINK_TYPE_INT32_T, 0, 24, offsetof(mavlink_daq_load_cell_t, error) }, \
         { "flags", NULL, MAVLINK_TYPE_UINT8_T, 0, 28, offsetof(mavlink_daq_load_cell_t, flags) }, \
         } \
}
#endif

/**
 * @brief Pack a daq_load_cell message
 * @param system_id ID of this system
 * @param component_id ID of this component (e.g. 200 for IMU)
 * @param msg The MAVLink message to compress the data into
 *
 * @param sequence  Snapshot counter shared with DAQ_SENSORS.
 * @param time_boot_ms [ms] DAQ snapshot uptime.
 * @param sample_time_ms [ms] DAQ sample uptime.
 * @param raw  Signed 24-bit ADS1256 counts.
 * @param input_uv  Differential ADC input in microvolts.
 * @param force_mn  Calibrated force in millinewtons; valid only with flags bit 1.
 * @param error  Zero or negative DAQ errno.
 * @param flags  Bit 0 raw/input valid; bit 1 force valid; bit 2 saturated; bit 3 enabled.
 * @return length of the message in bytes (excluding serial stream start sign)
 */
static inline uint16_t mavlink_msg_daq_load_cell_pack(uint8_t system_id, uint8_t component_id, mavlink_message_t* msg,
                               uint32_t sequence, uint32_t time_boot_ms, uint32_t sample_time_ms, int32_t raw, int32_t input_uv, int32_t force_mn, int32_t error, uint8_t flags)
{
#if MAVLINK_NEED_BYTE_SWAP || !MAVLINK_ALIGNED_FIELDS
    char buf[MAVLINK_MSG_ID_DAQ_LOAD_CELL_LEN];
    _mav_put_uint32_t(buf, 0, sequence);
    _mav_put_uint32_t(buf, 4, time_boot_ms);
    _mav_put_uint32_t(buf, 8, sample_time_ms);
    _mav_put_int32_t(buf, 12, raw);
    _mav_put_int32_t(buf, 16, input_uv);
    _mav_put_int32_t(buf, 20, force_mn);
    _mav_put_int32_t(buf, 24, error);
    _mav_put_uint8_t(buf, 28, flags);

        memcpy(_MAV_PAYLOAD_NON_CONST(msg), buf, MAVLINK_MSG_ID_DAQ_LOAD_CELL_LEN);
#else
    mavlink_daq_load_cell_t packet;
    packet.sequence = sequence;
    packet.time_boot_ms = time_boot_ms;
    packet.sample_time_ms = sample_time_ms;
    packet.raw = raw;
    packet.input_uv = input_uv;
    packet.force_mn = force_mn;
    packet.error = error;
    packet.flags = flags;

        memcpy(_MAV_PAYLOAD_NON_CONST(msg), &packet, MAVLINK_MSG_ID_DAQ_LOAD_CELL_LEN);
#endif

    msg->msgid = MAVLINK_MSG_ID_DAQ_LOAD_CELL;
    return mavlink_finalize_message(msg, system_id, component_id, MAVLINK_MSG_ID_DAQ_LOAD_CELL_MIN_LEN, MAVLINK_MSG_ID_DAQ_LOAD_CELL_LEN, MAVLINK_MSG_ID_DAQ_LOAD_CELL_CRC);
}

/**
 * @brief Pack a daq_load_cell message
 * @param system_id ID of this system
 * @param component_id ID of this component (e.g. 200 for IMU)
 * @param status MAVLink status structure
 * @param msg The MAVLink message to compress the data into
 *
 * @param sequence  Snapshot counter shared with DAQ_SENSORS.
 * @param time_boot_ms [ms] DAQ snapshot uptime.
 * @param sample_time_ms [ms] DAQ sample uptime.
 * @param raw  Signed 24-bit ADS1256 counts.
 * @param input_uv  Differential ADC input in microvolts.
 * @param force_mn  Calibrated force in millinewtons; valid only with flags bit 1.
 * @param error  Zero or negative DAQ errno.
 * @param flags  Bit 0 raw/input valid; bit 1 force valid; bit 2 saturated; bit 3 enabled.
 * @return length of the message in bytes (excluding serial stream start sign)
 */
static inline uint16_t mavlink_msg_daq_load_cell_pack_status(uint8_t system_id, uint8_t component_id, mavlink_status_t *_status, mavlink_message_t* msg,
                               uint32_t sequence, uint32_t time_boot_ms, uint32_t sample_time_ms, int32_t raw, int32_t input_uv, int32_t force_mn, int32_t error, uint8_t flags)
{
#if MAVLINK_NEED_BYTE_SWAP || !MAVLINK_ALIGNED_FIELDS
    char buf[MAVLINK_MSG_ID_DAQ_LOAD_CELL_LEN];
    _mav_put_uint32_t(buf, 0, sequence);
    _mav_put_uint32_t(buf, 4, time_boot_ms);
    _mav_put_uint32_t(buf, 8, sample_time_ms);
    _mav_put_int32_t(buf, 12, raw);
    _mav_put_int32_t(buf, 16, input_uv);
    _mav_put_int32_t(buf, 20, force_mn);
    _mav_put_int32_t(buf, 24, error);
    _mav_put_uint8_t(buf, 28, flags);

        memcpy(_MAV_PAYLOAD_NON_CONST(msg), buf, MAVLINK_MSG_ID_DAQ_LOAD_CELL_LEN);
#else
    mavlink_daq_load_cell_t packet;
    packet.sequence = sequence;
    packet.time_boot_ms = time_boot_ms;
    packet.sample_time_ms = sample_time_ms;
    packet.raw = raw;
    packet.input_uv = input_uv;
    packet.force_mn = force_mn;
    packet.error = error;
    packet.flags = flags;

        memcpy(_MAV_PAYLOAD_NON_CONST(msg), &packet, MAVLINK_MSG_ID_DAQ_LOAD_CELL_LEN);
#endif

    msg->msgid = MAVLINK_MSG_ID_DAQ_LOAD_CELL;
#if MAVLINK_CRC_EXTRA
    return mavlink_finalize_message_buffer(msg, system_id, component_id, _status, MAVLINK_MSG_ID_DAQ_LOAD_CELL_MIN_LEN, MAVLINK_MSG_ID_DAQ_LOAD_CELL_LEN, MAVLINK_MSG_ID_DAQ_LOAD_CELL_CRC);
#else
    return mavlink_finalize_message_buffer(msg, system_id, component_id, _status, MAVLINK_MSG_ID_DAQ_LOAD_CELL_MIN_LEN, MAVLINK_MSG_ID_DAQ_LOAD_CELL_LEN);
#endif
}

/**
 * @brief Pack a daq_load_cell message on a channel
 * @param system_id ID of this system
 * @param component_id ID of this component (e.g. 200 for IMU)
 * @param chan The MAVLink channel this message will be sent over
 * @param msg The MAVLink message to compress the data into
 * @param sequence  Snapshot counter shared with DAQ_SENSORS.
 * @param time_boot_ms [ms] DAQ snapshot uptime.
 * @param sample_time_ms [ms] DAQ sample uptime.
 * @param raw  Signed 24-bit ADS1256 counts.
 * @param input_uv  Differential ADC input in microvolts.
 * @param force_mn  Calibrated force in millinewtons; valid only with flags bit 1.
 * @param error  Zero or negative DAQ errno.
 * @param flags  Bit 0 raw/input valid; bit 1 force valid; bit 2 saturated; bit 3 enabled.
 * @return length of the message in bytes (excluding serial stream start sign)
 */
static inline uint16_t mavlink_msg_daq_load_cell_pack_chan(uint8_t system_id, uint8_t component_id, uint8_t chan,
                               mavlink_message_t* msg,
                                   uint32_t sequence,uint32_t time_boot_ms,uint32_t sample_time_ms,int32_t raw,int32_t input_uv,int32_t force_mn,int32_t error,uint8_t flags)
{
#if MAVLINK_NEED_BYTE_SWAP || !MAVLINK_ALIGNED_FIELDS
    char buf[MAVLINK_MSG_ID_DAQ_LOAD_CELL_LEN];
    _mav_put_uint32_t(buf, 0, sequence);
    _mav_put_uint32_t(buf, 4, time_boot_ms);
    _mav_put_uint32_t(buf, 8, sample_time_ms);
    _mav_put_int32_t(buf, 12, raw);
    _mav_put_int32_t(buf, 16, input_uv);
    _mav_put_int32_t(buf, 20, force_mn);
    _mav_put_int32_t(buf, 24, error);
    _mav_put_uint8_t(buf, 28, flags);

        memcpy(_MAV_PAYLOAD_NON_CONST(msg), buf, MAVLINK_MSG_ID_DAQ_LOAD_CELL_LEN);
#else
    mavlink_daq_load_cell_t packet;
    packet.sequence = sequence;
    packet.time_boot_ms = time_boot_ms;
    packet.sample_time_ms = sample_time_ms;
    packet.raw = raw;
    packet.input_uv = input_uv;
    packet.force_mn = force_mn;
    packet.error = error;
    packet.flags = flags;

        memcpy(_MAV_PAYLOAD_NON_CONST(msg), &packet, MAVLINK_MSG_ID_DAQ_LOAD_CELL_LEN);
#endif

    msg->msgid = MAVLINK_MSG_ID_DAQ_LOAD_CELL;
    return mavlink_finalize_message_chan(msg, system_id, component_id, chan, MAVLINK_MSG_ID_DAQ_LOAD_CELL_MIN_LEN, MAVLINK_MSG_ID_DAQ_LOAD_CELL_LEN, MAVLINK_MSG_ID_DAQ_LOAD_CELL_CRC);
}

/**
 * @brief Encode a daq_load_cell struct
 *
 * @param system_id ID of this system
 * @param component_id ID of this component (e.g. 200 for IMU)
 * @param msg The MAVLink message to compress the data into
 * @param daq_load_cell C-struct to read the message contents from
 */
static inline uint16_t mavlink_msg_daq_load_cell_encode(uint8_t system_id, uint8_t component_id, mavlink_message_t* msg, const mavlink_daq_load_cell_t* daq_load_cell)
{
    return mavlink_msg_daq_load_cell_pack(system_id, component_id, msg, daq_load_cell->sequence, daq_load_cell->time_boot_ms, daq_load_cell->sample_time_ms, daq_load_cell->raw, daq_load_cell->input_uv, daq_load_cell->force_mn, daq_load_cell->error, daq_load_cell->flags);
}

/**
 * @brief Encode a daq_load_cell struct on a channel
 *
 * @param system_id ID of this system
 * @param component_id ID of this component (e.g. 200 for IMU)
 * @param chan The MAVLink channel this message will be sent over
 * @param msg The MAVLink message to compress the data into
 * @param daq_load_cell C-struct to read the message contents from
 */
static inline uint16_t mavlink_msg_daq_load_cell_encode_chan(uint8_t system_id, uint8_t component_id, uint8_t chan, mavlink_message_t* msg, const mavlink_daq_load_cell_t* daq_load_cell)
{
    return mavlink_msg_daq_load_cell_pack_chan(system_id, component_id, chan, msg, daq_load_cell->sequence, daq_load_cell->time_boot_ms, daq_load_cell->sample_time_ms, daq_load_cell->raw, daq_load_cell->input_uv, daq_load_cell->force_mn, daq_load_cell->error, daq_load_cell->flags);
}

/**
 * @brief Encode a daq_load_cell struct with provided status structure
 *
 * @param system_id ID of this system
 * @param component_id ID of this component (e.g. 200 for IMU)
 * @param status MAVLink status structure
 * @param msg The MAVLink message to compress the data into
 * @param daq_load_cell C-struct to read the message contents from
 */
static inline uint16_t mavlink_msg_daq_load_cell_encode_status(uint8_t system_id, uint8_t component_id, mavlink_status_t* _status, mavlink_message_t* msg, const mavlink_daq_load_cell_t* daq_load_cell)
{
    return mavlink_msg_daq_load_cell_pack_status(system_id, component_id, _status, msg,  daq_load_cell->sequence, daq_load_cell->time_boot_ms, daq_load_cell->sample_time_ms, daq_load_cell->raw, daq_load_cell->input_uv, daq_load_cell->force_mn, daq_load_cell->error, daq_load_cell->flags);
}

/**
 * @brief Send a daq_load_cell message
 * @param chan MAVLink channel to send the message
 *
 * @param sequence  Snapshot counter shared with DAQ_SENSORS.
 * @param time_boot_ms [ms] DAQ snapshot uptime.
 * @param sample_time_ms [ms] DAQ sample uptime.
 * @param raw  Signed 24-bit ADS1256 counts.
 * @param input_uv  Differential ADC input in microvolts.
 * @param force_mn  Calibrated force in millinewtons; valid only with flags bit 1.
 * @param error  Zero or negative DAQ errno.
 * @param flags  Bit 0 raw/input valid; bit 1 force valid; bit 2 saturated; bit 3 enabled.
 */
#ifdef MAVLINK_USE_CONVENIENCE_FUNCTIONS

static inline void mavlink_msg_daq_load_cell_send(mavlink_channel_t chan, uint32_t sequence, uint32_t time_boot_ms, uint32_t sample_time_ms, int32_t raw, int32_t input_uv, int32_t force_mn, int32_t error, uint8_t flags)
{
#if MAVLINK_NEED_BYTE_SWAP || !MAVLINK_ALIGNED_FIELDS
    char buf[MAVLINK_MSG_ID_DAQ_LOAD_CELL_LEN];
    _mav_put_uint32_t(buf, 0, sequence);
    _mav_put_uint32_t(buf, 4, time_boot_ms);
    _mav_put_uint32_t(buf, 8, sample_time_ms);
    _mav_put_int32_t(buf, 12, raw);
    _mav_put_int32_t(buf, 16, input_uv);
    _mav_put_int32_t(buf, 20, force_mn);
    _mav_put_int32_t(buf, 24, error);
    _mav_put_uint8_t(buf, 28, flags);

    _mav_finalize_message_chan_send(chan, MAVLINK_MSG_ID_DAQ_LOAD_CELL, buf, MAVLINK_MSG_ID_DAQ_LOAD_CELL_MIN_LEN, MAVLINK_MSG_ID_DAQ_LOAD_CELL_LEN, MAVLINK_MSG_ID_DAQ_LOAD_CELL_CRC);
#else
    mavlink_daq_load_cell_t packet;
    packet.sequence = sequence;
    packet.time_boot_ms = time_boot_ms;
    packet.sample_time_ms = sample_time_ms;
    packet.raw = raw;
    packet.input_uv = input_uv;
    packet.force_mn = force_mn;
    packet.error = error;
    packet.flags = flags;

    _mav_finalize_message_chan_send(chan, MAVLINK_MSG_ID_DAQ_LOAD_CELL, (const char *)&packet, MAVLINK_MSG_ID_DAQ_LOAD_CELL_MIN_LEN, MAVLINK_MSG_ID_DAQ_LOAD_CELL_LEN, MAVLINK_MSG_ID_DAQ_LOAD_CELL_CRC);
#endif
}

/**
 * @brief Send a daq_load_cell message
 * @param chan MAVLink channel to send the message
 * @param struct The MAVLink struct to serialize
 */
static inline void mavlink_msg_daq_load_cell_send_struct(mavlink_channel_t chan, const mavlink_daq_load_cell_t* daq_load_cell)
{
#if MAVLINK_NEED_BYTE_SWAP || !MAVLINK_ALIGNED_FIELDS
    mavlink_msg_daq_load_cell_send(chan, daq_load_cell->sequence, daq_load_cell->time_boot_ms, daq_load_cell->sample_time_ms, daq_load_cell->raw, daq_load_cell->input_uv, daq_load_cell->force_mn, daq_load_cell->error, daq_load_cell->flags);
#else
    _mav_finalize_message_chan_send(chan, MAVLINK_MSG_ID_DAQ_LOAD_CELL, (const char *)daq_load_cell, MAVLINK_MSG_ID_DAQ_LOAD_CELL_MIN_LEN, MAVLINK_MSG_ID_DAQ_LOAD_CELL_LEN, MAVLINK_MSG_ID_DAQ_LOAD_CELL_CRC);
#endif
}

#if MAVLINK_MSG_ID_DAQ_LOAD_CELL_LEN <= MAVLINK_MAX_PAYLOAD_LEN
/*
  This variant of _send() can be used to save stack space by reusing
  memory from the receive buffer.  The caller provides a
  mavlink_message_t which is the size of a full mavlink message. This
  is usually the receive buffer for the channel, and allows a reply to an
  incoming message with minimum stack space usage.
 */
static inline void mavlink_msg_daq_load_cell_send_buf(mavlink_message_t *msgbuf, mavlink_channel_t chan,  uint32_t sequence, uint32_t time_boot_ms, uint32_t sample_time_ms, int32_t raw, int32_t input_uv, int32_t force_mn, int32_t error, uint8_t flags)
{
#if MAVLINK_NEED_BYTE_SWAP || !MAVLINK_ALIGNED_FIELDS
    char *buf = (char *)msgbuf;
    _mav_put_uint32_t(buf, 0, sequence);
    _mav_put_uint32_t(buf, 4, time_boot_ms);
    _mav_put_uint32_t(buf, 8, sample_time_ms);
    _mav_put_int32_t(buf, 12, raw);
    _mav_put_int32_t(buf, 16, input_uv);
    _mav_put_int32_t(buf, 20, force_mn);
    _mav_put_int32_t(buf, 24, error);
    _mav_put_uint8_t(buf, 28, flags);

    _mav_finalize_message_chan_send(chan, MAVLINK_MSG_ID_DAQ_LOAD_CELL, buf, MAVLINK_MSG_ID_DAQ_LOAD_CELL_MIN_LEN, MAVLINK_MSG_ID_DAQ_LOAD_CELL_LEN, MAVLINK_MSG_ID_DAQ_LOAD_CELL_CRC);
#else
    mavlink_daq_load_cell_t *packet = (mavlink_daq_load_cell_t *)msgbuf;
    packet->sequence = sequence;
    packet->time_boot_ms = time_boot_ms;
    packet->sample_time_ms = sample_time_ms;
    packet->raw = raw;
    packet->input_uv = input_uv;
    packet->force_mn = force_mn;
    packet->error = error;
    packet->flags = flags;

    _mav_finalize_message_chan_send(chan, MAVLINK_MSG_ID_DAQ_LOAD_CELL, (const char *)packet, MAVLINK_MSG_ID_DAQ_LOAD_CELL_MIN_LEN, MAVLINK_MSG_ID_DAQ_LOAD_CELL_LEN, MAVLINK_MSG_ID_DAQ_LOAD_CELL_CRC);
#endif
}
#endif

#endif

// MESSAGE DAQ_LOAD_CELL UNPACKING


/**
 * @brief Get field sequence from daq_load_cell message
 *
 * @return  Snapshot counter shared with DAQ_SENSORS.
 */
static inline uint32_t mavlink_msg_daq_load_cell_get_sequence(const mavlink_message_t* msg)
{
    return _MAV_RETURN_uint32_t(msg,  0);
}

/**
 * @brief Get field time_boot_ms from daq_load_cell message
 *
 * @return [ms] DAQ snapshot uptime.
 */
static inline uint32_t mavlink_msg_daq_load_cell_get_time_boot_ms(const mavlink_message_t* msg)
{
    return _MAV_RETURN_uint32_t(msg,  4);
}

/**
 * @brief Get field sample_time_ms from daq_load_cell message
 *
 * @return [ms] DAQ sample uptime.
 */
static inline uint32_t mavlink_msg_daq_load_cell_get_sample_time_ms(const mavlink_message_t* msg)
{
    return _MAV_RETURN_uint32_t(msg,  8);
}

/**
 * @brief Get field raw from daq_load_cell message
 *
 * @return  Signed 24-bit ADS1256 counts.
 */
static inline int32_t mavlink_msg_daq_load_cell_get_raw(const mavlink_message_t* msg)
{
    return _MAV_RETURN_int32_t(msg,  12);
}

/**
 * @brief Get field input_uv from daq_load_cell message
 *
 * @return  Differential ADC input in microvolts.
 */
static inline int32_t mavlink_msg_daq_load_cell_get_input_uv(const mavlink_message_t* msg)
{
    return _MAV_RETURN_int32_t(msg,  16);
}

/**
 * @brief Get field force_mn from daq_load_cell message
 *
 * @return  Calibrated force in millinewtons; valid only with flags bit 1.
 */
static inline int32_t mavlink_msg_daq_load_cell_get_force_mn(const mavlink_message_t* msg)
{
    return _MAV_RETURN_int32_t(msg,  20);
}

/**
 * @brief Get field error from daq_load_cell message
 *
 * @return  Zero or negative DAQ errno.
 */
static inline int32_t mavlink_msg_daq_load_cell_get_error(const mavlink_message_t* msg)
{
    return _MAV_RETURN_int32_t(msg,  24);
}

/**
 * @brief Get field flags from daq_load_cell message
 *
 * @return  Bit 0 raw/input valid; bit 1 force valid; bit 2 saturated; bit 3 enabled.
 */
static inline uint8_t mavlink_msg_daq_load_cell_get_flags(const mavlink_message_t* msg)
{
    return _MAV_RETURN_uint8_t(msg,  28);
}

/**
 * @brief Decode a daq_load_cell message into a struct
 *
 * @param msg The message to decode
 * @param daq_load_cell C-struct to decode the message contents into
 */
static inline void mavlink_msg_daq_load_cell_decode(const mavlink_message_t* msg, mavlink_daq_load_cell_t* daq_load_cell)
{
#if MAVLINK_NEED_BYTE_SWAP || !MAVLINK_ALIGNED_FIELDS
    daq_load_cell->sequence = mavlink_msg_daq_load_cell_get_sequence(msg);
    daq_load_cell->time_boot_ms = mavlink_msg_daq_load_cell_get_time_boot_ms(msg);
    daq_load_cell->sample_time_ms = mavlink_msg_daq_load_cell_get_sample_time_ms(msg);
    daq_load_cell->raw = mavlink_msg_daq_load_cell_get_raw(msg);
    daq_load_cell->input_uv = mavlink_msg_daq_load_cell_get_input_uv(msg);
    daq_load_cell->force_mn = mavlink_msg_daq_load_cell_get_force_mn(msg);
    daq_load_cell->error = mavlink_msg_daq_load_cell_get_error(msg);
    daq_load_cell->flags = mavlink_msg_daq_load_cell_get_flags(msg);
#else
        uint8_t len = msg->len < MAVLINK_MSG_ID_DAQ_LOAD_CELL_LEN? msg->len : MAVLINK_MSG_ID_DAQ_LOAD_CELL_LEN;
        memset(daq_load_cell, 0, MAVLINK_MSG_ID_DAQ_LOAD_CELL_LEN);
    memcpy(daq_load_cell, _MAV_PAYLOAD(msg), len);
#endif
}
