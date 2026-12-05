#pragma once
// MESSAGE DAQ_CONTROL_ACK PACKING

#include <stdint.h>

#define MAVLINK_MSG_ID_DAQ_CONTROL_ACK 42003


typedef struct __mavlink_daq_control_ack_t {
 uint32_t request_id; /*<  Ground request ID.*/
 uint8_t target_system; /*<  Ground system ID.*/
 uint8_t target_component; /*<  Ground component ID.*/
 uint8_t action; /*<  Original operation.*/
 uint8_t stage; /*<  Operation progress.*/
 uint8_t result; /*<  Result detail.*/
} mavlink_daq_control_ack_t;

#define MAVLINK_MSG_ID_DAQ_CONTROL_ACK_LEN 9
#define MAVLINK_MSG_ID_DAQ_CONTROL_ACK_MIN_LEN 9
#define MAVLINK_MSG_ID_42003_LEN 9
#define MAVLINK_MSG_ID_42003_MIN_LEN 9

#define MAVLINK_MSG_ID_DAQ_CONTROL_ACK_CRC 140
#define MAVLINK_MSG_ID_42003_CRC 140



#if MAVLINK_COMMAND_24BIT
#define MAVLINK_MESSAGE_INFO_DAQ_CONTROL_ACK { \
    42003, \
    "DAQ_CONTROL_ACK", \
    6, \
    {  { "request_id", NULL, MAVLINK_TYPE_UINT32_T, 0, 0, offsetof(mavlink_daq_control_ack_t, request_id) }, \
         { "target_system", NULL, MAVLINK_TYPE_UINT8_T, 0, 4, offsetof(mavlink_daq_control_ack_t, target_system) }, \
         { "target_component", NULL, MAVLINK_TYPE_UINT8_T, 0, 5, offsetof(mavlink_daq_control_ack_t, target_component) }, \
         { "action", NULL, MAVLINK_TYPE_UINT8_T, 0, 6, offsetof(mavlink_daq_control_ack_t, action) }, \
         { "stage", NULL, MAVLINK_TYPE_UINT8_T, 0, 7, offsetof(mavlink_daq_control_ack_t, stage) }, \
         { "result", NULL, MAVLINK_TYPE_UINT8_T, 0, 8, offsetof(mavlink_daq_control_ack_t, result) }, \
         } \
}
#else
#define MAVLINK_MESSAGE_INFO_DAQ_CONTROL_ACK { \
    "DAQ_CONTROL_ACK", \
    6, \
    {  { "request_id", NULL, MAVLINK_TYPE_UINT32_T, 0, 0, offsetof(mavlink_daq_control_ack_t, request_id) }, \
         { "target_system", NULL, MAVLINK_TYPE_UINT8_T, 0, 4, offsetof(mavlink_daq_control_ack_t, target_system) }, \
         { "target_component", NULL, MAVLINK_TYPE_UINT8_T, 0, 5, offsetof(mavlink_daq_control_ack_t, target_component) }, \
         { "action", NULL, MAVLINK_TYPE_UINT8_T, 0, 6, offsetof(mavlink_daq_control_ack_t, action) }, \
         { "stage", NULL, MAVLINK_TYPE_UINT8_T, 0, 7, offsetof(mavlink_daq_control_ack_t, stage) }, \
         { "result", NULL, MAVLINK_TYPE_UINT8_T, 0, 8, offsetof(mavlink_daq_control_ack_t, result) }, \
         } \
}
#endif

/**
 * @brief Pack a daq_control_ack message
 * @param system_id ID of this system
 * @param component_id ID of this component (e.g. 200 for IMU)
 * @param msg The MAVLink message to compress the data into
 *
 * @param request_id  Ground request ID.
 * @param target_system  Ground system ID.
 * @param target_component  Ground component ID.
 * @param action  Original operation.
 * @param stage  Operation progress.
 * @param result  Result detail.
 * @return length of the message in bytes (excluding serial stream start sign)
 */
