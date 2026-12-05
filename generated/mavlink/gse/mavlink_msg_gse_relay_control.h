#pragma once
// MESSAGE GSE_RELAY_CONTROL PACKING

#include <stdint.h>

#define MAVLINK_MSG_ID_GSE_RELAY_CONTROL 42004


typedef struct __mavlink_gse_relay_control_t {
 uint32_t token; /*<  GSE-issued one-use ON token. Tokens are volatile across GSE reboot.*/
 uint32_t duration_ms; /*< [ms] 1-60000 for timed ON; 0 for immediate OFF.*/
 uint8_t target_system; /*<  GSE system ID.*/
 uint8_t target_component; /*<  GSE component ID.*/
} mavlink_gse_relay_control_t;

#define MAVLINK_MSG_ID_GSE_RELAY_CONTROL_LEN 10
#define MAVLINK_MSG_ID_GSE_RELAY_CONTROL_MIN_LEN 10
#define MAVLINK_MSG_ID_42004_LEN 10
#define MAVLINK_MSG_ID_42004_MIN_LEN 10

#define MAVLINK_MSG_ID_GSE_RELAY_CONTROL_CRC 227
#define MAVLINK_MSG_ID_42004_CRC 227



#if MAVLINK_COMMAND_24BIT
#define MAVLINK_MESSAGE_INFO_GSE_RELAY_CONTROL { \
    42004, \
    "GSE_RELAY_CONTROL", \
    4, \
    {  { "token", NULL, MAVLINK_TYPE_UINT32_T, 0, 0, offsetof(mavlink_gse_relay_control_t, token) }, \
         { "duration_ms", NULL, MAVLINK_TYPE_UINT32_T, 0, 4, offsetof(mavlink_gse_relay_control_t, duration_ms) }, \
         { "target_system", NULL, MAVLINK_TYPE_UINT8_T, 0, 8, offsetof(mavlink_gse_relay_control_t, target_system) }, \
         { "target_component", NULL, MAVLINK_TYPE_UINT8_T, 0, 9, offsetof(mavlink_gse_relay_control_t, target_component) }, \
         } \
}
#else
#define MAVLINK_MESSAGE_INFO_GSE_RELAY_CONTROL { \
    "GSE_RELAY_CONTROL", \
    4, \
    {  { "token", NULL, MAVLINK_TYPE_UINT32_T, 0, 0, offsetof(mavlink_gse_relay_control_t, token) }, \
         { "duration_ms", NULL, MAVLINK_TYPE_UINT32_T, 0, 4, offsetof(mavlink_gse_relay_control_t, duration_ms) }, \
         { "target_system", NULL, MAVLINK_TYPE_UINT8_T, 0, 8, offsetof(mavlink_gse_relay_control_t, target_system) }, \
         { "target_component", NULL, MAVLINK_TYPE_UINT8_T, 0, 9, offsetof(mavlink_gse_relay_control_t, target_component) }, \
         } \
}
#endif

/**
 * @brief Pack a gse_relay_control message
 * @param system_id ID of this system
 * @param component_id ID of this component (e.g. 200 for IMU)
 * @param msg The MAVLink message to compress the data into
 *
 * @param token  GSE-issued one-use ON token. Tokens are volatile across GSE reboot.
 * @param duration_ms [ms] 1-60000 for timed ON; 0 for immediate OFF.
 * @param target_system  GSE system ID.
 * @param target_component  GSE component ID.
 * @return length of the message in bytes (excluding serial stream start sign)
 */
