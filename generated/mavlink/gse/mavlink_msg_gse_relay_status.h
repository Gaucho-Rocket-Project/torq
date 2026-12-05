#pragma once
// MESSAGE GSE_RELAY_STATUS PACKING

#include <stdint.h>

#define MAVLINK_MSG_ID_GSE_RELAY_STATUS 42005


typedef struct __mavlink_gse_relay_status_t {
 uint32_t next_token; /*<  Token required for the next ON command.*/
 uint32_t request_token; /*<  Token in the last received command; zero before any command.*/
 uint32_t remaining_ms; /*< [ms] Time remaining on GSE timer, zero when not active.*/
 uint8_t target_system; /*<  Ground system ID.*/
 uint8_t target_component; /*<  Ground component ID.*/
 uint8_t state; /*<  Commanded GPIO state.*/
 uint8_t result; /*<  Last command result, or FAILED if timer GPIO shutoff failed.*/
} mavlink_gse_relay_status_t;

#define MAVLINK_MSG_ID_GSE_RELAY_STATUS_LEN 16
#define MAVLINK_MSG_ID_GSE_RELAY_STATUS_MIN_LEN 16
#define MAVLINK_MSG_ID_42005_LEN 16
#define MAVLINK_MSG_ID_42005_MIN_LEN 16

#define MAVLINK_MSG_ID_GSE_RELAY_STATUS_CRC 225
#define MAVLINK_MSG_ID_42005_CRC 225



#if MAVLINK_COMMAND_24BIT
#define MAVLINK_MESSAGE_INFO_GSE_RELAY_STATUS { \
    42005, \
    "GSE_RELAY_STATUS", \
    7, \
    {  { "next_token", NULL, MAVLINK_TYPE_UINT32_T, 0, 0, offsetof(mavlink_gse_relay_status_t, next_token) }, \
         { "request_token", NULL, MAVLINK_TYPE_UINT32_T, 0, 4, offsetof(mavlink_gse_relay_status_t, request_token) }, \
         { "remaining_ms", NULL, MAVLINK_TYPE_UINT32_T, 0, 8, offsetof(mavlink_gse_relay_status_t, remaining_ms) }, \
         { "target_system", NULL, MAVLINK_TYPE_UINT8_T, 0, 12, offsetof(mavlink_gse_relay_status_t, target_system) }, \
         { "target_component", NULL, MAVLINK_TYPE_UINT8_T, 0, 13, offsetof(mavlink_gse_relay_status_t, target_component) }, \
         { "state", NULL, MAVLINK_TYPE_UINT8_T, 0, 14, offsetof(mavlink_gse_relay_status_t, state) }, \
         { "result", NULL, MAVLINK_TYPE_UINT8_T, 0, 15, offsetof(mavlink_gse_relay_status_t, result) }, \
         } \
}
#else
#define MAVLINK_MESSAGE_INFO_GSE_RELAY_STATUS { \
    "GSE_RELAY_STATUS", \
    7, \
    {  { "next_token", NULL, MAVLINK_TYPE_UINT32_T, 0, 0, offsetof(mavlink_gse_relay_status_t, next_token) }, \
         { "request_token", NULL, MAVLINK_TYPE_UINT32_T, 0, 4, offsetof(mavlink_gse_relay_status_t, request_token) }, \
         { "remaining_ms", NULL, MAVLINK_TYPE_UINT32_T, 0, 8, offsetof(mavlink_gse_relay_status_t, remaining_ms) }, \
         { "target_system", NULL, MAVLINK_TYPE_UINT8_T, 0, 12, offsetof(mavlink_gse_relay_status_t, target_system) }, \
         { "target_component", NULL, MAVLINK_TYPE_UINT8_T, 0, 13, offsetof(mavlink_gse_relay_status_t, target_component) }, \
         { "state", NULL, MAVLINK_TYPE_UINT8_T, 0, 14, offsetof(mavlink_gse_relay_status_t, state) }, \
         { "result", NULL, MAVLINK_TYPE_UINT8_T, 0, 15, offsetof(mavlink_gse_relay_status_t, result) }, \
         } \
}
#endif