static inline uint16_t mavlink_msg_daq_control_ack_pack(uint8_t system_id, uint8_t component_id, mavlink_message_t* msg,
                               uint32_t request_id, uint8_t target_system, uint8_t target_component, uint8_t action, uint8_t stage, uint8_t result)
{
#if MAVLINK_NEED_BYTE_SWAP || !MAVLINK_ALIGNED_FIELDS
    char buf[MAVLINK_MSG_ID_DAQ_CONTROL_ACK_LEN];
    _mav_put_uint32_t(buf, 0, request_id);
    _mav_put_uint8_t(buf, 4, target_system);
    _mav_put_uint8_t(buf, 5, target_component);
    _mav_put_uint8_t(buf, 6, action);
    _mav_put_uint8_t(buf, 7, stage);
    _mav_put_uint8_t(buf, 8, result);

        memcpy(_MAV_PAYLOAD_NON_CONST(msg), buf, MAVLINK_MSG_ID_DAQ_CONTROL_ACK_LEN);
#else
    mavlink_daq_control_ack_t packet;
    packet.request_id = request_id;
    packet.target_system = target_system;
    packet.target_component = target_component;
    packet.action = action;
    packet.stage = stage;
    packet.result = result;

        memcpy(_MAV_PAYLOAD_NON_CONST(msg), &packet, MAVLINK_MSG_ID_DAQ_CONTROL_ACK_LEN);
#endif

    msg->msgid = MAVLINK_MSG_ID_DAQ_CONTROL_ACK;
    return mavlink_finalize_message(msg, system_id, component_id, MAVLINK_MSG_ID_DAQ_CONTROL_ACK_MIN_LEN, MAVLINK_MSG_ID_DAQ_CONTROL_ACK_LEN, MAVLINK_MSG_ID_DAQ_CONTROL_ACK_CRC);
}

/**
 * @brief Pack a daq_control_ack message
 * @param system_id ID of this system
 * @param component_id ID of this component (e.g. 200 for IMU)
 * @param status MAVLink status structure
 * @param msg The MAVLink message to compress the data into
 *
 * @param request_id  Ground request ID.
 * @param target_system  Ground system ID.
 * @param target_component  Ground component ID.
 * @param action  Original operation.
 * @param stage  Operation progress.
 * @param result  Result detail.
 * @return length of the message in bytes (excluding serial stream start sign)
 */
static inline uint16_t mavlink_msg_daq_control_ack_pack_status(uint8_t system_id, uint8_t component_id, mavlink_status_t *_status, mavlink_message_t* msg,
                               uint32_t request_id, uint8_t target_system, uint8_t target_component, uint8_t action, uint8_t stage, uint8_t result)
{
#if MAVLINK_NEED_BYTE_SWAP || !MAVLINK_ALIGNED_FIELDS
    char buf[MAVLINK_MSG_ID_DAQ_CONTROL_ACK_LEN];
    _mav_put_uint32_t(buf, 0, request_id);
    _mav_put_uint8_t(buf, 4, target_system);
    _mav_put_uint8_t(buf, 5, target_component);
    _mav_put_uint8_t(buf, 6, action);
    _mav_put_uint8_t(buf, 7, stage);
    _mav_put_uint8_t(buf, 8, result);

        memcpy(_MAV_PAYLOAD_NON_CONST(msg), buf, MAVLINK_MSG_ID_DAQ_CONTROL_ACK_LEN);
#else
    mavlink_daq_control_ack_t packet;
    packet.request_id = request_id;
    packet.target_system = target_system;
    packet.target_component = target_component;
    packet.action = action;
    packet.stage = stage;
    packet.result = result;

        memcpy(_MAV_PAYLOAD_NON_CONST(msg), &packet, MAVLINK_MSG_ID_DAQ_CONTROL_ACK_LEN);
#endif

    msg->msgid = MAVLINK_MSG_ID_DAQ_CONTROL_ACK;
#if MAVLINK_CRC_EXTRA
    return mavlink_finalize_message_buffer(msg, system_id, component_id, _status, MAVLINK_MSG_ID_DAQ_CONTROL_ACK_MIN_LEN, MAVLINK_MSG_ID_DAQ_CONTROL_ACK_LEN, MAVLINK_MSG_ID_DAQ_CONTROL_ACK_CRC);
#else
    return mavlink_finalize_message_buffer(msg, system_id, component_id, _status, MAVLINK_MSG_ID_DAQ_CONTROL_ACK_MIN_LEN, MAVLINK_MSG_ID_DAQ_CONTROL_ACK_LEN);
#endif
}

/**
 * @brief Pack a daq_control_ack message on a channel
 * @param system_id ID of this system
 * @param component_id ID of this component (e.g. 200 for IMU)
 * @param chan The MAVLink channel this message will be sent over
 * @param msg The MAVLink message to compress the data into
 * @param request_id  Ground request ID.
 * @param target_system  Ground system ID.
 * @param target_component  Ground component ID.
 * @param action  Original operation.
 * @param stage  Operation progress.
 * @param result  Result detail.
 * @return length of the message in bytes (excluding serial stream start sign)
 */