static inline uint16_t mavlink_msg_gse_relay_control_pack(uint8_t system_id, uint8_t component_id, mavlink_message_t* msg,
                               uint32_t token, uint32_t duration_ms, uint8_t target_system, uint8_t target_component)
{
#if MAVLINK_NEED_BYTE_SWAP || !MAVLINK_ALIGNED_FIELDS
    char buf[MAVLINK_MSG_ID_GSE_RELAY_CONTROL_LEN];
    _mav_put_uint32_t(buf, 0, token);
    _mav_put_uint32_t(buf, 4, duration_ms);
    _mav_put_uint8_t(buf, 8, target_system);
    _mav_put_uint8_t(buf, 9, target_component);

        memcpy(_MAV_PAYLOAD_NON_CONST(msg), buf, MAVLINK_MSG_ID_GSE_RELAY_CONTROL_LEN);
#else
    mavlink_gse_relay_control_t packet;
    packet.token = token;
    packet.duration_ms = duration_ms;
    packet.target_system = target_system;
    packet.target_component = target_component;

        memcpy(_MAV_PAYLOAD_NON_CONST(msg), &packet, MAVLINK_MSG_ID_GSE_RELAY_CONTROL_LEN);
#endif

    msg->msgid = MAVLINK_MSG_ID_GSE_RELAY_CONTROL;
    return mavlink_finalize_message(msg, system_id, component_id, MAVLINK_MSG_ID_GSE_RELAY_CONTROL_MIN_LEN, MAVLINK_MSG_ID_GSE_RELAY_CONTROL_LEN, MAVLINK_MSG_ID_GSE_RELAY_CONTROL_CRC);
}

/**
 * @brief Pack a gse_relay_control message
 * @param system_id ID of this system
 * @param component_id ID of this component (e.g. 200 for IMU)
 * @param status MAVLink status structure
 * @param msg The MAVLink message to compress the data into
 *
 * @param token  GSE-issued one-use ON token. Tokens are volatile across GSE reboot.
 * @param duration_ms [ms] 1-60000 for timed ON; 0 for immediate OFF.
 * @param target_system  GSE system ID.
 * @param target_component  GSE component ID.
 * @return length of the message in bytes (excluding serial stream start sign)
 */
static inline uint16_t mavlink_msg_gse_relay_control_pack_status(uint8_t system_id, uint8_t component_id, mavlink_status_t *_status, mavlink_message_t* msg,
                               uint32_t token, uint32_t duration_ms, uint8_t target_system, uint8_t target_component)
{
#if MAVLINK_NEED_BYTE_SWAP || !MAVLINK_ALIGNED_FIELDS
    char buf[MAVLINK_MSG_ID_GSE_RELAY_CONTROL_LEN];
    _mav_put_uint32_t(buf, 0, token);
    _mav_put_uint32_t(buf, 4, duration_ms);
    _mav_put_uint8_t(buf, 8, target_system);
    _mav_put_uint8_t(buf, 9, target_component);

        memcpy(_MAV_PAYLOAD_NON_CONST(msg), buf, MAVLINK_MSG_ID_GSE_RELAY_CONTROL_LEN);
#else
    mavlink_gse_relay_control_t packet;
    packet.token = token;
    packet.duration_ms = duration_ms;
    packet.target_system = target_system;
    packet.target_component = target_component;

        memcpy(_MAV_PAYLOAD_NON_CONST(msg), &packet, MAVLINK_MSG_ID_GSE_RELAY_CONTROL_LEN);
#endif

    msg->msgid = MAVLINK_MSG_ID_GSE_RELAY_CONTROL;
#if MAVLINK_CRC_EXTRA
    return mavlink_finalize_message_buffer(msg, system_id, component_id, _status, MAVLINK_MSG_ID_GSE_RELAY_CONTROL_MIN_LEN, MAVLINK_MSG_ID_GSE_RELAY_CONTROL_LEN, MAVLINK_MSG_ID_GSE_RELAY_CONTROL_CRC);
#else
    return mavlink_finalize_message_buffer(msg, system_id, component_id, _status, MAVLINK_MSG_ID_GSE_RELAY_CONTROL_MIN_LEN, MAVLINK_MSG_ID_GSE_RELAY_CONTROL_LEN);
#endif
}

/**
 * @brief Pack a gse_relay_control message on a channel
 * @param system_id ID of this system
 * @param component_id ID of this component (e.g. 200 for IMU)
 * @param chan The MAVLink channel this message will be sent over
 * @param msg The MAVLink message to compress the data into
 * @param token  GSE-issued one-use ON token. Tokens are volatile across GSE reboot.
 * @param duration_ms [ms] 1-60000 for timed ON; 0 for immediate OFF.
 * @param target_system  GSE system ID.
 * @param target_component  GSE component ID.
 * @return length of the message in bytes (excluding serial stream start sign)
 */