/**
 * @brief Pack a gse_relay_status message
 * @param system_id ID of this system
 * @param component_id ID of this component (e.g. 200 for IMU)
 * @param msg The MAVLink message to compress the data into
 *
 * @param next_token  Token required for the next ON command.
 * @param request_token  Token in the last received command; zero before any command.
 * @param remaining_ms [ms] Time remaining on GSE timer, zero when not active.
 * @param target_system  Ground system ID.
 * @param target_component  Ground component ID.
 * @param state  Commanded GPIO state.
 * @param result  Last command result, or FAILED if timer GPIO shutoff failed.
 * @return length of the message in bytes (excluding serial stream start sign)
 */
static inline uint16_t mavlink_msg_gse_relay_status_pack(uint8_t system_id, uint8_t component_id, mavlink_message_t* msg,
                               uint32_t next_token, uint32_t request_token, uint32_t remaining_ms, uint8_t target_system, uint8_t target_component, uint8_t state, uint8_t result)
{
#if MAVLINK_NEED_BYTE_SWAP || !MAVLINK_ALIGNED_FIELDS
    char buf[MAVLINK_MSG_ID_GSE_RELAY_STATUS_LEN];
    _mav_put_uint32_t(buf, 0, next_token);
    _mav_put_uint32_t(buf, 4, request_token);
    _mav_put_uint32_t(buf, 8, remaining_ms);
    _mav_put_uint8_t(buf, 12, target_system);
    _mav_put_uint8_t(buf, 13, target_component);
    _mav_put_uint8_t(buf, 14, state);
    _mav_put_uint8_t(buf, 15, result);

        memcpy(_MAV_PAYLOAD_NON_CONST(msg), buf, MAVLINK_MSG_ID_GSE_RELAY_STATUS_LEN);
#else
    mavlink_gse_relay_status_t packet;
    packet.next_token = next_token;
    packet.request_token = request_token;
    packet.remaining_ms = remaining_ms;
    packet.target_system = target_system;
    packet.target_component = target_component;
    packet.state = state;
    packet.result = result;

        memcpy(_MAV_PAYLOAD_NON_CONST(msg), &packet, MAVLINK_MSG_ID_GSE_RELAY_STATUS_LEN);
#endif

    msg->msgid = MAVLINK_MSG_ID_GSE_RELAY_STATUS;
    return mavlink_finalize_message(msg, system_id, component_id, MAVLINK_MSG_ID_GSE_RELAY_STATUS_MIN_LEN, MAVLINK_MSG_ID_GSE_RELAY_STATUS_LEN, MAVLINK_MSG_ID_GSE_RELAY_STATUS_CRC);
}

/**
 * @brief Pack a gse_relay_status message
 * @param system_id ID of this system
 * @param component_id ID of this component (e.g. 200 for IMU)
 * @param status MAVLink status structure
 * @param msg The MAVLink message to compress the data into
 *
 * @param next_token  Token required for the next ON command.
 * @param request_token  Token in the last received command; zero before any command.
 * @param remaining_ms [ms] Time remaining on GSE timer, zero when not active.
 * @param target_system  Ground system ID.
 * @param target_component  Ground component ID.
 * @param state  Commanded GPIO state.
 * @param result  Last command result, or FAILED if timer GPIO shutoff failed.
 * @return length of the message in bytes (excluding serial stream start sign)
 */