static inline uint16_t mavlink_msg_daq_control_ack_pack_chan(uint8_t system_id, uint8_t component_id, uint8_t chan,
                               mavlink_message_t* msg,
                                   uint32_t request_id,uint8_t target_system,uint8_t target_component,uint8_t action,uint8_t stage,uint8_t result)
{
#if MAVLINK_NEED_BYTE_SWAP || !MAVLINK_ALIGNED_FIELDS
    char buf[MAVLINK_MSG_ID_DAQ_CONTROL_ACK_LEN];
    _mav_put_uint32_t(buf, 0, request_id);
    _mav_put_uint8_t(buf, 4, target_system);
    _mav_put_uint8_t(buf, 5, target_component);
    _mav_put_uint8_t(buf, 6, action);
    _mav_put_uint8_t(buf, 7, stage);
    _mav_put_uint8_t(buf, 8, result);

        memcpy(_MAV_PAYLOAD_NON_CONST(msg), buf, MAVLINK_MSG_ID_DAQ_CONTROL_ACK_LEN);
#else
    mavlink_daq_control_ack_t packet;
    packet.request_id = request_id;
    packet.target_system = target_system;
    packet.target_component = target_component;
    packet.action = action;
    packet.stage = stage;
    packet.result = result;

        memcpy(_MAV_PAYLOAD_NON_CONST(msg), &packet, MAVLINK_MSG_ID_DAQ_CONTROL_ACK_LEN);
#endif

    msg->msgid = MAVLINK_MSG_ID_DAQ_CONTROL_ACK;
    return mavlink_finalize_message_chan(msg, system_id, component_id, chan, MAVLINK_MSG_ID_DAQ_CONTROL_ACK_MIN_LEN, MAVLINK_MSG_ID_DAQ_CONTROL_ACK_LEN, MAVLINK_MSG_ID_DAQ_CONTROL_ACK_CRC);
}

/**
 * @brief Encode a daq_control_ack struct
 *
 * @param system_id ID of this system
 * @param component_id ID of this component (e.g. 200 for IMU)
 * @param msg The MAVLink message to compress the data into
 * @param daq_control_ack C-struct to read the message contents from
 */
static inline uint16_t mavlink_msg_daq_control_ack_encode(uint8_t system_id, uint8_t component_id, mavlink_message_t* msg, const mavlink_daq_control_ack_t* daq_control_ack)
{
    return mavlink_msg_daq_control_ack_pack(system_id, component_id, msg, daq_control_ack->request_id, daq_control_ack->target_system, daq_control_ack->target_component, daq_control_ack->action, daq_control_ack->stage, daq_control_ack->result);
}

/**
 * @brief Encode a daq_control_ack struct on a channel
 *
 * @param system_id ID of this system
 * @param component_id ID of this component (e.g. 200 for IMU)
 * @param chan The MAVLink channel this message will be sent over
 * @param msg The MAVLink message to compress the data into
 * @param daq_control_ack C-struct to read the message contents from
 */
static inline uint16_t mavlink_msg_daq_control_ack_encode_chan(uint8_t system_id, uint8_t component_id, uint8_t chan, mavlink_message_t* msg, const mavlink_daq_control_ack_t* daq_control_ack)
{
    return mavlink_msg_daq_control_ack_pack_chan(system_id, component_id, chan, msg, daq_control_ack->request_id, daq_control_ack->target_system, daq_control_ack->target_component, daq_control_ack->action, daq_control_ack->stage, daq_control_ack->result);
}

/**
 * @brief Encode a daq_control_ack struct with provided status structure
 *
 * @param system_id ID of this system
 * @param component_id ID of this component (e.g. 200 for IMU)
 * @param status MAVLink status structure
 * @param msg The MAVLink message to compress the data into
 * @param daq_control_ack C-struct to read the message contents from
 */
static inline uint16_t mavlink_msg_daq_control_ack_encode_status(uint8_t system_id, uint8_t component_id, mavlink_status_t* _status, mavlink_message_t* msg, const mavlink_daq_control_ack_t* daq_control_ack)
{
    return mavlink_msg_daq_control_ack_pack_status(system_id, component_id, _status, msg,  daq_control_ack->request_id, daq_control_ack->target_system, daq_control_ack->target_component, daq_control_ack->action, daq_control_ack->stage, daq_control_ack->result);
}