static inline uint16_t mavlink_msg_gse_relay_control_pack_chan(uint8_t system_id, uint8_t component_id, uint8_t chan,
                               mavlink_message_t* msg,
                                   uint32_t token,uint32_t duration_ms,uint8_t target_system,uint8_t target_component)
{
#if MAVLINK_NEED_BYTE_SWAP || !MAVLINK_ALIGNED_FIELDS
    char buf[MAVLINK_MSG_ID_GSE_RELAY_CONTROL_LEN];
    _mav_put_uint32_t(buf, 0, token);
    _mav_put_uint32_t(buf, 4, duration_ms);
    _mav_put_uint8_t(buf, 8, target_system);
    _mav_put_uint8_t(buf, 9, target_component);

        memcpy(_MAV_PAYLOAD_NON_CONST(msg), buf, MAVLINK_MSG_ID_GSE_RELAY_CONTROL_LEN);
#else
    mavlink_gse_relay_control_t packet;
    packet.token = token;
    packet.duration_ms = duration_ms;
    packet.target_system = target_system;
    packet.target_component = target_component;

        memcpy(_MAV_PAYLOAD_NON_CONST(msg), &packet, MAVLINK_MSG_ID_GSE_RELAY_CONTROL_LEN);
#endif

    msg->msgid = MAVLINK_MSG_ID_GSE_RELAY_CONTROL;
    return mavlink_finalize_message_chan(msg, system_id, component_id, chan, MAVLINK_MSG_ID_GSE_RELAY_CONTROL_MIN_LEN, MAVLINK_MSG_ID_GSE_RELAY_CONTROL_LEN, MAVLINK_MSG_ID_GSE_RELAY_CONTROL_CRC);
}

/**
 * @brief Encode a gse_relay_control struct
 *
 * @param system_id ID of this system
 * @param component_id ID of this component (e.g. 200 for IMU)
 * @param msg The MAVLink message to compress the data into
 * @param gse_relay_control C-struct to read the message contents from
 */
static inline uint16_t mavlink_msg_gse_relay_control_encode(uint8_t system_id, uint8_t component_id, mavlink_message_t* msg, const mavlink_gse_relay_control_t* gse_relay_control)
{
    return mavlink_msg_gse_relay_control_pack(system_id, component_id, msg, gse_relay_control->token, gse_relay_control->duration_ms, gse_relay_control->target_system, gse_relay_control->target_component);
}

/**
 * @brief Encode a gse_relay_control struct on a channel
 *
 * @param system_id ID of this system
 * @param component_id ID of this component (e.g. 200 for IMU)
 * @param chan The MAVLink channel this message will be sent over
 * @param msg The MAVLink message to compress the data into
 * @param gse_relay_control C-struct to read the message contents from
 */
static inline uint16_t mavlink_msg_gse_relay_control_encode_chan(uint8_t system_id, uint8_t component_id, uint8_t chan, mavlink_message_t* msg, const mavlink_gse_relay_control_t* gse_relay_control)
{
    return mavlink_msg_gse_relay_control_pack_chan(system_id, component_id, chan, msg, gse_relay_control->token, gse_relay_control->duration_ms, gse_relay_control->target_system, gse_relay_control->target_component);
}

/**
 * @brief Encode a gse_relay_control struct with provided status structure
 *
 * @param system_id ID of this system
 * @param component_id ID of this component (e.g. 200 for IMU)
 * @param status MAVLink status structure
 * @param msg The MAVLink message to compress the data into
 * @param gse_relay_control C-struct to read the message contents from
 */
static inline uint16_t mavlink_msg_gse_relay_control_encode_status(uint8_t system_id, uint8_t component_id, mavlink_status_t* _status, mavlink_message_t* msg, const mavlink_gse_relay_control_t* gse_relay_control)
{
    return mavlink_msg_gse_relay_control_pack_status(system_id, component_id, _status, msg,  gse_relay_control->token, gse_relay_control->duration_ms, gse_relay_control->target_system, gse_relay_control->target_component);
}