static inline uint16_t mavlink_msg_gse_relay_status_pack_status(uint8_t system_id, uint8_t component_id, mavlink_status_t *_status, mavlink_message_t* msg,
                               uint32_t next_token, uint32_t request_token, uint32_t remaining_ms, uint8_t target_system, uint8_t target_component, uint8_t state, uint8_t result)
{
#if MAVLINK_NEED_BYTE_SWAP || !MAVLINK_ALIGNED_FIELDS
    char buf[MAVLINK_MSG_ID_GSE_RELAY_STATUS_LEN];
    _mav_put_uint32_t(buf, 0, next_token);
    _mav_put_uint32_t(buf, 4, request_token);
    _mav_put_uint32_t(buf, 8, remaining_ms);
    _mav_put_uint8_t(buf, 12, target_system);
    _mav_put_uint8_t(buf, 13, target_component);
    _mav_put_uint8_t(buf, 14, state);
    _mav_put_uint8_t(buf, 15, result);

        memcpy(_MAV_PAYLOAD_NON_CONST(msg), buf, MAVLINK_MSG_ID_GSE_RELAY_STATUS_LEN);
#else
    mavlink_gse_relay_status_t packet;
    packet.next_token = next_token;
    packet.request_token = request_token;
    packet.remaining_ms = remaining_ms;
    packet.target_system = target_system;
    packet.target_component = target_component;
    packet.state = state;
    packet.result = result;

        memcpy(_MAV_PAYLOAD_NON_CONST(msg), &packet, MAVLINK_MSG_ID_GSE_RELAY_STATUS_LEN);
#endif

    msg->msgid = MAVLINK_MSG_ID_GSE_RELAY_STATUS;
#if MAVLINK_CRC_EXTRA
    return mavlink_finalize_message_buffer(msg, system_id, component_id, _status, MAVLINK_MSG_ID_GSE_RELAY_STATUS_MIN_LEN, MAVLINK_MSG_ID_GSE_RELAY_STATUS_LEN, MAVLINK_MSG_ID_GSE_RELAY_STATUS_CRC);
#else
    return mavlink_finalize_message_buffer(msg, system_id, component_id, _status, MAVLINK_MSG_ID_GSE_RELAY_STATUS_MIN_LEN, MAVLINK_MSG_ID_GSE_RELAY_STATUS_LEN);
#endif
}

/**
 * @brief Pack a gse_relay_status message on a channel
 * @param system_id ID of this system
 * @param component_id ID of this component (e.g. 200 for IMU)
 * @param chan The MAVLink channel this message will be sent over
 * @param msg The MAVLink message to compress the data into
 * @param next_token  Token required for the next ON command.
 * @param request_token  Token in the last received command; zero before any command.
 * @param remaining_ms [ms] Time remaining on GSE timer, zero when not active.
 * @param target_system  Ground system ID.
 * @param target_component  Ground component ID.
 * @param state  Commanded GPIO state.
 * @param result  Last command result, or FAILED if timer GPIO shutoff failed.
 * @return length of the message in bytes (excluding serial stream start sign)
 */
static inline uint16_t mavlink_msg_gse_relay_status_pack_chan(uint8_t system_id, uint8_t component_id, uint8_t chan,
                               mavlink_message_t* msg,
                                   uint32_t next_token,uint32_t request_token,uint32_t remaining_ms,uint8_t target_system,uint8_t target_component,uint8_t state,uint8_t result)
{
#if MAVLINK_NEED_BYTE_SWAP || !MAVLINK_ALIGNED_FIELDS
    char buf[MAVLINK_MSG_ID_GSE_RELAY_STATUS_LEN];
    _mav_put_uint32_t(buf, 0, next_token);
    _mav_put_uint32_t(buf, 4, request_token);
    _mav_put_uint32_t(buf, 8, remaining_ms);
    _mav_put_uint8_t(buf, 12, target_system);
    _mav_put_uint8_t(buf, 13, target_component);
    _mav_put_uint8_t(buf, 14, state);
    _mav_put_uint8_t(buf, 15, result);

        memcpy(_MAV_PAYLOAD_NON_CONST(msg), buf, MAVLINK_MSG_ID_GSE_RELAY_STATUS_LEN);
#else
    mavlink_gse_relay_status_t packet;
    packet.next_token = next_token;
    packet.request_token = request_token;
    packet.remaining_ms = remaining_ms;
    packet.target_system = target_system;
    packet.target_component = target_component;
    packet.state = state;
    packet.result = result;

        memcpy(_MAV_PAYLOAD_NON_CONST(msg), &packet, MAVLINK_MSG_ID_GSE_RELAY_STATUS_LEN);
#endif

    msg->msgid = MAVLINK_MSG_ID_GSE_RELAY_STATUS;
    return mavlink_finalize_message_chan(msg, system_id, component_id, chan, MAVLINK_MSG_ID_GSE_RELAY_STATUS_MIN_LEN, MAVLINK_MSG_ID_GSE_RELAY_STATUS_LEN, MAVLINK_MSG_ID_GSE_RELAY_STATUS_CRC);
}