/**
 * @brief Send a daq_control_ack message
 * @param chan MAVLink channel to send the message
 *
 * @param request_id  Ground request ID.
 * @param target_system  Ground system ID.
 * @param target_component  Ground component ID.
 * @param action  Original operation.
 * @param stage  Operation progress.
 * @param result  Result detail.
 */
#ifdef MAVLINK_USE_CONVENIENCE_FUNCTIONS

static inline void mavlink_msg_daq_control_ack_send(mavlink_channel_t chan, uint32_t request_id, uint8_t target_system, uint8_t target_component, uint8_t action, uint8_t stage, uint8_t result)
{
#if MAVLINK_NEED_BYTE_SWAP || !MAVLINK_ALIGNED_FIELDS
    char buf[MAVLINK_MSG_ID_DAQ_CONTROL_ACK_LEN];
    _mav_put_uint32_t(buf, 0, request_id);
    _mav_put_uint8_t(buf, 4, target_system);
    _mav_put_uint8_t(buf, 5, target_component);
    _mav_put_uint8_t(buf, 6, action);
    _mav_put_uint8_t(buf, 7, stage);
    _mav_put_uint8_t(buf, 8, result);

    _mav_finalize_message_chan_send(chan, MAVLINK_MSG_ID_DAQ_CONTROL_ACK, buf, MAVLINK_MSG_ID_DAQ_CONTROL_ACK_MIN_LEN, MAVLINK_MSG_ID_DAQ_CONTROL_ACK_LEN, MAVLINK_MSG_ID_DAQ_CONTROL_ACK_CRC);
#else
    mavlink_daq_control_ack_t packet;
    packet.request_id = request_id;
    packet.target_system = target_system;
    packet.target_component = target_component;
    packet.action = action;
    packet.stage = stage;
    packet.result = result;

    _mav_finalize_message_chan_send(chan, MAVLINK_MSG_ID_DAQ_CONTROL_ACK, (const char *)&packet, MAVLINK_MSG_ID_DAQ_CONTROL_ACK_MIN_LEN, MAVLINK_MSG_ID_DAQ_CONTROL_ACK_LEN, MAVLINK_MSG_ID_DAQ_CONTROL_ACK_CRC);
#endif
}

/**
 * @brief Send a daq_control_ack message
 * @param chan MAVLink channel to send the message
 * @param struct The MAVLink struct to serialize
 */
static inline void mavlink_msg_daq_control_ack_send_struct(mavlink_channel_t chan, const mavlink_daq_control_ack_t* daq_control_ack)
{
#if MAVLINK_NEED_BYTE_SWAP || !MAVLINK_ALIGNED_FIELDS
    mavlink_msg_daq_control_ack_send(chan, daq_control_ack->request_id, daq_control_ack->target_system, daq_control_ack->target_component, daq_control_ack->action, daq_control_ack->stage, daq_control_ack->result);
#else
    _mav_finalize_message_chan_send(chan, MAVLINK_MSG_ID_DAQ_CONTROL_ACK, (const char *)daq_control_ack, MAVLINK_MSG_ID_DAQ_CONTROL_ACK_MIN_LEN, MAVLINK_MSG_ID_DAQ_CONTROL_ACK_LEN, MAVLINK_MSG_ID_DAQ_CONTROL_ACK_CRC);
#endif
}

#if MAVLINK_MSG_ID_DAQ_CONTROL_ACK_LEN <= MAVLINK_MAX_PAYLOAD_LEN
/*
  This variant of _send() can be used to save stack space by reusing
  memory from the receive buffer.  The caller provides a
  mavlink_message_t which is the size of a full mavlink message. This
  is usually the receive buffer for the channel, and allows a reply to an
  incoming message with minimum stack space usage.
 */