/**
 * @brief Send a gse_relay_control message
 * @param chan MAVLink channel to send the message
 *
 * @param token  GSE-issued one-use ON token. Tokens are volatile across GSE reboot.
 * @param duration_ms [ms] 1-60000 for timed ON; 0 for immediate OFF.
 * @param target_system  GSE system ID.
 * @param target_component  GSE component ID.
 */
#ifdef MAVLINK_USE_CONVENIENCE_FUNCTIONS

static inline void mavlink_msg_gse_relay_control_send(mavlink_channel_t chan, uint32_t token, uint32_t duration_ms, uint8_t target_system, uint8_t target_component)
{
#if MAVLINK_NEED_BYTE_SWAP || !MAVLINK_ALIGNED_FIELDS
    char buf[MAVLINK_MSG_ID_GSE_RELAY_CONTROL_LEN];
    _mav_put_uint32_t(buf, 0, token);
    _mav_put_uint32_t(buf, 4, duration_ms);
    _mav_put_uint8_t(buf, 8, target_system);
    _mav_put_uint8_t(buf, 9, target_component);

    _mav_finalize_message_chan_send(chan, MAVLINK_MSG_ID_GSE_RELAY_CONTROL, buf, MAVLINK_MSG_ID_GSE_RELAY_CONTROL_MIN_LEN, MAVLINK_MSG_ID_GSE_RELAY_CONTROL_LEN, MAVLINK_MSG_ID_GSE_RELAY_CONTROL_CRC);
#else
    mavlink_gse_relay_control_t packet;
    packet.token = token;
    packet.duration_ms = duration_ms;
    packet.target_system = target_system;
    packet.target_component = target_component;

    _mav_finalize_message_chan_send(chan, MAVLINK_MSG_ID_GSE_RELAY_CONTROL, (const char *)&packet, MAVLINK_MSG_ID_GSE_RELAY_CONTROL_MIN_LEN, MAVLINK_MSG_ID_GSE_RELAY_CONTROL_LEN, MAVLINK_MSG_ID_GSE_RELAY_CONTROL_CRC);
#endif
}

/**
 * @brief Send a gse_relay_control message
 * @param chan MAVLink channel to send the message
 * @param struct The MAVLink struct to serialize
 */
static inline void mavlink_msg_gse_relay_control_send_struct(mavlink_channel_t chan, const mavlink_gse_relay_control_t* gse_relay_control)
{
#if MAVLINK_NEED_BYTE_SWAP || !MAVLINK_ALIGNED_FIELDS
    mavlink_msg_gse_relay_control_send(chan, gse_relay_control->token, gse_relay_control->duration_ms, gse_relay_control->target_system, gse_relay_control->target_component);
#else
    _mav_finalize_message_chan_send(chan, MAVLINK_MSG_ID_GSE_RELAY_CONTROL, (const char *)gse_relay_control, MAVLINK_MSG_ID_GSE_RELAY_CONTROL_MIN_LEN, MAVLINK_MSG_ID_GSE_RELAY_CONTROL_LEN, MAVLINK_MSG_ID_GSE_RELAY_CONTROL_CRC);
#endif
}

#if MAVLINK_MSG_ID_GSE_RELAY_CONTROL_LEN <= MAVLINK_MAX_PAYLOAD_LEN
/*
  This variant of _send() can be used to save stack space by reusing
  memory from the receive buffer.  The caller provides a
  mavlink_message_t which is the size of a full mavlink message. This
  is usually the receive buffer for the channel, and allows a reply to an
  incoming message with minimum stack space usage.
 */