/**
 * @brief Encode a gse_relay_status struct
 *
 * @param system_id ID of this system
 * @param component_id ID of this component (e.g. 200 for IMU)
 * @param msg The MAVLink message to compress the data into
 * @param gse_relay_status C-struct to read the message contents from
 */
static inline uint16_t mavlink_msg_gse_relay_status_encode(uint8_t system_id, uint8_t component_id, mavlink_message_t* msg, const mavlink_gse_relay_status_t* gse_relay_status)
{
    return mavlink_msg_gse_relay_status_pack(system_id, component_id, msg, gse_relay_status->next_token, gse_relay_status->request_token, gse_relay_status->remaining_ms, gse_relay_status->target_system, gse_relay_status->target_component, gse_relay_status->state, gse_relay_status->result);
}

/**
 * @brief Encode a gse_relay_status struct on a channel
 *
 * @param system_id ID of this system
 * @param component_id ID of this component (e.g. 200 for IMU)
 * @param chan The MAVLink channel this message will be sent over
 * @param msg The MAVLink message to compress the data into
 * @param gse_relay_status C-struct to read the message contents from
 */
static inline uint16_t mavlink_msg_gse_relay_status_encode_chan(uint8_t system_id, uint8_t component_id, uint8_t chan, mavlink_message_t* msg, const mavlink_gse_relay_status_t* gse_relay_status)
{
    return mavlink_msg_gse_relay_status_pack_chan(system_id, component_id, chan, msg, gse_relay_status->next_token, gse_relay_status->request_token, gse_relay_status->remaining_ms, gse_relay_status->target_system, gse_relay_status->target_component, gse_relay_status->state, gse_relay_status->result);
}

/**
 * @brief Encode a gse_relay_status struct with provided status structure
 *
 * @param system_id ID of this system
 * @param component_id ID of this component (e.g. 200 for IMU)
 * @param status MAVLink status structure
 * @param msg The MAVLink message to compress the data into
 * @param gse_relay_status C-struct to read the message contents from
 */
static inline uint16_t mavlink_msg_gse_relay_status_encode_status(uint8_t system_id, uint8_t component_id, mavlink_status_t* _status, mavlink_message_t* msg, const mavlink_gse_relay_status_t* gse_relay_status)
{
    return mavlink_msg_gse_relay_status_pack_status(system_id, component_id, _status, msg,  gse_relay_status->next_token, gse_relay_status->request_token, gse_relay_status->remaining_ms, gse_relay_status->target_system, gse_relay_status->target_component, gse_relay_status->state, gse_relay_status->result);
}

/**
 * @brief Send a gse_relay_status message
 * @param chan MAVLink channel to send the message
 *
 * @param next_token  Token required for the next ON command.
 * @param request_token  Token in the last received command; zero before any command.
 * @param remaining_ms [ms] Time remaining on GSE timer, zero when not active.
 * @param target_system  Ground system ID.
 * @param target_component  Ground component ID.
 * @param state  Commanded GPIO state.
 * @param result  Last command result, or FAILED if timer GPIO shutoff failed.
 */
#ifdef MAVLINK_USE_CONVENIENCE_FUNCTIONS