static inline void mavlink_msg_daq_control_ack_send_buf(mavlink_message_t *msgbuf, mavlink_channel_t chan,  uint32_t request_id, uint8_t target_system, uint8_t target_component, uint8_t action, uint8_t stage, uint8_t result)
{
#if MAVLINK_NEED_BYTE_SWAP || !MAVLINK_ALIGNED_FIELDS
    char *buf = (char *)msgbuf;
    _mav_put_uint32_t(buf, 0, request_id);
    _mav_put_uint8_t(buf, 4, target_system);
    _mav_put_uint8_t(buf, 5, target_component);
    _mav_put_uint8_t(buf, 6, action);
    _mav_put_uint8_t(buf, 7, stage);
    _mav_put_uint8_t(buf, 8, result);

    _mav_finalize_message_chan_send(chan, MAVLINK_MSG_ID_DAQ_CONTROL_ACK, buf, MAVLINK_MSG_ID_DAQ_CONTROL_ACK_MIN_LEN, MAVLINK_MSG_ID_DAQ_CONTROL_ACK_LEN, MAVLINK_MSG_ID_DAQ_CONTROL_ACK_CRC);
#else
    mavlink_daq_control_ack_t *packet = (mavlink_daq_control_ack_t *)msgbuf;
    packet->request_id = request_id;
    packet->target_system = target_system;
    packet->target_component = target_component;
    packet->action = action;
    packet->stage = stage;
    packet->result = result;

    _mav_finalize_message_chan_send(chan, MAVLINK_MSG_ID_DAQ_CONTROL_ACK, (const char *)packet, MAVLINK_MSG_ID_DAQ_CONTROL_ACK_MIN_LEN, MAVLINK_MSG_ID_DAQ_CONTROL_ACK_LEN, MAVLINK_MSG_ID_DAQ_CONTROL_ACK_CRC);
#endif
}
#endif

#endif

// MESSAGE DAQ_CONTROL_ACK UNPACKING


/**
 * @brief Get field request_id from daq_control_ack message
 *
 * @return  Ground request ID.
 */
static inline uint32_t mavlink_msg_daq_control_ack_get_request_id(const mavlink_message_t* msg)
{
    return _MAV_RETURN_uint32_t(msg,  0);
}

/**
 * @brief Get field target_system from daq_control_ack message
 *
 * @return  Ground system ID.
 */
static inline uint8_t mavlink_msg_daq_control_ack_get_target_system(const mavlink_message_t* msg)
{
    return _MAV_RETURN_uint8_t(msg,  4);
}

/**
 * @brief Get field target_component from daq_control_ack message
 *
 * @return  Ground component ID.
 */
static inline uint8_t mavlink_msg_daq_control_ack_get_target_component(const mavlink_message_t* msg)
{
    return _MAV_RETURN_uint8_t(msg,  5);
}

/**
 * @brief Get field action from daq_control_ack message
 *
 * @return  Original operation.
 */
static inline uint8_t mavlink_msg_daq_control_ack_get_action(const mavlink_message_t* msg)
{
    return _MAV_RETURN_uint8_t(msg,  6);
}

/**
 * @brief Get field stage from daq_control_ack message
 *
 * @return  Operation progress.
 */
static inline uint8_t mavlink_msg_daq_control_ack_get_stage(const mavlink_message_t* msg)
{
    return _MAV_RETURN_uint8_t(msg,  7);
}

/**
 * @brief Get field result from daq_control_ack message
 *
 * @return  Result detail.
 */
static inline uint8_t mavlink_msg_daq_control_ack_get_result(const mavlink_message_t* msg)
{
    return _MAV_RETURN_uint8_t(msg,  8);
}

/**
 * @brief Decode a daq_control_ack message into a struct
 *
 * @param msg The message to decode
 * @param daq_control_ack C-struct to decode the message contents into
 */
static inline void mavlink_msg_daq_control_ack_decode(const mavlink_message_t* msg, mavlink_daq_control_ack_t* daq_control_ack)
{
#if MAVLINK_NEED_BYTE_SWAP || !MAVLINK_ALIGNED_FIELDS
    daq_control_ack->request_id = mavlink_msg_daq_control_ack_get_request_id(msg);
    daq_control_ack->target_system = mavlink_msg_daq_control_ack_get_target_system(msg);
    daq_control_ack->target_component = mavlink_msg_daq_control_ack_get_target_component(msg);
    daq_control_ack->action = mavlink_msg_daq_control_ack_get_action(msg);
    daq_control_ack->stage = mavlink_msg_daq_control_ack_get_stage(msg);
    daq_control_ack->result = mavlink_msg_daq_control_ack_get_result(msg);
#else
        uint8_t len = msg->len < MAVLINK_MSG_ID_DAQ_CONTROL_ACK_LEN? msg->len : MAVLINK_MSG_ID_DAQ_CONTROL_ACK_LEN;
        memset(daq_control_ack, 0, MAVLINK_MSG_ID_DAQ_CONTROL_ACK_LEN);
    memcpy(daq_control_ack, _MAV_PAYLOAD(msg), len);
#endif
}