static inline void mavlink_msg_gse_relay_control_send_buf(mavlink_message_t *msgbuf, mavlink_channel_t chan,  uint32_t token, uint32_t duration_ms, uint8_t target_system, uint8_t target_component)
{
#if MAVLINK_NEED_BYTE_SWAP || !MAVLINK_ALIGNED_FIELDS
    char *buf = (char *)msgbuf;
    _mav_put_uint32_t(buf, 0, token);
    _mav_put_uint32_t(buf, 4, duration_ms);
    _mav_put_uint8_t(buf, 8, target_system);
    _mav_put_uint8_t(buf, 9, target_component);

    _mav_finalize_message_chan_send(chan, MAVLINK_MSG_ID_GSE_RELAY_CONTROL, buf, MAVLINK_MSG_ID_GSE_RELAY_CONTROL_MIN_LEN, MAVLINK_MSG_ID_GSE_RELAY_CONTROL_LEN, MAVLINK_MSG_ID_GSE_RELAY_CONTROL_CRC);
#else
    mavlink_gse_relay_control_t *packet = (mavlink_gse_relay_control_t *)msgbuf;
    packet->token = token;
    packet->duration_ms = duration_ms;
    packet->target_system = target_system;
    packet->target_component = target_component;

    _mav_finalize_message_chan_send(chan, MAVLINK_MSG_ID_GSE_RELAY_CONTROL, (const char *)packet, MAVLINK_MSG_ID_GSE_RELAY_CONTROL_MIN_LEN, MAVLINK_MSG_ID_GSE_RELAY_CONTROL_LEN, MAVLINK_MSG_ID_GSE_RELAY_CONTROL_CRC);
#endif
}
#endif

#endif

// MESSAGE GSE_RELAY_CONTROL UNPACKING


/**
 * @brief Get field token from gse_relay_control message
 *
 * @return  GSE-issued one-use ON token. Tokens are volatile across GSE reboot.
 */
static inline uint32_t mavlink_msg_gse_relay_control_get_token(const mavlink_message_t* msg)
{
    return _MAV_RETURN_uint32_t(msg,  0);
}

/**
 * @brief Get field duration_ms from gse_relay_control message
 *
 * @return [ms] 1-60000 for timed ON; 0 for immediate OFF.
 */
static inline uint32_t mavlink_msg_gse_relay_control_get_duration_ms(const mavlink_message_t* msg)
{
    return _MAV_RETURN_uint32_t(msg,  4);
}

/**
 * @brief Get field target_system from gse_relay_control message
 *
 * @return  GSE system ID.
 */
static inline uint8_t mavlink_msg_gse_relay_control_get_target_system(const mavlink_message_t* msg)
{
    return _MAV_RETURN_uint8_t(msg,  8);
}

/**
 * @brief Get field target_component from gse_relay_control message
 *
 * @return  GSE component ID.
 */
static inline uint8_t mavlink_msg_gse_relay_control_get_target_component(const mavlink_message_t* msg)
{
    return _MAV_RETURN_uint8_t(msg,  9);
}

/**
 * @brief Decode a gse_relay_control message into a struct
 *
 * @param msg The message to decode
 * @param gse_relay_control C-struct to decode the message contents into
 */
static inline void mavlink_msg_gse_relay_control_decode(const mavlink_message_t* msg, mavlink_gse_relay_control_t* gse_relay_control)
{
#if MAVLINK_NEED_BYTE_SWAP || !MAVLINK_ALIGNED_FIELDS
    gse_relay_control->token = mavlink_msg_gse_relay_control_get_token(msg);
    gse_relay_control->duration_ms = mavlink_msg_gse_relay_control_get_duration_ms(msg);
    gse_relay_control->target_system = mavlink_msg_gse_relay_control_get_target_system(msg);
    gse_relay_control->target_component = mavlink_msg_gse_relay_control_get_target_component(msg);
#else
        uint8_t len = msg->len < MAVLINK_MSG_ID_GSE_RELAY_CONTROL_LEN? msg->len : MAVLINK_MSG_ID_GSE_RELAY_CONTROL_LEN;
        memset(gse_relay_control, 0, MAVLINK_MSG_ID_GSE_RELAY_CONTROL_LEN);
    memcpy(gse_relay_control, _MAV_PAYLOAD(msg), len);
#endif
}