static inline void mavlink_msg_gse_relay_status_send(mavlink_channel_t chan, uint32_t next_token, uint32_t request_token, uint32_t remaining_ms, uint8_t target_system, uint8_t target_component, uint8_t state, uint8_t result)
{
#if MAVLINK_NEED_BYTE_SWAP || !MAVLINK_ALIGNED_FIELDS
    char buf[MAVLINK_MSG_ID_GSE_RELAY_STATUS_LEN];
    _mav_put_uint32_t(buf, 0, next_token);
    _mav_put_uint32_t(buf, 4, request_token);
    _mav_put_uint32_t(buf, 8, remaining_ms);
    _mav_put_uint8_t(buf, 12, target_system);
    _mav_put_uint8_t(buf, 13, target_component);
    _mav_put_uint8_t(buf, 14, state);
    _mav_put_uint8_t(buf, 15, result);

    _mav_finalize_message_chan_send(chan, MAVLINK_MSG_ID_GSE_RELAY_STATUS, buf, MAVLINK_MSG_ID_GSE_RELAY_STATUS_MIN_LEN, MAVLINK_MSG_ID_GSE_RELAY_STATUS_LEN, MAVLINK_MSG_ID_GSE_RELAY_STATUS_CRC);
#else
    mavlink_gse_relay_status_t packet;
    packet.next_token = next_token;
    packet.request_token = request_token;
    packet.remaining_ms = remaining_ms;
    packet.target_system = target_system;
    packet.target_component = target_component;
    packet.state = state;
    packet.result = result;

    _mav_finalize_message_chan_send(chan, MAVLINK_MSG_ID_GSE_RELAY_STATUS, (const char *)&packet, MAVLINK_MSG_ID_GSE_RELAY_STATUS_MIN_LEN, MAVLINK_MSG_ID_GSE_RELAY_STATUS_LEN, MAVLINK_MSG_ID_GSE_RELAY_STATUS_CRC);
#endif
}

/**
 * @brief Send a gse_relay_status message
 * @param chan MAVLink channel to send the message
 * @param struct The MAVLink struct to serialize
 */
static inline void mavlink_msg_gse_relay_status_send_struct(mavlink_channel_t chan, const mavlink_gse_relay_status_t* gse_relay_status)
{
#if MAVLINK_NEED_BYTE_SWAP || !MAVLINK_ALIGNED_FIELDS
    mavlink_msg_gse_relay_status_send(chan, gse_relay_status->next_token, gse_relay_status->request_token, gse_relay_status->remaining_ms, gse_relay_status->target_system, gse_relay_status->target_component, gse_relay_status->state, gse_relay_status->result);
#else
    _mav_finalize_message_chan_send(chan, MAVLINK_MSG_ID_GSE_RELAY_STATUS, (const char *)gse_relay_status, MAVLINK_MSG_ID_GSE_RELAY_STATUS_MIN_LEN, MAVLINK_MSG_ID_GSE_RELAY_STATUS_LEN, MAVLINK_MSG_ID_GSE_RELAY_STATUS_CRC);
#endif
}

#if MAVLINK_MSG_ID_GSE_RELAY_STATUS_LEN <= MAVLINK_MAX_PAYLOAD_LEN
/*
  This variant of _send() can be used to save stack space by reusing
  memory from the receive buffer.  The caller provides a
  mavlink_message_t which is the size of a full mavlink message. This
  is usually the receive buffer for the channel, and allows a reply to an
  incoming message with minimum stack space usage.
 */
static inline void mavlink_msg_gse_relay_status_send_buf(mavlink_message_t *msgbuf, mavlink_channel_t chan,  uint32_t next_token, uint32_t request_token, uint32_t remaining_ms, uint8_t target_system, uint8_t target_component, uint8_t state, uint8_t result)
{
#if MAVLINK_NEED_BYTE_SWAP || !MAVLINK_ALIGNED_FIELDS
    char *buf = (char *)msgbuf;
    _mav_put_uint32_t(buf, 0, next_token);
    _mav_put_uint32_t(buf, 4, request_token);
    _mav_put_uint32_t(buf, 8, remaining_ms);
    _mav_put_uint8_t(buf, 12, target_system);
    _mav_put_uint8_t(buf, 13, target_component);
    _mav_put_uint8_t(buf, 14, state);
    _mav_put_uint8_t(buf, 15, result);

    _mav_finalize_message_chan_send(chan, MAVLINK_MSG_ID_GSE_RELAY_STATUS, buf, MAVLINK_MSG_ID_GSE_RELAY_STATUS_MIN_LEN, MAVLINK_MSG_ID_GSE_RELAY_STATUS_LEN, MAVLINK_MSG_ID_GSE_RELAY_STATUS_CRC);
#else
    mavlink_gse_relay_status_t *packet = (mavlink_gse_relay_status_t *)msgbuf;
    packet->next_token = next_token;
    packet->request_token = request_token;
    packet->remaining_ms = remaining_ms;
    packet->target_system = target_system;
    packet->target_component = target_component;
    packet->state = state;
    packet->result = result;

    _mav_finalize_message_chan_send(chan, MAVLINK_MSG_ID_GSE_RELAY_STATUS, (const char *)packet, MAVLINK_MSG_ID_GSE_RELAY_STATUS_MIN_LEN, MAVLINK_MSG_ID_GSE_RELAY_STATUS_LEN, MAVLINK_MSG_ID_GSE_RELAY_STATUS_CRC);
#endif
}
#endif

#endif

// MESSAGE GSE_RELAY_STATUS UNPACKING


/**
 * @brief Get field next_token from gse_relay_status message
 *
 * @return  Token required for the next ON command.
 */
static inline uint32_t mavlink_msg_gse_relay_status_get_next_token(const mavlink_message_t* msg)
{
    return _MAV_RETURN_uint32_t(msg,  0);
}

/**
 * @brief Get field request_token from gse_relay_status message
 *
 * @return  Token in the last received command; zero before any command.
 */
static inline uint32_t mavlink_msg_gse_relay_status_get_request_token(const mavlink_message_t* msg)
{
    return _MAV_RETURN_uint32_t(msg,  4);
}

/**
 * @brief Get field remaining_ms from gse_relay_status message
 *
 * @return [ms] Time remaining on GSE timer, zero when not active.
 */
static inline uint32_t mavlink_msg_gse_relay_status_get_remaining_ms(const mavlink_message_t* msg)
{
    return _MAV_RETURN_uint32_t(msg,  8);
}

/**
 * @brief Get field target_system from gse_relay_status message
 *
 * @return  Ground system ID.
 */
static inline uint8_t mavlink_msg_gse_relay_status_get_target_system(const mavlink_message_t* msg)
{
    return _MAV_RETURN_uint8_t(msg,  12);
}

/**
 * @brief Get field target_component from gse_relay_status message
 *
 * @return  Ground component ID.
 */
static inline uint8_t mavlink_msg_gse_relay_status_get_target_component(const mavlink_message_t* msg)
{
    return _MAV_RETURN_uint8_t(msg,  13);
}

/**
 * @brief Get field state from gse_relay_status message
 *
 * @return  Commanded GPIO state.
 */
static inline uint8_t mavlink_msg_gse_relay_status_get_state(const mavlink_message_t* msg)
{
    return _MAV_RETURN_uint8_t(msg,  14);
}

/**
 * @brief Get field result from gse_relay_status message
 *
 * @return  Last command result, or FAILED if timer GPIO shutoff failed.
 */
static inline uint8_t mavlink_msg_gse_relay_status_get_result(const mavlink_message_t* msg)
{
    return _MAV_RETURN_uint8_t(msg,  15);
}

/**
 * @brief Decode a gse_relay_status message into a struct
 *
 * @param msg The message to decode
 * @param gse_relay_status C-struct to decode the message contents into
 */
static inline void mavlink_msg_gse_relay_status_decode(const mavlink_message_t* msg, mavlink_gse_relay_status_t* gse_relay_status)
{
#if MAVLINK_NEED_BYTE_SWAP || !MAVLINK_ALIGNED_FIELDS
    gse_relay_status->next_token = mavlink_msg_gse_relay_status_get_next_token(msg);
    gse_relay_status->request_token = mavlink_msg_gse_relay_status_get_request_token(msg);
    gse_relay_status->remaining_ms = mavlink_msg_gse_relay_status_get_remaining_ms(msg);
    gse_relay_status->target_system = mavlink_msg_gse_relay_status_get_target_system(msg);
    gse_relay_status->target_component = mavlink_msg_gse_relay_status_get_target_component(msg);
    gse_relay_status->state = mavlink_msg_gse_relay_status_get_state(msg);
    gse_relay_status->result = mavlink_msg_gse_relay_status_get_result(msg);
#else
        uint8_t len = msg->len < MAVLINK_MSG_ID_GSE_RELAY_STATUS_LEN? msg->len : MAVLINK_MSG_ID_GSE_RELAY_STATUS_LEN;
        memset(gse_relay_status, 0, MAVLINK_MSG_ID_GSE_RELAY_STATUS_LEN);
    memcpy(gse_relay_status, _MAV_PAYLOAD(msg), len);
#endif
}
